// vcrash.cpp - VestaCore: where the program broke (see vcrash.h).
#include "vcrash.h"
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>

int CrashPlace(const CrashMod* m, int n, DWORD a, wchar_t* out, int cap)
{
    int k = -1;
    for (int i = 0; i < n && k < 0; i++)
        if (a >= m[i].base && a - m[i].base < m[i].size)
            k = _snwprintf(out, cap, L"%s+%X", m[i].name, (unsigned)(a - m[i].base));
    if (k < 0)
        k = _snwprintf(out, cap, L"0x%08X", (unsigned)a);
    out[cap - 1] = 0;
    return k < 0 ? cap - 1 : k;
}

bool CrashIsOurs(DWORD code)
{
    return code >= 0xC0000000 && code != 0xE06D7363 || code == 0x80000002;   // (0xE06D7363: C++'s throw; 0x80000002:
}                                                                            //  an unaligned address)

#ifdef UNDER_CE
#define CRASH_PROC(lib, name) GetProcAddress(lib, L##name)
#define CRASH_MODULE(name) CRASH_PROC(s_th, name)
#else
#define CRASH_PROC(lib, name) GetProcAddress(lib, name)
#define CRASH_MODULE(name) CRASH_PROC(s_th, name "W")
#endif

typedef HANDLE (WINAPI *SnapFn)(DWORD, DWORD);
typedef BOOL   (WINAPI *ModFn)(HANDLE, MODULEENTRY32*);
typedef BOOL   (WINAPI *CloseFn)(HANDLE);
typedef LONG   (WINAPI *HandlerFn)(EXCEPTION_POINTERS*);
typedef void*  (WINAPI *AddFn)(ULONG, HandlerFn);

static void   (*s_log)(const wchar_t*);
static HMODULE  s_th;
static SnapFn   s_snap;
static ModFn    s_first, s_next;
static CloseFn  s_close;
static LONG     s_seen, s_busy;
static CrashMod s_mod[kCrashMods];
static int      s_modN;
static DWORD    s_exeSize;
static MODULEENTRY32 s_me;   // (a kilobyte: not on the broken thread's stack)

static DWORD ExeBase()   // where the program itself is loaded
{
#ifdef UNDER_CE
    return 0x10000;   // (every CE 6 program's; its module handle is no address)
#else
    return (DWORD)(UINT_PTR)GetModuleHandle(NULL);
#endif
}

static DWORD ExeSize()   // (its headers may not be in memory on CE: a guess then)
{
    __try {
        const IMAGE_DOS_HEADER* d = (const IMAGE_DOS_HEADER*)(UINT_PTR)ExeBase();
        const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)((const BYTE*)d + d->e_lfanew);
        if (d->e_magic == IMAGE_DOS_SIGNATURE && nt->Signature == IMAGE_NT_SIGNATURE)
            return nt->OptionalHeader.SizeOfImage;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return 0x200000;
}

static const CrashMod* Exe()   // the program's own entry, NULL none
{
    for (int i = 0; i < s_modN; i++)
        if (s_mod[i].base == ExeBase())
            return &s_mod[i];
    return NULL;
}

static void ExeAdd()   // (CE lists the libraries only, the desk unit 2026-12-23)
{
    if (Exe() || s_modN == kCrashMods)
        return;
    wchar_t name[MAX_PATH];
    GetModuleFileName(NULL, name, MAX_PATH);
    const wchar_t* sl = wcsrchr(name, L'\\');
    CrashMod* m = &s_mod[s_modN++];
    m->base = ExeBase();
    m->size = s_exeSize;
    wcsncpy(m->name, sl ? sl + 1 : name, 31);
    m->name[31] = 0;
}

static void Modules()
{
    s_modN = 0;
    HANDLE h = s_snap && s_first && s_next ? s_snap(TH32CS_SNAPMODULE, GetCurrentProcessId()) : INVALID_HANDLE_VALUE;
    if (h == INVALID_HANDLE_VALUE) {
        ExeAdd();
        return;
    }
    s_me.dwSize = sizeof(s_me);
    for (BOOL ok = s_first(h, &s_me); ok && s_modN < kCrashMods; ok = s_next(h, &s_me)) {
        CrashMod* m = &s_mod[s_modN++];
        m->base = (DWORD)(UINT_PTR)s_me.modBaseAddr;
        m->size = s_me.modBaseSize;
        wcsncpy(m->name, s_me.szModule, 31);
        m->name[31] = 0;
    }
    s_close(h);
    ExeAdd();
}

static bool Code(DWORD v)   // in the program's own region (its size is a guess on CE: stacks and heaps lie past it)
{
    MEMORY_BASIC_INFORMATION own, mi;
    return VirtualQuery((void*)(UINT_PTR)Code, &own, sizeof(own)) && VirtualQuery((void*)(UINT_PTR)v, &mi, sizeof(mi)) &&
           mi.State == MEM_COMMIT && mi.AllocationBase == own.AllocationBase;
}

static int Stack(DWORD sp, wchar_t* out, int cap)   // the program's own addresses above sp: who called
{
    const CrashMod* m = Exe();
    MEMORY_BASIC_INFORMATION mi;
    int n = 0, found = 0;
    out[0] = 0;
    if (!m || !VirtualQuery((void*)(UINT_PTR)sp, &mi, sizeof(mi)) || mi.State != MEM_COMMIT)
        return 0;
    DWORD end = (DWORD)(UINT_PTR)mi.BaseAddress + (DWORD)mi.RegionSize;
    for (DWORD a = sp & ~3; a + 4 <= end && found < kCrashStack && cap - n > 12; a += 4) {
        DWORD v = *(DWORD*)(UINT_PTR)a;
        if (v - m->base < m->size && Code(v)) {
            n += _snwprintf(out + n, cap - n, L" %X", (unsigned)(v - m->base));
            found++;
        }
    }
    return found;
}

static LONG WINAPI Seen(EXCEPTION_POINTERS* e)
{
    DWORD code = e->ExceptionRecord->ExceptionCode;
    if (!CrashIsOurs(code) || InterlockedExchange(&s_busy, 1))
        return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&s_seen) <= kCrashMax) {
#ifdef UNDER_CE
        DWORD pc = e->ContextRecord->Pc, lr = e->ContextRecord->Lr, sp = e->ContextRecord->Sp;
#else
        DWORD pc = e->ContextRecord->Eip, lr = 0, sp = e->ContextRecord->Esp;
#endif
        const EXCEPTION_RECORD* r = e->ExceptionRecord;
        static wchar_t line[400], at[48], from[48], st[160];
        Modules();
        CrashPlace(s_mod, s_modN, pc, at, 48);
        CrashPlace(s_mod, s_modN, lr, from, 48);
        Stack(sp, st, 160);
        _snwprintf(line, 400, L"СБОЙ %08X: %s, вызов из %s, данные 0x%08X, поток %08X; стек:%s", (unsigned)code, at, from,
                   r->NumberParameters > 1 ? (unsigned)r->ExceptionInformation[1] : 0, (unsigned)GetCurrentThreadId(), st);
        line[399] = 0;
        s_log(line);
    }
    InterlockedExchange(&s_busy, 0);
    return EXCEPTION_CONTINUE_SEARCH;
}

void CrashInit(void (*log)(const wchar_t*))
{
    s_log = log;
    s_exeSize = ExeSize();
#ifdef UNDER_CE
    s_th = LoadLibrary(L"toolhelp.dll");
    HMODULE k = GetModuleHandle(L"coredll.dll");
#else
    s_th = GetModuleHandle(L"kernel32.dll");
    HMODULE k = s_th;
#endif
    if (s_th) {
        s_snap  = (SnapFn)CRASH_PROC(s_th, "CreateToolhelp32Snapshot");
        s_first = (ModFn)CRASH_MODULE("Module32First");
        s_next  = (ModFn)CRASH_MODULE("Module32Next");
        s_close = (CloseFn)CRASH_PROC(s_th, "CloseToolhelp32Snapshot");
    }
    if (!s_close)
        s_close = CloseHandle;
    AddFn add = k ? (AddFn)CRASH_PROC(k, "AddVectoredExceptionHandler") : NULL;
    if (add)
        add(1, Seen);
}

// vlogfile.cpp - VestaCore: a log per boot of the head unit (see vlogfile.h).
#include "vlogfile.h"
#include <stdio.h>
#include <string.h>

bool VLogDayKnown(const SYSTEMTIME* t)
{
    return t->wYear >= 2025;
}

void VLogStem(wchar_t* out, const wchar_t* prog, unsigned boot, const SYSTEMTIME* day)
{
    if (day)
        _snwprintf(out, MAX_PATH, L"%s_%04u_%04u-%02u-%02u", prog, boot, day->wYear, day->wMonth, day->wDay);
    else
        _snwprintf(out, MAX_PATH, L"%s_%04u", prog, boot);
    out[MAX_PATH - 1] = 0;
}

static int Digits(const wchar_t* s, unsigned* v)   // the decimal digits at s: how many (v - their value)
{
    int i = 0;
    for (*v = 0; s[i] >= L'0' && s[i] <= L'9'; i++)
        *v = *v * 10 + (s[i] - L'0');
    return i;
}

static bool IsDate(const wchar_t* s)   // "_YYYY-MM-DD" at s
{
    static const wchar_t kShape[] = L"_0000-00-00";
    for (int i = 0; kShape[i]; i++) {
        bool ok = kShape[i] == L'0' ? s[i] >= L'0' && s[i] <= L'9' : s[i] == kShape[i];
        if (!ok)
            return false;
    }
    return true;
}

bool VLogParse(const wchar_t* name, const wchar_t* prog, VLogName* n)
{
    const wchar_t* u = wcschr(name, L'_');
    int p = u ? (int)(u - name) : 0;
    if (prog && (p != (int)wcslen(prog) || _wcsnicmp(name, prog, p)))
        return false;
    int digits = p ? Digits(name + p + 1, &n->boot) : 0;
    if (digits < 4)
        return false;
    n->stem = p + 1 + digits;
    n->dated = IsDate(name + n->stem);
    if (n->dated)
        n->stem += 11;
    return !_wcsicmp(name + n->stem, L".log") || !_wcsicmp(name + n->stem, L".old.log");
}

unsigned VLogKeepFrom(const unsigned* boots, int n, int keep)
{
    unsigned last = 0xFFFFFFFF;   // the k-th highest distinct number
    for (int k = 0; k < keep; k++) {
        unsigned found = 0;
        for (int i = 0; i < n; i++)
            if (boots[i] < last && boots[i] > found)
                found = boots[i];
        if (!found)
            return 0;   // fewer boots than kept
        last = found;
    }
    for (int i = 0; i < n; i++)
        if (boots[i] < last)
            return last;
    return 0;
}

unsigned VLogBootStep(const VLogBootIo* io)
{
    DWORD v = 0;
    unsigned a = io->fileGet(io->ctx), b = io->scanMax(io->ctx), m = a > b ? a : b;
    if (io->regGet(io->ctx, &v) && v && v >= m)   // (behind this folder: counted on other media - past this one's)
        return v;
    unsigned n = m + 1;
    io->filePut(io->ctx, n);
    io->regSet(io->ctx, n);
    return n;
}

// ---- the files

// Each log of prog (NULL: of any program) in dir (with the '\'): f(its name, parsed, ctx).
typedef void (*VLogEach)(const wchar_t* dir, const wchar_t* name, const VLogName* n, void* ctx);

static void ForEach(const wchar_t* dir, const wchar_t* prog, VLogEach f, void* ctx)
{
    wchar_t pat[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s%s_*.log", dir, prog ? prog : L"*");
    pat[MAX_PATH - 1] = 0;
    WIN32_FIND_DATA fd;
    HANDLE ff = FindFirstFile(pat, &fd);
    if (ff == INVALID_HANDLE_VALUE)
        return;
    do {
        VLogName n;
        if (VLogParse(fd.cFileName, prog, &n))
            f(dir, fd.cFileName, &n, ctx);
    } while (FindNextFile(ff, &fd));
    FindClose(ff);
}

struct Boots {   // the numbers of the logs found (up to 512: the rest next time) and the lowest one kept
    unsigned boots[512];
    int      n;
    unsigned from;
};

static void TakeBoot(const wchar_t*, const wchar_t*, const VLogName* n, void* ctx)
{
    Boots* b = (Boots*)ctx;
    if (b->n < 512)
        b->boots[b->n++] = n->boot;
}

static void BootTxt(wchar_t* p, const wchar_t* dir)
{
    _snwprintf(p, MAX_PATH, L"%sboot.txt", dir);
    p[MAX_PATH - 1] = 0;
}

#ifndef UNDER_CE
static DWORD s_pcReg;   // (the PC: the registry is not reset - a boot per run, the number kept in the process)
#endif

static bool RegGet(void*, DWORD* v)
{
#ifdef UNDER_CE   // (the PC: s_pcReg)
    HKEY k;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, L"Software\\Vesta", 0, 0, &k) != ERROR_SUCCESS)
        return false;
    DWORD type = 0, size = sizeof(DWORD);
    LONG r = RegQueryValueEx(k, L"LogBoot", NULL, &type, (BYTE*)v, &size);
    RegCloseKey(k);
    return r == ERROR_SUCCESS && type == REG_DWORD;
#else
    *v = s_pcReg;
    return s_pcReg != 0;
#endif
}

static void RegSet(void*, DWORD v)
{
#ifdef UNDER_CE
    HKEY k;
    DWORD disp;
    if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, L"Software\\Vesta", 0, NULL, 0, 0, NULL, &k, &disp) != ERROR_SUCCESS)
        return;
    RegSetValueEx(k, L"LogBoot", 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
    RegCloseKey(k);
#else
    s_pcReg = v;
#endif
}

static unsigned FileGet(void* ctx)
{
    wchar_t p[MAX_PATH];
    BootTxt(p, (const wchar_t*)ctx);
    HANDLE h = CreateFile(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    char b[16];
    DWORD got = 0;
    ReadFile(h, b, sizeof(b) - 1, &got, NULL);
    CloseHandle(h);
    unsigned v = 0;
    for (DWORD i = 0; i < got && b[i] >= '0' && b[i] <= '9'; i++)
        v = v * 10 + (b[i] - '0');
    return v;
}

static void FilePut(void* ctx, unsigned v)
{
    wchar_t p[MAX_PATH];
    BootTxt(p, (const wchar_t*)ctx);
    HANDLE h = CreateFile(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return;
    char b[16];
    DWORD w;
    WriteFile(h, b, (DWORD)_snprintf(b, sizeof(b), "%u\r\n", v), &w, NULL);
    FlushFileBuffers(h);   // (the unit writes lazily: a power cut would lose it)
    CloseHandle(h);
}

static unsigned ScanMax(void* ctx)
{
    Boots b;
    b.n = 0;
    ForEach((const wchar_t*)ctx, NULL, TakeBoot, &b);
    unsigned max = 0;
    for (int i = 0; i < b.n; i++)
        if (b.boots[i] > max)
            max = b.boots[i];
    return max;
}

static unsigned BootNumber(const wchar_t* dir)   // under the mutex: several programs start at once
{
    HANDLE m = CreateMutex(NULL, FALSE, L"VestaLogBoot");
    if (m)
        WaitForSingleObject(m, 5000);
    VLogBootIo io = { (void*)dir, RegGet, RegSet, FileGet, FilePut, ScanMax };
    unsigned n = VLogBootStep(&io);
    if (m) {
        ReleaseMutex(m);
        CloseHandle(m);
    }
    return n;
}

// ---- the programs' logs in this process: the boot's number, each one's name once dated

struct VLogSlot {
    wchar_t dir[MAX_PATH];
    wchar_t prog[32];
    wchar_t dated[MAX_PATH];   // the dated stem, "" not yet
};
static VLogSlot s_slot[4];
static int      s_slots;
static unsigned s_boot;

static void PruneDelete(const wchar_t* dir, const wchar_t* name, const VLogName* n, void* ctx)
{
    if (n->boot >= ((Boots*)ctx)->from)
        return;
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s%s", dir, name);
    p[MAX_PATH - 1] = 0;
    DeleteFile(p);
}

static void PruneOld(const wchar_t* dir, const wchar_t* prog)   // beyond the last VLOG_KEEP boots (this one counted)
{
    Boots p;
    p.n = 0;
    ForEach(dir, prog, TakeBoot, &p);
    p.boots[p.n < 512 ? p.n++ : 511] = s_boot;
    p.from = VLogKeepFrom(p.boots, p.n, VLOG_KEEP);
    if (p.from)
        ForEach(dir, prog, PruneDelete, &p);
}

static VLogSlot* SlotFor(const wchar_t* dir, const wchar_t* prog)   // a new one: its old logs pruned
{
    for (int i = 0; i < s_slots && i < 4; i++)
        if (!wcscmp(s_slot[i].dir, dir) && !wcscmp(s_slot[i].prog, prog))
            return &s_slot[i];
    VLogSlot* s = &s_slot[s_slots++ % 4];
    wcsncpy(s->dir, dir, MAX_PATH - 1);
    s->dir[MAX_PATH - 1] = 0;
    wcsncpy(s->prog, prog, 31);
    s->prog[31] = 0;
    s->dated[0] = 0;
    s_boot = BootNumber(dir);   // (each folder checked: the card put in after the first log elsewhere)
    PruneOld(dir, prog);
    return s;
}

static void TakeDated(const wchar_t*, const wchar_t* name, const VLogName* n, void* ctx)
{
    if (!n->dated || n->boot != s_boot)
        return;
    wchar_t* stem = (wchar_t*)ctx;
    wcsncpy(stem, name, n->stem);
    stem[n->stem] = 0;
}

static bool Move(const wchar_t* dir, const wchar_t* from, const wchar_t* to, const wchar_t* ext)   // none - true
{
    wchar_t a[MAX_PATH], b[MAX_PATH];
    _snwprintf(a, MAX_PATH, L"%s%s%s", dir, from, ext);
    _snwprintf(b, MAX_PATH, L"%s%s%s", dir, to, ext);
    a[MAX_PATH - 1] = b[MAX_PATH - 1] = 0;
    return GetFileAttributes(a) == 0xFFFFFFFF || MoveFile(a, b);
}

// The clock is real: the dated name - another process's of this program already, else this day's, the file renamed
// (busy now - tried again on the next line).
static void Date(VLogSlot* s, const SYSTEMTIME* now)
{
    wchar_t found[MAX_PATH];
    found[0] = 0;
    ForEach(s->dir, s->prog, TakeDated, found);
    if (found[0]) {
        wcscpy(s->dated, found);
        return;
    }
    wchar_t und[MAX_PATH], stem[MAX_PATH];
    VLogStem(und, s->prog, s_boot, NULL);
    VLogStem(stem, s->prog, s_boot, now);
    if (!Move(s->dir, und, stem, L".log"))
        return;
    Move(s->dir, und, stem, L".old.log");
    wcscpy(s->dated, stem);
}

static bool Folder(const wchar_t* dir, wchar_t* d)   // d: dir with the '\'; false - no such folder
{
    int n = (int)wcslen(dir);
    if (n == 0 || n > MAX_PATH - 2)
        return false;
    wcscpy(d, dir);
    if (d[n - 1] != L'\\')
        wcscpy(d + n, L"\\");
    DWORD a = GetFileAttributes(d);
    return a != 0xFFFFFFFF && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool VLogPathAt(const wchar_t* dir, const wchar_t* prog, wchar_t* path, const SYSTEMTIME* now)
{
    wchar_t d[MAX_PATH], stem[MAX_PATH];
    if (!Folder(dir, d))
        return false;
    VLogSlot* s = SlotFor(d, prog);
    if (!s->dated[0] && VLogDayKnown(now))
        Date(s, now);
    if (s->dated[0])
        wcscpy(stem, s->dated);
    else
        VLogStem(stem, prog, s_boot, NULL);
    _snwprintf(path, MAX_PATH, L"%s%s.log", d, stem);
    path[MAX_PATH - 1] = 0;
    return true;
}

bool VLogPath(const wchar_t* dir, const wchar_t* prog, wchar_t* path)
{
    SYSTEMTIME now;
    GetLocalTime(&now);
    return VLogPathAt(dir, prog, path, &now);
}

struct Latest {
    unsigned boot;
    wchar_t  name[MAX_PATH];
};

static void TakeLatest(const wchar_t*, const wchar_t* name, const VLogName* n, void* ctx)
{
    Latest* l = (Latest*)ctx;
    if (n->boot < l->boot || wcslen(name) != (size_t)n->stem + 4)   // (the .log, not its .old)
        return;
    l->boot = n->boot;
    wcscpy(l->name, name);
}

bool VLogLatest(const wchar_t* dir, const wchar_t* prog, wchar_t* path)
{
    wchar_t d[MAX_PATH];
    Latest l;
    l.boot = 0;
    if (!Folder(dir, d))
        return false;
    ForEach(d, prog, TakeLatest, &l);
    if (!l.boot)
        return false;
    _snwprintf(path, MAX_PATH, L"%s%s", d, l.name);
    path[MAX_PATH - 1] = 0;
    return true;
}

static int Utf8(unsigned c, char* p)   // one letter (the BMP's) in UTF-8 into p: its bytes
{
    if (c < 0x80) {
        p[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        p[0] = (char)(0xC0 | c >> 6);
        p[1] = (char)(0x80 | (c & 0x3F));
        return 2;
    }
    p[0] = (char)(0xE0 | c >> 12);
    p[1] = (char)(0x80 | (c >> 6 & 0x3F));
    p[2] = (char)(0x80 | (c & 0x3F));
    return 3;
}

int VLogLineText(char* out, int cap, const SYSTEMTIME* t, const wchar_t* text)
{
    out[0] = 0;
    if (cap < 18)   // (the time's 15, CR LF, the NUL)
        return 0;
    int n = _snprintf(out, cap, "%02d.%02d %02d:%02d:%02d ", t->wDay, t->wMonth, t->wHour, t->wMinute, t->wSecond);
    char u[3];
    for (int k; *text && n + (k = Utf8(*text, u)) + 3 <= cap; text++, n += k)
        memcpy(out + n, u, k);
    memcpy(out + n, "\r\n", 3);
    return n + 2;
}

static void Rotate(const wchar_t* path)   // the log to its .old.log (the one there replaced)
{
    wchar_t old[MAX_PATH + 8];
    wcscpy(old, path);
    wcscpy(old + wcslen(old) - 4, L".old.log");
    DeleteFile(old);
    MoveFile(path, old);
}

static HANDLE OpenLog(const wchar_t* path)
{
    return CreateFile(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
}

bool VLogAppend(const wchar_t* dir, const wchar_t* prog, const wchar_t* text, DWORD capBytes)
{
    wchar_t path[MAX_PATH];
    if (!VLogPath(dir, prog, path))
        return false;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[1024];
    int n = VLogLineText(line, sizeof(line), &t, text);
    HANDLE f = OpenLog(path);
    DWORD size = GetFileSize(f, NULL);   // (not opened: 0xFFFFFFFF - the write below fails)
    if (size != 0xFFFFFFFF && size + n > capBytes) {
        CloseHandle(f);
        Rotate(path);
        f = OpenLog(path);
    }
    DWORD put = 0;
    SetFilePointer(f, 0, NULL, FILE_END);
    WriteFile(f, line, n, &put, NULL);
    CloseHandle(f);
    return put == (DWORD)n;   // (not opened: nothing put)
}

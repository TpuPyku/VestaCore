// test_vcrash.cpp - the places named, a real failure of a thread seen and logged (the thread's own handler goes on).
#include "vcrash.h"
#include <stdio.h>
#include <string.h>

static int s_checks, s_failed, s_lines;
static wchar_t s_last[400];

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void Line(const wchar_t* l)
{
    s_lines++;
    wcscpy(s_last, l);
}

static DWORD WINAPI Broken(void* p)
{
    __try {
        *(volatile int*)p = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 7;
    }
    return 0;
}

static DWORD Break(void* at)
{
    HANDLE t = CreateThread(NULL, 0, Broken, at, 0, NULL);
    WaitForSingleObject(t, 10000);
    DWORD r = 0;
    GetExitCodeThread(t, &r);
    CloseHandle(t);
    return r;
}

int main()
{
    CrashMod m[2] = { { 0x10000, 0x5000, L"a.exe" }, { 0x40000000, 0x100, L"bass.dll" } };
    wchar_t t[48];
    Check(CrashPlace(m, 2, 0x10000, t, 48) == 7 && !wcscmp(t, L"a.exe+0"), "a module's first byte");
    CrashPlace(m, 2, 0x400000FF, t, 48);
    Check(!wcscmp(t, L"bass.dll+FF"), "a module's last byte");
    CrashPlace(m, 2, 0x15000, t, 48);
    Check(!wcscmp(t, L"0x00015000"), "just past a module: the bare address");
    CrashPlace(m, 2, 0xFFFF, t, 48);
    Check(!wcscmp(t, L"0x0000FFFF"), "just before one");
    Check(CrashPlace(m, 2, 0x10000, t, 4) == 3 && !wcscmp(t, L"a.e") || !wcscmp(t, L"0x0"), "a short room: cut, zero-ended");
    Check(CrashIsOurs(0xC0000005) && CrashIsOurs(0x80000002) && CrashIsOurs(0xC0000000), "failures");
    Check(!CrashIsOurs(0xE06D7363) && !CrashIsOurs(0x80000003) && !CrashIsOurs(0x406D1388), "a throw, a breakpoint, a name: not");

    CrashInit(Line);
    Check(Break((void*)0x10) == 7, "the thread's own handler still gets it");
    Check(s_lines == 1 && wcsstr(s_last, L"C0000005: test_vcrash.exe+") && wcsstr(s_last, L"0x00000010"),
          "logged: the code, the module, the data's address");
    Check(wcsstr(s_last, L"стек: ") != NULL, "... and who called");
    for (int i = 0; i < 5; i++)
        Break((void*)0x20);
    Check(s_lines == kCrashMax, "the first three only");
    printf("vcrash: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// vcrash.h - VestaCore: where the program broke, for its log (the user's logs 2026-12-23: BoomboxCE closed by the
// system eighteen times and its log ends with nothing about it). A vectored handler (CE 6's coredll has it) sees the
// exceptions of every thread, the libraries' own too (bass.dll's): the code, the module and the offset in it, who
// called, the program's own addresses on the stack - the first kCrashMax of them; then the system goes on as before
// (its «Ошибка приложения»). An offset is read with the linker's .map file.
#ifndef VCRASH_H
#define VCRASH_H
#include <windows.h>

enum { kCrashMods = 80, kCrashMax = 3, kCrashStack = 12 };

struct CrashMod {        // a module loaded
    DWORD   base, size;
    wchar_t name[32];
};

// The address as "bass.dll+1A2B" ("0x00000010" - in none of them); its length
int CrashPlace(const CrashMod* m, int n, DWORD a, wchar_t* out, int cap);
bool CrashIsOurs(DWORD code);   // a real failure (an access violation..), not a C++ throw or a debugger's
void CrashInit(void (*log)(const wchar_t* line));   // once, at the program's start
#endif

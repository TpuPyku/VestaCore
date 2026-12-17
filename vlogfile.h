// vlogfile.h - VestaCore: each of our programs' log is a file of its own per boot of the head unit (the user
// 2026-12-02: a log appended to across boots got lost in some failure; the name - the boot's number and the date, the
// last 30 kept per program).
//
// The boot's number is one for all our programs within a boot: the counter boot.txt in the logs' folder (one decimal
// number), stepped by the first of our programs that logs in a boot. A new boot is told by the registry, which the
// unit resets on every boot: HKEY_LOCAL_MACHINE\Software\Vesta "LogBoot" (DWORD) - none = the first one, which steps
// boot.txt and sets it; the others take it. Under the named mutex "VestaLogBoot" (several programs start at once).
// boot.txt lost (the card cleaned) - the count goes on past the highest number of the logs there. Each folder a
// program first logs to is checked: the registry's number behind its boot.txt or logs (counted on other media, the card
// put in later; vhcan21 2026-12-17: 0050 after 0057, an old log appended to) - the next one past the folder's, into
// both. The PC builds: the
// registry is not reset there - every run is a boot of its own (the number kept in the process).
//
// The file: <dir><prog>_<NNNN>.log (NNNN - the boot's number, at least 4 digits). The unit starts at 2005 and learns
// the time later (VestaHome's clock fix, GPS): once the clock is real (the year 2025 or later) the file is renamed to
// <prog>_<NNNN>_<YYYY-MM-DD>.log (its .old.log too) - the date when it became known. The size: each program's own
// cap, its rotation into <name>.old.log beside it (the same boot, kept and deleted with it).
#ifndef VLOGFILE_H
#define VLOGFILE_H

#include <windows.h>

#define VLOG_KEEP 30   // a program's logs kept: of its last 30 boots

// The current path of prog's log in dir (the folder of the logs, with or without the trailing '\'; it must exist)
// into path (MAX_PATH). The first call for prog in a process deletes its logs older than the last VLOG_KEEP boots
// (other programs' files and the old-style <prog>.log untouched). false - no folder there (no log).
bool VLogPath(const wchar_t* dir, const wchar_t* prog, wchar_t* path);
bool VLogPathAt(const wchar_t* dir, const wchar_t* prog, wchar_t* path, const SYSTEMTIME* now);   // (now: the clock)

// prog's log of the highest boot's number in dir into path (MAX_PATH; the installer's status, a report); false - none
bool VLogLatest(const wchar_t* dir, const wchar_t* prog, wchar_t* path);

// A line appended to prog's log in dir (VLogPath): "DD.MM HH:MM:SS text" in UTF-8, CR LF. The file would pass
// capBytes: it moved to its .old.log first (the one there replaced), begun again. false - no folder (no log).
// The caller checks the logs' switch (\SDMMC\VestaLogs.on) and takes dir from LogDir.
bool VLogAppend(const wchar_t* dir, const wchar_t* prog, const wchar_t* text, DWORD capBytes);

// ---- the pure parts (test_vlogfile.cpp)

// The line VLogAppend writes, at the time t, into out (cap bytes with the NUL; the text cut at a whole letter to fit):
// its length; 0 - no room for the time and CR LF
int VLogLineText(char* out, int cap, const SYSTEMTIME* t, const wchar_t* text);

bool VLogDayKnown(const SYSTEMTIME* t);   // the clock is real (the unit boots at 2005)

// <prog>_<NNNN> or, with day, <prog>_<NNNN>_<YYYY-MM-DD> into out (MAX_PATH)
void VLogStem(wchar_t* out, const wchar_t* prog, unsigned boot, const SYSTEMTIME* day);

struct VLogName {
    unsigned boot;
    int      stem;    // the name's length without ".log" / ".old.log"
    bool     dated;
};
// A log's file name (no folder) parsed: <prog>_<NNNN>[_YYYY-MM-DD][.old].log; prog NULL - any program's. false - not one
bool VLogParse(const wchar_t* name, const wchar_t* prog, VLogName* n);

// Of the boots' numbers (repeats allowed) the lowest one kept when keep boots are kept: a log of a lower one goes.
// 0 - all kept.
unsigned VLogKeepFrom(const unsigned* boots, int n, int keep);

// The boot's number: what the registry has (not behind the folder's boot.txt and logs), else the next one past them,
// written to both.
struct VLogBootIo {
    void*    ctx;
    bool     (*regGet)(void* ctx, DWORD* v);
    void     (*regSet)(void* ctx, DWORD v);
    unsigned (*fileGet)(void* ctx);   // boot.txt, 0 none
    void     (*filePut)(void* ctx, unsigned v);
    unsigned (*scanMax)(void* ctx);   // the highest number of the logs in the folder, 0 none
};
unsigned VLogBootStep(const VLogBootIo* io);

#endif

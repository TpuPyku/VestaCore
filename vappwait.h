// vappwait - a program started from a launcher (VestaHome's "Programs", VestaLaunch): which of its windows comes to the
// front and when the wait for it ends (the caller asks every 300 ms). A user's unit 2026-12-02: Navitel ran, the
// launcher stayed in front - its window was not there in 20 s (a slow card, big maps), or the exe started was a
// launcher (a MortScript) that started Navitel and ended, so no window of its process ever came. Now: up to a minute;
// a window of a new process taken when the launcher has ended (or the minute is over); nothing raised once the user
// went elsewhere. Pure logic: the caller enumerates the windows and processes (moved from VestaHome 2026-12-02).
#ifndef VESTA_VAPPWAIT_H
#define VESTA_VAPPWAIT_H

enum { kAppWaitMs = 60000, kAppSnapMax = 96 };

// The processes with a visible top-level window at the start: a window of theirs is not the started program's.
// full: there were more than it holds - then no window is known to be new.
struct AppSnap { unsigned long pid[kAppSnapMax]; int n; bool full; };

void AppSnapClear(AppSnap* s);
void AppSnapAdd(AppSnap* s, unsigned long pid);

// A visible top-level window that came after the start (pid: its process, self: the launcher's, cls: its class): of a
// process that had no visible window then, not ours, not the shell's taskbar or the input panel. (A program running
// hidden that shows itself counts too: Navitel's second copy hands over to the first and ends.)
bool AppWinNew(const AppSnap* s, unsigned long pid, unsigned long self, const wchar_t* cls);

// What the wait does at a tick. left: the user chose something else meanwhile; own: a window of the started process
// (or the "class!title" of apps.txt); fresh: a new window (AppWinNew); exited: the started process has ended;
// elapsed: ms since the start.
enum { AW_WAIT, AW_RAISE, AW_RAISE_NEW, AW_LEFT, AW_TIMEOUT };
int AppWaitStep(bool left, bool own, bool fresh, bool exited, unsigned elapsed);

// The process name proc (toolhelp's: the exe's file name) is the program of path: a copy started not from here
// (before the launcher's restart, or by its own launcher) found by its exe.
bool AppExeIs(const wchar_t* path, const wchar_t* proc);

#endif

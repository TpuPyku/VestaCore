// vappwait.cpp - a started program's window: which, how long (see vappwait.h).
#include <windows.h>
#include <string.h>
#include "vappwait.h"

void AppSnapClear(AppSnap* s)
{
    s->n = 0;
    s->full = false;
}

void AppSnapAdd(AppSnap* s, unsigned long pid)
{
    for (int i = 0; i < s->n; i++)
        if (s->pid[i] == pid)
            return;
    if (s->n < kAppSnapMax)
        s->pid[s->n++] = pid;
    else
        s->full = true;
}

bool AppWinNew(const AppSnap* s, unsigned long pid, unsigned long self, const wchar_t* cls)
{
    static const wchar_t* const sys[] = { L"HHTaskBar", L"MS_SIPBUTTON", L"SipWndClass", 0 };
    if (s->full || pid == self)
        return false;
    for (int i = 0; i < s->n; i++)
        if (s->pid[i] == pid)
            return false;
    for (int k = 0; sys[k]; k++)
        if (!wcscmp(cls, sys[k]))
            return false;
    return true;
}

int AppWaitStep(bool left, bool own, bool fresh, bool exited, unsigned elapsed)
{
    if (left)
        return AW_LEFT;
    if (own)
        return AW_RAISE;
    bool over = elapsed >= (unsigned)kAppWaitMs;
    if (fresh && (exited || over))
        return AW_RAISE_NEW;
    return over ? AW_TIMEOUT : AW_WAIT;
}

bool AppExeIs(const wchar_t* path, const wchar_t* proc)
{
    const wchar_t* name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    return name[0] && !_wcsicmp(name, proc);
}

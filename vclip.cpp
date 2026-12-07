// vclip.cpp - VestaCore: the clipboard's text (vclip.h).
#include "vclip.h"
#include <stdlib.h>
#include <string.h>

bool VClipPut(HWND w, const wchar_t* s)
{
    if (!OpenClipboard(w))
        return false;
    EmptyClipboard();
    size_t bytes = (wcslen(s) + 1) * sizeof(wchar_t);
#ifdef UNDER_CE
    HANDLE h = LocalAlloc(LMEM_FIXED, bytes);   // CE: the clipboard takes local memory as is
    if (h)
        memcpy(h, s, bytes);
#else
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (h) {
        memcpy(GlobalLock(h), s, bytes);
        GlobalUnlock(h);
    }
#endif
    bool ok = h && SetClipboardData(CF_UNICODETEXT, h);
    CloseClipboard();
    return ok;
}

wchar_t* VClipGet(HWND w)
{
    if (!OpenClipboard(w))
        return NULL;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
#ifdef UNDER_CE
    const wchar_t* p = (const wchar_t*)h;
#else
    const wchar_t* p = h ? (const wchar_t*)GlobalLock(h) : NULL;
#endif
    wchar_t* copy = p && *p ? _wcsdup(p) : NULL;
#ifndef UNDER_CE
    if (h)
        GlobalUnlock(h);
#endif
    CloseClipboard();
    return copy;
}

// vclip.h - VestaCore: the clipboard's text (the user 2026-12-07: copy and paste on a long press - VestaHome's
// keyboard, VestaNote). CE's clipboard takes and gives plain local memory, the PC's a moveable global block; here both.
#ifndef VCLIP_H
#define VCLIP_H

#include <windows.h>

bool     VClipPut(HWND w, const wchar_t* s);   // s (to its 0) as the clipboard's text; false: not put
wchar_t* VClipGet(HWND w);                     // its text, a malloc'd copy (the caller frees); NULL: no text

#endif

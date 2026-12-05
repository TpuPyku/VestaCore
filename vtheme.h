// vtheme.h - VestaCore: VestaHome's look for the programs beside it (VestaFiles first, the user 2026-11-27: "in
// VestaHome's style, with its themes"). The colours: the built-in ones, then VestaHome's Skin\skin.ini, the accent
// chosen in its "Тема" (screen.accent of VestaHome.ini, a Lada paint code), then VHContent\Skin\user_skin.ini (its
// lines win, its accent over the chosen one - as VestaHome does). Its font: Fonts\ in VestaHome's folder.
#ifndef VTHEME_H
#define VTHEME_H

#include <windows.h>

struct VTheme {
    COLORREF ink, panel, panel2, line, text, muted, dim, accent, off, ok, stop;
    bool     userAccent;          // user_skin.ini set the accent (the chosen one then not applied)
    wchar_t  vh[MAX_PATH];        // VestaHome's folder ("\ResidentFlash\VestaHome\"), "" not found
};

void VThemeDefaults(VTheme* t);   // VestaHome's built-in colours (Марс)
// A skin file's text (UTF-8, its BOM allowed): its [colors] lines over t. user: user_skin.ini (its accent noted).
void VThemeColors(VTheme* t, const char* text, bool user);
// The accents (VestaHome's "Тема", the user 2026-10-23): Lada Vesta's paints that show on the dark grey, the one table
// of every program (VestaHome's picker, its stub's splash, OSMapsCE); [0] Марс, always the orange (the user
// 2026-12-05: a theme's own colour is a tile of its own, after them - screen.accent=0).
enum { VTHEME_ACCENTS = 7 };
struct VAccent { int code; const wchar_t* name; COLORREF c; };
extern const VAccent kVAccents[VTHEME_ACCENTS];
int      VThemeAccentIndex(int code);   // its place in kVAccents; an unknown code - 0 (Марс)
COLORREF VThemeAccentColor(int code);   // its colour; an unknown code - Марс
// The accent of a Lada paint code: false - not one of them (t not changed).
bool VThemeAccent(VTheme* t, int code);
int  VThemeAccentCode(const char* ini);   // VestaHome.ini's screen.accent (its text); 0 - not there
// VestaHome.ini's screen.skin (its text): the chosen theme, a folder in VHContent\Skin (the user 2026-12-05: themes
// side by side, switched in "Тема"), its user_skin.ini and pictures over the skin. false (out "") - the standard: none,
// empty, longer than cap - 1, or not one plain folder name (no \ / :, not . or ..).
bool VThemeName(const char* ini, wchar_t* out, int cap);
// All of it from VestaHome's folder vh (ending in '\'; "" - the built-in colours only): Skin\skin.ini, the chosen
// theme's VHContent\Skin\<name>\user_skin.ini (its accent is the skin's own: screen.accent 0 or none), then
// VHContent\Skin\user_skin.ini (the card's, then the partition's over it).
void VThemeLoad(VTheme* t, const wchar_t* vh);
// VestaHome's folder: \ResidentFlash\VestaHome\, \SDMMC\VestaHome\ (as its stub looks), the PC: VestaHome\ beside
// this exe. false - none (out "").
bool VThemeFindVh(wchar_t* out);

#endif

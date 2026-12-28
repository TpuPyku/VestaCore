// vtheme.cpp - VestaCore: VestaHome's look for the programs beside it (vtheme.h).
#include <stdlib.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "vtheme.h"

void VThemeDefaults(VTheme* t)   // (VestaHome's skin.ini as installed, vh_draw.inc's built-in)
{
    memset(t, 0, sizeof(*t));
    t->ink = RGB(0x0e, 0x10, 0x13);
    t->panel = RGB(0x1a, 0x1d, 0x22);
    t->panel2 = RGB(0x23, 0x27, 0x2e);
    t->line = RGB(0x2a, 0x2f, 0x37);
    t->text = RGB(0xf5, 0xf3, 0xee);
    t->muted = RGB(0xaa, 0xb0, 0xb8);
    t->dim = RGB(0x6c, 0x72, 0x7c);
    t->accent = RGB(0xff, 0x6b, 0x1a);
    t->off = RGB(0x3d, 0x42, 0x4a);
    t->ok = RGB(0x2f, 0xbf, 0x71);
    t->stop = RGB(0xe8, 0x48, 0x3b);
}

static COLORREF* ColorOf(VTheme* t, const char* key, int n)
{
    struct Key { const char* k; size_t off; };
    static const Key keys[] = {
        { "ink", offsetof(VTheme, ink) },       { "panel", offsetof(VTheme, panel) },
        { "panel2", offsetof(VTheme, panel2) }, { "line", offsetof(VTheme, line) },
        { "text", offsetof(VTheme, text) },     { "muted", offsetof(VTheme, muted) },
        { "dim", offsetof(VTheme, dim) },       { "accent", offsetof(VTheme, accent) },
        { "off", offsetof(VTheme, off) },       { "ok", offsetof(VTheme, ok) },
        { "stop", offsetof(VTheme, stop) } };
    for (int i = 0; i < (int)(sizeof(keys) / sizeof(keys[0])); i++)
        if ((int)strlen(keys[i].k) == n && !_strnicmp(keys[i].k, key, n))
            return (COLORREF*)((char*)t + keys[i].off);
    return NULL;
}

static int HexDigit(char ch)   // -1: not one
{
    int l = ch | 32;
    return ch >= '0' && ch <= '9' ? ch - '0' : l >= 'a' && l <= 'f' ? l - 'a' + 10 : -1;
}

static bool Hex6(const char* v, int n, COLORREF* c)   // "RRGGBB" / "#RRGGBB", n its length
{
    if (n && *v == '#') {
        v++;
        n--;
    }
    if (n != 6)
        return false;
    unsigned long x = 0;
    for (int i = 0; i < 6; i++) {
        int d = HexDigit(v[i]);
        if (d < 0)
            return false;
        x = x * 16 + d;
    }
    *c = RGB(x >> 16, (x >> 8) & 255, x & 255);
    return true;
}

static const char* Word(const char* s, const char* e, int* n)   // the trimmed part of [s, e): its start, length
{
    while (s < e && (*s == ' ' || *s == '\t'))
        s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r'))
        e--;
    *n = (int)(e - s);
    return s;
}

static void ColorLine(VTheme* t, const char* s, const char* e, bool user)   // "name = RRGGBB"
{
    const char* eq = (const char*)memchr(s, '=', e - s);
    if (!eq)
        return;
    int nk, nv;
    const char* k = Word(s, eq, &nk);
    const char* v = Word(eq + 1, e, &nv);
    COLORREF* c = ColorOf(t, k, nk);
    if (c && Hex6(v, nv, c) && c == &t->accent)
        t->userAccent = user;   // (whose the last one is)
}

// One line [s, e): a section's line sets *colors; in [colors] a colour.
static void SkinLine(VTheme* t, const char* s, const char* e, bool user, bool* colors)
{
    const char* semi = (const char*)memchr(s, ';', e - s);
    int n;
    const char* w = Word(s, semi ? semi : e, &n);
    if (n && *w == '[')
        *colors = n == 8 && !_strnicmp(w, "[colors]", 8);
    else if (*colors)
        ColorLine(t, w, w + n, user);
}

void VThemeColors(VTheme* t, const char* text, bool user)
{
    if (!strncmp(text, "\xef\xbb\xbf", 3))
        text += 3;
    bool colors = true;   // (the lines before any section: VestaHome's SkinFile starts in [colors] too)
    while (*text) {
        const char* e = strchr(text, '\n');
        if (!e)
            e = text + strlen(text);
        SkinLine(t, text, e, user, &colors);
        text = *e ? e + 1 : e;
    }
}

// The paint (kraska-auto.ru/tsveta-lada-vesta, its table's swatch colour) with its hue kept and its lightness raised
// to 55 % when darker (Сердолик #811717, Криптон #172911, Дайвинг #325AA5 would not show on the grey); the light ones
// as they are (Карфаген, Булат, Платина). Марс (#CB390A) is the skin's own accent, the design's orange. (Гарфилд
// left out: too close to Марс.)
const VAccent kVAccents[VTHEME_ACCENTS] = {
    { 130, L"Марс", RGB(0xff, 0x6b, 0x1a) },     { 195, L"Сердолик", RGB(0xdc, 0x3c, 0x3c) },
    { 247, L"Карфаген", RGB(0xc3, 0xb8, 0x9c) },
    { 372, L"Криптон", RGB(0x72, 0xc0, 0x59) },  { 476, L"Дайвинг", RGB(0x4f, 0x7a, 0xca) },
    { 619, L"Булат", RGB(0xab, 0xba, 0xd8) },    { 691, L"Платина", RGB(0xee, 0xee, 0xee) } };

static int PaintAt(int code)   // -1: not a paint's code
{
    for (int i = 0; i < VTHEME_ACCENTS; i++)
        if (kVAccents[i].code == code)
            return i;
    return -1;
}

int VThemeAccentIndex(int code)
{
    int i = PaintAt(code);
    return i < 0 ? 0 : i;
}

COLORREF VThemeAccentColor(int code)
{
    return kVAccents[VThemeAccentIndex(code)].c;
}

bool VThemeAccent(VTheme* t, int code)
{
    int i = PaintAt(code);
    if (i >= 0)
        t->accent = kVAccents[i].c;
    return i >= 0;
}

static const char* IniValue(const char* ini, const char* key, int* n)   // a line's "key=": its value, its length
{
    int k = (int)strlen(key);
    for (const char* p = ini; (p = strstr(p, key)) != NULL; p++)
        if (p == ini || p[-1] == '\n') {
            const char* v = p + k;
            *n = (int)strcspn(v, "\r\n");
            return v;
        }
    return NULL;
}

int VThemeAccentCode(const char* ini)
{
    int n;
    const char* v = IniValue(ini, "screen.accent=", &n);
    return v ? atoi(v) : 0;
}

static bool FolderName(const wchar_t* s)   // one plain folder name
{
    return s[0] && wcscmp(s, L".") && wcscmp(s, L"..") && !wcspbrk(s, L"\\/:");
}

bool VThemeName(const char* ini, wchar_t* out, int cap)
{
    int n;
    const char* v = IniValue(ini, "screen.skin=", &n);
    int w = v ? MultiByteToWideChar(CP_UTF8, 0, v, n, out, cap - 1) : 0;   // (0: empty, or no room)
    out[w] = 0;
    if (FolderName(out))
        return true;
    out[0] = 0;
    return false;
}

static char* ReadText(const wchar_t* path)   // the file with a zero after it; NULL none (64 KB at most)
{
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return NULL;
    DWORD size = GetFileSize(f, NULL), got = 0;
    char* buf = size < 65536 ? (char*)malloc(size + 1) : NULL;
    if (buf && !ReadFile(f, buf, size, &got, NULL))
        got = 0;
    CloseHandle(f);
    if (buf)
        buf[got] = 0;
    return buf;
}

static void ColorsOfFile(VTheme* t, const wchar_t* dir, const wchar_t* name, bool user)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s%s", dir, name);
    path[MAX_PATH - 1] = 0;
    char* text = ReadText(path);
    if (text)
        VThemeColors(t, text, user);
    free(text);
}

// The user's skin folders, the card's first (the partition's wins - VestaHome's LoadSkin): VHContent\Skin\<sub>.
static void UserDirs(wchar_t (*dirs)[MAX_PATH], const wchar_t* vh, const wchar_t* sub)
{
#ifdef UNDER_CE
    (void)vh;
    _snwprintf(dirs[0], MAX_PATH, L"\\SDMemory\\VHContent\\Skin\\%s", sub);
    _snwprintf(dirs[1], MAX_PATH, L"\\ResidentFlash\\VHContent\\Skin\\%s", sub);
#else
    _snwprintf(dirs[0], MAX_PATH, L"%sSDMemory\\VHContent\\Skin\\%s", vh, sub);
    _snwprintf(dirs[1], MAX_PATH, L"%sVHContent\\Skin\\%s", vh, sub);
#endif
    dirs[0][MAX_PATH - 1] = dirs[1][MAX_PATH - 1] = 0;
}

static void UserColors(VTheme* t, const wchar_t* vh, const wchar_t* sub, bool user)
{
    wchar_t dirs[2][MAX_PATH];
    UserDirs(dirs, vh, sub);
    ColorsOfFile(t, dirs[0], L"user_skin.ini", user);
    ColorsOfFile(t, dirs[1], L"user_skin.ini", user);
}

void VThemeLoad(VTheme* t, const wchar_t* vh)
{
    VThemeDefaults(t);
    wcsncpy(t->vh, vh, MAX_PATH - 1);
    if (!vh[0])
        return;
    ColorsOfFile(t, vh, L"Skin\\skin.ini", false);
    wchar_t path[MAX_PATH], theme[66];   // (a name up to 63, its '\')
    _snwprintf(path, MAX_PATH, L"%sVestaHome.ini", vh);
    path[MAX_PATH - 1] = 0;
    char* ini = ReadText(path);
    int code = ini ? VThemeAccentCode(ini) : 0;
    UserColors(t, vh, L"", true);
    if (ini && VThemeName(ini, theme, 64)) {   // the theme over the user's loose file (the user 2026-12-28: an old
        wcscat(theme, L"\\");                  // Blue Mist left there kept its accent); its accent the own one
        UserColors(t, vh, theme, false);
    }
    free(ini);
    if (!t->userAccent)   // 0 / none: the skin's (the theme's) own
        VThemeAccent(t, code);
}

static int VhPlaces(wchar_t (*dirs)[MAX_PATH])   // where VestaHome may be, in order
{
#ifdef UNDER_CE
    wcscpy(dirs[0], L"\\ResidentFlash\\VestaHome\\");
    wcscpy(dirs[1], L"\\SDMMC\\VestaHome\\");
    return 2;
#else
    DWORD n = GetModuleFileName(NULL, dirs[0], MAX_PATH);
    wchar_t* s = n && n < MAX_PATH ? wcsrchr(dirs[0], L'\\') : NULL;
    if (!s || (s - dirs[0]) + 12 >= MAX_PATH)
        return 0;
    wcscpy(s + 1, L"VestaHome\\");
    return 1;
#endif
}

bool VThemeFindVh(wchar_t* out)   // (its skin there)
{
    wchar_t dirs[2][MAX_PATH], p[MAX_PATH];
    int n = VhPlaces(dirs);
    for (int i = 0; i < n; i++) {
        _snwprintf(p, MAX_PATH, L"%sSkin\\skin.ini", dirs[i]);
        p[MAX_PATH - 1] = 0;
        if (GetFileAttributes(p) != 0xFFFFFFFF) {
            wcscpy(out, dirs[i]);
            return true;
        }
    }
    out[0] = 0;
    return false;
}

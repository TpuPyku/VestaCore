// test_vkbd.cpp - vkbd.cpp on the PC: the keyboard's keys where they are, the finger's down / move / up, the held key's
// others. Exit code: the failed checks.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vkbd.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void Mid(const VKbd* b, int id, int* x, int* y)   // a key's middle
{
    RECT r;
    VKbdKeyRect(b, id, &r);
    *x = (r.left + r.right) / 2;
    *y = (r.top + r.bottom) / 2;
}

static int Tap(VKbd* b, int id)
{
    int x, y;
    Mid(b, id, &x, &y);
    VKbdDown(b, x, y);
    return VKbdUp(b, x, y);
}

// ---- the drawing, into a DIB: the plates' colours where the keys are (a key's lower left corner: no character there)
static DWORD* s_px;
static HDC    s_dc;

static COLORREF At(int x, int y)
{
    DWORD p = s_px[(480 - 1 - y) * 800 + x];   // (bottom-up)
    return RGB((p >> 16) & 255, (p >> 8) & 255, p & 255);
}

static COLORREF KeyCorner(const VKbd* b, int id)
{
    RECT r;
    VKbdKeyRect(b, id, &r);
    return At(r.left + 6, r.bottom - 7);
}

static void DrawChecks()
{
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = 800;
    bi.bmiHeader.biHeight = 480;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    HBITMAP bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, (void**)&s_px, NULL, 0);
    s_dc = CreateCompatibleDC(NULL);
    SelectObject(s_dc, bmp);
    HFONT f = CreateFont(24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Tahoma");
    VKbdLook l = { RGB(40, 40, 40), RGB(60, 60, 60), RGB(250, 120, 0), RGB(10, 10, 10), RGB(240, 240, 240),
                   RGB(150, 150, 150), RGB(90, 90, 90), f, f, f };
    VKbd b;
    RECT area = { 0, 140, 800, 470 };
    VKbdInit(&b, area, L"Готово");
    VKeysOpen(&b.k, L"", 50);
    VKbdDraw(s_dc, &b, &l);
    GdiFlush();
    Check(KeyCorner(&b, 0) == l.key && KeyCorner(&b, 3 * 16 + 9) == l.key, "draw: the letters' plates");
    Check(KeyCorner(&b, VKB_SHIFT) == l.key2 && KeyCorner(&b, VKB_OK) == l.key2, "draw: the bottom row's plates");
    int x, y;
    Mid(&b, 1 * 16 + 2, &x, &y);
    VKbdDown(&b, x, y);
    b.k.shift = true;
    b.okLit = true;
    VKbdDraw(s_dc, &b, &l);
    GdiFlush();
    Check(KeyCorner(&b, 1 * 16 + 2) == l.accent, "draw: the pressed key lit");
    Check(KeyCorner(&b, VKB_SHIFT) == l.accent && KeyCorner(&b, VKB_OK) == l.accent, "draw: Shift on, the action lit");
    Check(KeyCorner(&b, 1 * 16 + 3) == l.key, "draw: the others not");
    RECT sp;
    VKbdKeyRect(&b, VKB_SPACE, &sp);
    Check(At((sp.left + sp.right) / 2, (sp.top + sp.bottom) / 2 + 7) == l.text, "draw: the space's bar");
    VKbdUp(&b, 0, 0);
    int held = -1;
    wchar_t alts[2];
    for (int i = 0; i < 64 && held < 0; i++)
        if (i % 16 < VKeysRowLen(&b.k, i / 16) && VKeysAlts(&b.k, i / 16, i % 16, alts) == 2)
            held = i;
    Mid(&b, held, &x, &y);
    VKbdDown(&b, x, y);
    VKbdHold(&b);
    VKbdMove(&b, b.bx + b.bw + 5, y);
    VKbdDraw(s_dc, &b, &l);
    GdiFlush();
    Check(At(b.bx + 6, b.by + b.bh - 7) == l.key && At(b.bx + b.bw + 6, b.by + b.bh - 7) == l.accent,
          "draw: the bubble, the one picked lit");
    Check(At(b.bx + 10, b.by - 2) == l.edge, "draw: the bubble's frame");
    VKbd n;
    VKbdInit(&n, area, NULL);
    VKeysOpen(&n.k, L"", 50);
    memset(s_px, 0, 800 * 480 * 4);
    VKbdDraw(s_dc, &n, &l);
    GdiFlush();
    RECT bk;
    VKbdKeyRect(&n, VKB_BACK, &bk);
    Check(At(bk.right - 3, bk.bottom - 12) == l.key2, "draw: no action key - backspace to the edge");
    DeleteObject(f);
    DeleteDC(s_dc);
    DeleteObject(bmp);
}

static bool Is(const RECT& r, int l, int t, int rr, int b)
{
    return r.left == l && r.top == t && r.right == rr && r.bottom == b;
}

// The keys' exact places in an area off the screen's corner (10, 20 - 810, 350): rows of 66 (330 + the last gap / 5),
// letters 57 wide ((800 - 12 gaps of 4) / 13), each row centred; the bottom row by its units (2 2 6 2 3, or 2 2 9 2).
static void TestGeometry()
{
    VKbd b;
    RECT area = { 10, 20, 810, 350 }, r;
    VKbdInit(&b, area, L"Готово");
    VKeysOpen(&b.k, L"", 50);
    Check(VKbdKeyRect(&b, 0, &r) && Is(r, 15, 20, 72, 82), "geometry: the first letter");
    Check(VKbdKeyRect(&b, 12, &r) && Is(r, 747, 20, 804, 82), "geometry: the first row's last letter");
    Check(VKbdKeyRect(&b, 2 * 16, &r) && Is(r, 76, 152, 133, 214), "geometry: the third row (11) centred");
    Check(VKbdKeyRect(&b, VKB_SHIFT, &r) && Is(r, 10, 284, 114, 346), "geometry: Shift");
    Check(VKbdKeyRect(&b, VKB_LANG, &r) && Is(r, 118, 284, 223, 346), "geometry: the language");
    Check(VKbdKeyRect(&b, VKB_SPACE, &r) && Is(r, 227, 284, 540, 346), "geometry: the space");
    Check(VKbdKeyRect(&b, VKB_BACK, &r) && Is(r, 544, 284, 649, 346), "geometry: backspace");
    Check(VKbdKeyRect(&b, VKB_OK, &r) && Is(r, 653, 284, 810, 346), "geometry: the action key to the area's edge");
    Check(!VKbdKeyRect(&b, 13, &r) && !VKbdKeyRect(&b, 4 * 16, &r) && !VKbdKeyRect(&b, -1, &r) &&
          !VKbdKeyRect(&b, VKB_OK + 1, &r) && !VKbdKeyRect(&b, VKB_SHIFT - 1, &r), "geometry: no such keys");
    Check(VKbdHit(&b, 15, 20) == 0 && VKbdHit(&b, 71, 81) == 0, "hit: a key's first and last pixel");
    Check(VKbdHit(&b, 72, 50) == VKB_NONE && VKbdHit(&b, 40, 82) == VKB_NONE && VKbdHit(&b, 14, 50) == VKB_NONE &&
          VKbdHit(&b, 40, 19) == VKB_NONE, "hit: just past its right, bottom, left, top - none");
    Check(VKbdHit(&b, 809, 345) == VKB_OK && VKbdHit(&b, 10, 284) == VKB_SHIFT, "hit: the bottom row's corners");
    b.pressed = VKB_SHIFT;
    Check(!VKbdHoldable(&b), "holdable: not Shift");
    b.pressed = 3 * 16 + 9;
    Check(VKbdHoldable(&b), "holdable: the last row's last letter");
    VKbdInit(&b, area, NULL);
    Check(!VKbdKeyRect(&b, VKB_OK, &r), "no action key: none");
    Check(VKbdKeyRect(&b, VKB_SHIFT, &r) && Is(r, 10, 284, 115, 346), "no action key: Shift");
    Check(VKbdKeyRect(&b, VKB_LANG, &r) && Is(r, 119, 284, 224, 346), "no action key: the language");
    Check(VKbdKeyRect(&b, VKB_SPACE, &r) && Is(r, 228, 284, 700, 346), "no action key: the space wider");
    Check(VKbdKeyRect(&b, VKB_BACK, &r) && Is(r, 704, 284, 810, 346), "no action key: backspace to the edge");
    // the bubble over a held letter with others: its cells the key's size, over it by 2 gaps, centred on it
    VKbdInit(&b, area, L"Готово");
    VKeysOpen(&b.k, L"", 50);
    int held = 0, right = 0;
    wchar_t o[32];
    for (int row = 0; row < VKEYS_ROWS; row++)
        for (int c = 0; c < VKeysRowLen(&b.k, row); c++) {
            int n = VKeysAlts(&b.k, row, c, o);
            if (n <= 0)
                continue;
            VKbdKeyRect(&b, row * 16 + c, &r);
            b.pressed = row * 16 + c;
            VKbdHold(&b);
            held++;
            right += b.bn == n && b.bch[0] == o[0] && b.bw == 57 && b.bh == 62 && b.by == r.top - 62 - 8 &&
                     b.bx == 10 + VKeysBubbleX(r.left - 10, 57, n, 57, 800);
        }
    Check(held > 0 && right == held, "the bubble of every letter with others: its cells, over the key, centred");
}

int main()
{
    TestGeometry();
    VKbd b;
    RECT area = { 0, 140, 800, 470 };
    VKbdInit(&b, area, L"Готово");
    VKeysOpen(&b.k, L"", 50);
    RECT r, q;

    // where the keys are: 4 rows of letters (13, 13, 11, 10), the bottom row; all in the area, rows centred
    bool inside = true, centred = true;
    for (int row = 0; row < VKEYS_ROWS; row++) {
        int n = VKeysRowLen(&b.k, row);
        VKbdKeyRect(&b, row * 16, &r);
        VKbdKeyRect(&b, row * 16 + n - 1, &q);
        centred = centred && abs((r.left - area.left) - (area.right - q.right)) <= 1;
        for (int c = 0; c < n; c++) {
            VKbdKeyRect(&b, row * 16 + c, &r);
            inside = inside && r.left >= area.left && r.right <= area.right && r.top >= area.top && r.bottom <= area.bottom;
        }
    }
    Check(inside && centred, "keys: in the area, each row centred");
    Check(!VKbdKeyRect(&b, 0 * 16 + 13, &r) && !VKbdKeyRect(&b, 3 * 16 + 10, &r) && !VKbdKeyRect(&b, 4 * 16, &r),
          "keys: none past a row's end");
    VKbdKeyRect(&b, VKB_SHIFT, &r);
    VKbdKeyRect(&b, VKB_OK, &q);
    Check(r.left == area.left && q.right == area.right && r.bottom <= area.bottom && r.top > area.top,
          "keys: the bottom row from edge to edge");
    for (int id = VKB_SHIFT; id <= VKB_OK; id++) {
        int x, y;
        Mid(&b, id, &x, &y);
        Check(VKbdHit(&b, x, y) == id, "hit: the bottom row's keys");
    }
    int x, y;
    Mid(&b, 2 * 16 + 5, &x, &y);
    Check(VKbdHit(&b, x, y) == 2 * 16 + 5, "hit: a letter");
    Check(VKbdHit(&b, 400, area.top - 5) == VKB_NONE && VKbdHit(&b, 2, (r.top + area.top) / 2) == VKB_NONE,
          "hit: outside, beside a short row - none");

    // typing
    wchar_t want[2] = { VKeysChar(&b.k, 1, 0), 0 };
    Check(Tap(&b, 1 * 16 + 0) == VKB_TYPED && !wcscmp(b.k.text, want), "tap: the letter typed");
    Check(Tap(&b, VKB_SPACE) == VKB_TYPED && b.k.text[1] == L' ', "tap: the space");
    Check(Tap(&b, VKB_BACK) == VKB_TYPED && !wcscmp(b.k.text, want), "tap: backspace");
    Check(Tap(&b, VKB_SHIFT) == VKB_NONE && b.k.shift, "tap: Shift on");
    Check(Tap(&b, VKB_LANG) == VKB_NONE && b.k.en, "tap: the language");
    Check(Tap(&b, VKB_OK) == VKB_OK, "tap: the action key");
    Mid(&b, 1 * 16 + 0, &x, &y);
    VKbdDown(&b, x, y);
    Check(b.pressed == 16, "down: the key pressed shown");
    Mid(&b, 1 * 16 + 3, &x, &y);
    Check(VKbdUp(&b, x, y) == VKB_NONE && b.pressed == VKB_NONE && !wcscmp(b.k.text, want), "up on another key: nothing");
    Check(VKbdUp(&b, x, y) == VKB_NONE, "up without a down: nothing");
    Check(!VKbdDown(&b, 400, area.top - 5) && b.pressed == VKB_NONE, "down outside: not ours");

    // no action key: the space wider, VKB_OK none
    VKbd n;
    VKbdInit(&n, area, NULL);
    VKeysOpen(&n.k, L"", 50);
    RECT s1, s2;
    VKbdKeyRect(&b, VKB_SPACE, &s1);
    VKbdKeyRect(&n, VKB_SPACE, &s2);
    Check(!VKbdKeyRect(&n, VKB_OK, &r) && s2.right - s2.left > s1.right - s1.left, "no action key: the space takes its room");
    VKbdKeyRect(&n, VKB_BACK, &r);
    Check(r.right == area.right, "no action key: backspace at the right edge");

    // a key held: its others (VKeysAlts) over it, the finger picks one
    VKeysOpen(&b.k, L"", 50);
    int held = -1;
    wchar_t alts[2];
    for (int row = 0; row < VKEYS_ROWS && held < 0; row++)
        for (int c = 0; c < VKeysRowLen(&b.k, row) && held < 0; c++)
            if (VKeysAlts(&b.k, row, c, alts) == 2)
                held = row * 16 + c;
    Check(held >= 0, "hold: a key with two others");
    Mid(&b, held, &x, &y);
    VKbdDown(&b, x, y);
    Check(VKbdHoldable(&b), "hold: a letter with others - its timer wanted");
    VKbdHold(&b);
    Check(b.bn == 2 && b.bch[0] == alts[0] && b.bch[1] == alts[1] && b.bsel == 0, "hold: the bubble of its others");
    VKbdKeyRect(&b, held, &r);
    Check(b.by + b.bh <= r.top && b.bx >= area.left && b.bx + 2 * b.bw <= area.right, "hold: the bubble over the key, on the screen");
    Check(VKbdMove(&b, b.bx + b.bw + b.bw / 2, y) && b.bsel == 1, "hold: the finger on the second");
    Check(!VKbdMove(&b, b.bx + b.bw + b.bw / 2 + 2, y), "hold: the same one - nothing to draw");
    wchar_t two[2] = { alts[1], 0 };
    Check(VKbdUp(&b, 0, 0) == VKB_TYPED && !wcscmp(b.k.text, two) && b.bn == 0 && b.pressed == VKB_NONE,
          "hold: the one picked typed wherever the finger lifts");
    Mid(&b, VKB_SPACE, &x, &y);
    VKbdDown(&b, x, y);
    Check(!VKbdHoldable(&b), "hold: not for the bottom row");
    VKbdHold(&b);
    Check(b.bn == 0, "hold: the space has no others");
    VKbdUp(&b, x, y);
    Check(!VKbdMove(&b, 10, 10), "move: no bubble - nothing");
    DrawChecks();
    printf("vkbd: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

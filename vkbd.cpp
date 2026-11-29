// vkbd.cpp - VestaCore: the on-screen keyboard as a whole (vkbd.h).
#include "vkbd.h"

enum { kGap = 4, kRows = 5, kRound = 14 };

// The bottom row's widths in units (with the action key / without it): Shift, the language, the space, backspace, action
static const int kUnits[2][5] = { { 2, 2, 9, 2, 0 }, { 2, 2, 6, 2, 3 } };

void VKbdInit(VKbd* b, const RECT& area, const wchar_t* ok)
{
    memset(b, 0, sizeof(*b));
    b->area = area;
    b->ok = ok;
    b->pressed = VKB_NONE;
}

static int RowH(const VKbd* b)
{
    return (b->area.bottom - b->area.top + kGap) / kRows;
}

static int LetterW(const VKbd* b)
{
    return (b->area.right - b->area.left - (VKEYS_COLS - 1) * kGap) / VKEYS_COLS;
}

static bool LetterRect(const VKbd* b, int row, int col, RECT* r)
{
    int n = VKeysRowLen(&b->k, row);
    if (col < 0 || col >= n)
        return false;
    int w = LetterW(b), x0 = b->area.left + (b->area.right - b->area.left - (n * w + (n - 1) * kGap)) / 2;
    int y = b->area.top + row * RowH(b);
    SetRect(r, x0 + col * (w + kGap), y, x0 + col * (w + kGap) + w, y + RowH(b) - kGap);
    return true;
}

static bool BottomRect(const VKbd* b, int id, RECT* r)
{
    const int* u = kUnits[b->ok ? 1 : 0];
    int i = id - VKB_SHIFT;
    if (i < 0 || i > 4 || !u[i])
        return false;
    int keys = b->ok ? 5 : 4, all = 0, before = 0;
    for (int k = 0; k < 5; k++) {
        all += u[k];
        before += k < i ? u[k] : 0;
    }
    int room = b->area.right - b->area.left - (keys - 1) * kGap;
    int x = b->area.left + room * before / all + i * kGap;
    int right = i == keys - 1 ? b->area.right : b->area.left + room * (before + u[i]) / all + i * kGap;
    int y = b->area.top + 4 * RowH(b);
    SetRect(r, x, y, right, y + RowH(b) - kGap);
    return true;
}

bool VKbdKeyRect(const VKbd* b, int id, RECT* r)
{
    if (id >= VKB_SHIFT)
        return BottomRect(b, id, r);
    return id >= 0 && id / 16 < VKEYS_ROWS && LetterRect(b, id / 16, id % 16, r);
}

static bool Inside(const RECT& r, int x, int y)
{
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

static int LetterAt(const VKbd* b, int x, int y)   // a letter's id there, VKB_NONE
{
    RECT r;
    for (int row = 0; row < VKEYS_ROWS; row++)
        for (int c = 0; c < VKeysRowLen(&b->k, row); c++)
            if (LetterRect(b, row, c, &r) && Inside(r, x, y))
                return row * 16 + c;
    return VKB_NONE;
}

int VKbdHit(const VKbd* b, int x, int y)
{
    int id = LetterAt(b, x, y);
    RECT r;
    for (int k = VKB_SHIFT; k <= VKB_OK && id == VKB_NONE; k++)
        if (BottomRect(b, k, &r) && Inside(r, x, y))
            id = k;
    return id;
}

bool VKbdDown(VKbd* b, int x, int y)
{
    b->bn = 0;
    b->pressed = VKbdHit(b, x, y);
    return b->pressed != VKB_NONE;
}

bool VKbdHoldable(const VKbd* b)
{
    return b->pressed >= 0 && b->pressed < VKB_SHIFT;
}

void VKbdHold(VKbd* b)
{
    RECT r;
    if (!VKbdHoldable(b) || !VKbdKeyRect(b, b->pressed, &r))
        return;
    b->bn = VKeysAlts(&b->k, b->pressed / 16, b->pressed % 16, b->bch);
    b->bw = r.right - r.left;
    b->bh = r.bottom - r.top;
    b->bx = b->area.left + VKeysBubbleX(r.left - b->area.left, b->bw, b->bn, b->bw, b->area.right - b->area.left);
    b->by = r.top - b->bh - 2 * kGap;
    b->bsel = 0;
}

bool VKbdMove(VKbd* b, int x, int y)
{
    if (!b->bn)
        return false;
    int sel = VKeysBubbleSel(x, b->bx, b->bw, b->bn);
    bool changed = sel != b->bsel;
    b->bsel = sel;
    return changed;
}

static int Press(VKbd* b, int id)   // a key's own work
{
    switch (id) {
    case VKB_SHIFT: b->k.shift = !b->k.shift; return VKB_NONE;
    case VKB_LANG:  b->k.en = !b->k.en;       return VKB_NONE;
    case VKB_SPACE: VKeysType(&b->k, L' ');   return VKB_TYPED;
    case VKB_BACK:  VKeysBack(&b->k);         return VKB_TYPED;
    case VKB_OK:    return VKB_OK;
    }
    VKeysType(&b->k, VKeysChar(&b->k, id / 16, id % 16));
    return VKB_TYPED;
}

int VKbdUp(VKbd* b, int x, int y)
{
    int id = b->pressed;
    b->pressed = VKB_NONE;
    if (b->bn) {   // the bubble: the one picked, wherever the finger lifts
        VKeysType(&b->k, b->bch[b->bsel]);
        b->bn = 0;
        return VKB_TYPED;
    }
    if (id == VKB_NONE || VKbdHit(b, x, y) != id)
        return VKB_NONE;
    return Press(b, id);
}

// ---------------------------------------------------------------- drawing

static void Plate(HDC dc, const RECT& r, COLORREF fill, COLORREF frame)
{
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, frame);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, kRound, kRound);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(pen);
    DeleteObject(br);
}

static void Say(HDC dc, const wchar_t* s, RECT r, HFONT f, COLORREF c, UINT how)
{
    HGDIOBJ of = SelectObject(dc, f);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    DrawText(dc, s, -1, &r, how | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, of);
}

static void Shape(HDC dc, const POINT* p, int n, COLORREF c)   // an outline, 2 px
{
    HPEN pen = CreatePen(PS_SOLID, 2, c);
    HGDIOBJ op = SelectObject(dc, pen);
    Polyline(dc, p, n);
    SelectObject(dc, op);
    DeleteObject(pen);
}

static void ShiftSign(HDC dc, int x, int y, COLORREF c)   // an arrow up, hollow
{
    POINT p[8] = { { x, y - 11 }, { x + 11, y + 1 }, { x + 5, y + 1 }, { x + 5, y + 10 }, { x - 5, y + 10 },
                   { x - 5, y + 1 }, { x - 11, y + 1 }, { x, y - 11 } };
    Shape(dc, p, 8, c);
}

static void BackSign(HDC dc, int x, int y, COLORREF c)   // a tag pointing left with a cross in it
{
    POINT p[6] = { { x - 15, y }, { x - 7, y - 10 }, { x + 15, y - 10 }, { x + 15, y + 10 }, { x - 7, y + 10 }, { x - 15, y } };
    POINT a[2] = { { x - 2, y - 5 }, { x + 9, y + 5 } }, d[2] = { { x - 2, y + 5 }, { x + 9, y - 5 } };
    Shape(dc, p, 6, c);
    Shape(dc, a, 2, c);
    Shape(dc, d, 2, c);
}

static void DrawLetter(HDC dc, const VKbd* b, const VKbdLook* l, int id)
{
    RECT r;
    VKbdKeyRect(b, id, &r);
    bool down = b->pressed == id;
    Plate(dc, r, down ? l->accent : l->key, down ? l->accent : l->key);
    wchar_t ch[2] = { VKeysChar(&b->k, id / 16, id % 16), 0 }, o[2], one[2] = { 0, 0 };
    RECT m = { r.left, r.top + (r.bottom - r.top) / 4, r.right, r.bottom };
    Say(dc, ch, m, l->font, down ? l->ink : l->text, DT_CENTER | DT_VCENTER);
    int k = VKeysAlts(&b->k, id / 16, id % 16, o);   // the second right, the third left (as VestaHome had them)
    for (int i = 0; i < k; i++) {
        RECT c = { i ? r.left + 3 : r.right - 21, r.top + 2, i ? r.left + 21 : r.right - 3, r.top + 22 };
        one[0] = o[i];
        Say(dc, one, c, l->hintFont, down ? l->ink : l->hint, DT_CENTER | DT_VCENTER);
    }
}

static bool BottomLit(const VKbd* b, int id)   // pressed, Shift on, the action key lit
{
    return b->pressed == id || (id == VKB_SHIFT && b->k.shift) || (id == VKB_OK && b->okLit);
}

static void BottomSign(HDC dc, const VKbd* b, const VKbdLook* l, int id, const RECT& r, COLORREF ink)
{
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2;
    if (id == VKB_SHIFT)
        ShiftSign(dc, cx, cy, ink);
    else if (id == VKB_BACK)
        BackSign(dc, cx, cy, ink);
    else if (id == VKB_SPACE) {
        RECT bar = { cx - (r.right - r.left) / 4, cy + 6, cx + (r.right - r.left) / 4, cy + 9 };
        Plate(dc, bar, ink, ink);
    } else
        Say(dc, id == VKB_LANG ? (b->k.en ? L"ENG" : L"Рус") : b->ok, r, l->labelFont, ink, DT_CENTER | DT_VCENTER);
}

static void DrawBottom(HDC dc, const VKbd* b, const VKbdLook* l, int id)
{
    RECT r;
    if (!VKbdKeyRect(b, id, &r))
        return;
    bool lit = BottomLit(b, id);
    COLORREF fill = lit ? l->accent : l->key2;
    Plate(dc, r, fill, fill);
    BottomSign(dc, b, l, id, r, lit ? l->ink : l->text);
}

void VKbdDraw(HDC dc, const VKbd* b, const VKbdLook* l)
{
    for (int row = 0; row < VKEYS_ROWS; row++)
        for (int c = 0; c < VKeysRowLen(&b->k, row); c++)
            DrawLetter(dc, b, l, row * 16 + c);
    for (int id = VKB_SHIFT; id <= VKB_OK; id++)
        DrawBottom(dc, b, l, id);
    if (!b->bn)
        return;
    RECT f = { b->bx - kGap, b->by - kGap, b->bx + b->bn * b->bw + kGap, b->by + b->bh + kGap };
    Plate(dc, f, l->edge, l->edge);
    for (int i = 0; i < b->bn; i++) {   // the held key's others, the one under the finger lit
        RECT c = { b->bx + i * b->bw, b->by, b->bx + (i + 1) * b->bw, b->by + b->bh };
        wchar_t one[2] = { b->bch[i], 0 };
        bool sel = i == b->bsel;
        Plate(dc, c, sel ? l->accent : l->key, sel ? l->accent : l->key);
        Say(dc, one, c, l->font, sel ? l->ink : l->text, DT_CENTER | DT_VCENTER);
    }
}

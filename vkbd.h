// vkbd.h - VestaCore: the on-screen keyboard as a whole - one for every program (the user 2026-11-28: "сделай уже
// клавиатуру общую на все программы, для этого core и создавалось"). The text and the cursor are vkeys.h's; here the keys:
// where they are in the area the program gives, the finger on them (a long press: the key's others in a bubble over
// it, the finger picks one), and their drawing in the program's colours and fonts. The field (the text line) stays the
// program's (vkeys.h VKeysLayout, VKeysCursorAt).
//
// The keys' ids: a letter row * 16 + col (rows 0..3, a PC's: 13, 13, 11, 10 keys), the bottom row VKB_SHIFT...VKB_OK.
// The program: VKbdDown on its finger down (true - ours: redraw; VKbdHoldable - start its long-press timer, on it
// VKbdHold), VKbdMove, VKbdUp (VKB_TYPED - the text changed, VKB_OK - its action key).
#ifndef VKBD_H
#define VKBD_H

#include <windows.h>
#include "vkeys.h"

enum { VKB_NONE = -1, VKB_SHIFT = 100, VKB_LANG, VKB_SPACE, VKB_BACK, VKB_OK };
enum { VKB_TYPED = 1 };   // VKbdUp: the text changed (VKB_OK: the action key, VKB_NONE: nothing for the program)

struct VKbdLook {
    COLORREF key, key2;      // a letter's plate, the bottom row's
    COLORREF accent, ink;    // pressed / on (Shift, the action key lit): the plate, its text
    COLORREF text, hint;     // a key's character, its others on the corners
    COLORREF edge;           // the bubble's frame
    HFONT    font, hintFont, labelFont;   // the characters, the others, the bottom row's words
};

struct VKbd {
    VKeys          k;
    RECT           area;      // the keys' block: 4 rows of letters, then the bottom row
    const wchar_t* ok;        // the action key's word (NULL: none, the space wider)
    bool           okLit;     // the action key lit (the program's: there is something to do)
    int            pressed;   // the key under the finger, VKB_NONE
    int            bn, bsel, bx, by, bw, bh;   // the held key's bubble: its others (0: none), the one picked, its box
    wchar_t        bch[2];
};

void VKbdInit(VKbd* b, const RECT& area, const wchar_t* ok);   // (then VKeysOpen(&b->k, ...))
bool VKbdKeyRect(const VKbd* b, int id, RECT* r);              // false: no such key
int  VKbdHit(const VKbd* b, int x, int y);                     // the key there, VKB_NONE
bool VKbdDown(VKbd* b, int x, int y);                          // false: not on a key
bool VKbdHoldable(const VKbd* b);                              // a letter pressed: its long press may show others
void VKbdHold(VKbd* b);                                        // the long press: the bubble (when it has others)
bool VKbdMove(VKbd* b, int x, int y);                          // true: the bubble's pick changed
int  VKbdUp(VKbd* b, int x, int y);                            // VKB_TYPED, VKB_OK or VKB_NONE
void VKbdDraw(HDC dc, const VKbd* b, const VKbdLook* l);

#endif

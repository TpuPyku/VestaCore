// test_vpadhid.cpp - the gamepad's reports decoded (vpadhid.cpp) through a made-up HID parser that knows the
// PXN-9613's layout, fed with its reports recorded on a PC (test_vpadhid_pxn9613.txt; moved from RetroCE's test
// 2026-12-21), and the settings' button lists (vpadcfg.cpp). test_vpadhid.bat.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "vpadhid.h"
#include "vpadcfg.h"

static int s_checks, s_failed;

#define CHECK(c) Check((c) ? 1 : 0, #c, __LINE__)

static void Check(int ok, const char* what, int line)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL line %d: %s\n", line, what);
    }
}

// ---- the gamepad's reports: a made-up HidP parser of the PXN-9613's layout

static unsigned char s_rep[10];
static int s_dummy;

static LONG WINAPI FakeCaps(void* pp, PadHidCaps* c)
{
    memset(c, 0, sizeof(*c));
    c->UsagePage = 1;
    c->Usage = (USHORT)(pp == &s_dummy ? 2 : 5);   // (s_dummy: a mouse)
    c->InputReportByteLength = 10;
    c->NumberInputValueCaps = 7;
    return 0x00110000;
}

static void Vc(PadHidValueCaps* c, USHORT page, USHORT usage, int bits, LONG lmax)
{
    memset(c, 0, sizeof(*c));
    c->UsagePage = page;
    c->UsageMin = c->UsageMax = usage;
    c->BitSize = (USHORT)bits;
    c->LogicalMax = lmax;
}

static LONG WINAPI FakeValueCaps(int type, PadHidValueCaps* c, USHORT* n, void*)
{
    if (type != 1 || *n < 7)
        return 0;
    Vc(&c[0], 1, 0x39, 4, 7);   // the order Windows gave (test_vpadhid_pxn9613.txt)
    Vc(&c[1], 1, 0x35, 8, 255);
    Vc(&c[2], 1, 0x32, 8, 255);
    Vc(&c[3], 1, 0x31, 8, 255);
    Vc(&c[4], 1, 0x30, 8, 255);
    Vc(&c[5], 2, 0xC5, 8, 255);
    Vc(&c[6], 2, 0xC4, 8, 255);
    *n = 7;
    return 0x00110000;
}

static LONG WINAPI FakeUsages(int, USHORT page, USHORT, USHORT* list, ULONG* n, void*, const void* r, ULONG len)
{
    const unsigned char* b = (const unsigned char*)r;
    unsigned bits = b[1] | b[2] << 8;
    ULONG k = 0;
    if (len != 10)
        return 0;
    for (int i = 0; i < 15 && page == 9; i++)
        if (bits >> i & 1)
            list[k++] = (USHORT)(i + 1);
    if (page == 0x0C && bits >> 15)
        list[k++] = 0x223;
    *n = k;
    return 0x00110000;
}

static LONG WINAPI FakeValue(int, USHORT page, USHORT, USHORT usage, ULONG* v, void*, const void* r, ULONG)
{
    const unsigned char* b = (const unsigned char*)r;
    static const struct { USHORT page, usage; int at; } kAt[] = {
        { 1, 0x30, 4 }, { 1, 0x31, 5 }, { 1, 0x32, 6 }, { 1, 0x35, 7 }, { 2, 0xC5, 8 }, { 2, 0xC4, 9 },
    };
    if (page == 1 && usage == 0x39) {
        *v = b[3] & 15;
        return 0x00110000;
    }
    for (int i = 0; i < 6; i++)
        if (kAt[i].page == page && kAt[i].usage == usage) {
            *v = b[kAt[i].at];
            return 0x00110000;
        }
    return 0;
}

static const PadHidApi kFake = { FakeCaps, FakeValueCaps, FakeUsages, FakeValue, 1 };

static bool NextReport(FILE* f)   // the fixture's next report line into s_rep
{
    char line[200];
    while (fgets(line, sizeof(line), f)) {
        if (line[0] < '0' || line[0] > '9')
            continue;
        char* p = strchr(line, ' ');
        for (int i = 0; i < 10 && p; i++)
            s_rep[i] = (unsigned char)strtoul(p, &p, 16);
        return true;
    }
    return false;
}

static void TestPadLayout()
{
    PadLayout lay;
    const char* why;
    CHECK(!PadLayoutMake(kFake, &s_dummy, &lay, &why) && !strcmp(why, "not a gamepad or a joystick"));
    CHECK(PadLayoutMake(kFake, NULL, &lay, &why) && lay.reportLen == 10 && lay.usage == 5);
    CHECK(lay.nvalues == 7);
    CHECK(lay.values[0].to == kPadHat && lay.values[0].lmax == 7);
    CHECK(lay.values[4].to == VPA_X && lay.values[1].to == VPA_RZ);
    CHECK(lay.values[5].to == VPA_BRAKE && lay.values[6].to == VPA_ACCEL);
    CHECK(PadValueTo(1, 0x38) == -2 && PadValueTo(2, 0xBB) == -2 && PadValueTo(1, 0x34) == VPA_RY);
}

static void TestPadReports()
{
    PadLayout lay;
    const char* why;
    PadLayoutMake(kFake, NULL, &lay, &why);
    FILE* f = fopen("test_vpadhid_pxn9613.txt", "r");
    CHECK(f != NULL);
    if (!f)
        return;
    int n = 0, hats = 0, buttons = 0, brake = 0, accel = 0, stick = 0;
    unsigned long seen = 0;
    VPadState st;
    while (NextReport(f)) {
        PadDecode(kFake, lay, s_rep, 10, &st);
        if (n == 0)   // the first: at rest (the right stick's Rz 0x89 - its play)
            CHECK(st.buttons == 0 && st.hat == -1 && st.axis[VPA_X] == 0 && st.axis[VPA_RZ] == 9 &&
                  st.axis[VPA_BRAKE] == -128 && st.axesHave == 0xE7);
        n++;
        seen |= st.buttons;
        hats += st.hat >= 0;
        brake += st.axis[VPA_BRAKE] == 127;
        accel += st.axis[VPA_ACCEL] == 127;
        stick += st.axis[VPA_Y] <= -12;
    }
    fclose(f);
    CHECK(n == 415);
    CHECK(hats == 4);                         // the d-pad: up, right, down, left once each (0 2 4 6)
    // the buttons pressed: 1 2 4 5 (the four), 7 8 (LB RB), 9 10 (RT LT digital), 11 12 (Select Start), 14 15 (the
    // sticks), Home (the consumer key)
    CHECK(seen == (1UL | 2UL | 8UL | 16UL | 64UL | 128UL | 256UL | 512UL | 1UL << 10 | 1UL << 11 | 1UL << 13 |
                   1UL << 14 | 1UL << VPAD_HOME));
    CHECK(brake == 3 && accel == 5);          // the triggers pulled all the way
    CHECK(stick > 0);
    s_rep[2] = 0x80;                          // Home: the consumer key
    PadDecode(kFake, lay, s_rep, 10, &st);
    CHECK(st.buttons & 1UL << VPAD_HOME);
}

// ---- the settings' button lists

static void TestButtonMask()
{
    CHECK(VPadButtonMask("1,4") == 9);
    CHECK(VPadButtonMask(" 2 , 5 ") == 18);
    CHECK(VPadButtonMask("home") == 1UL << VPAD_HOME);
    CHECK(VPadButtonMask("home,13") == (1UL << VPAD_HOME | 1UL << 12));
    CHECK(VPadButtonMask("30") == 1UL << 29);
    CHECK(VPadButtonMask("0,31,x") == 0);          // out of 1..30, not a number: nothing
    CHECK(VPadButtonMask("") == 0);
}

int main()
{
    TestPadLayout();
    TestPadReports();
    TestButtonMask();
    printf("test_vpadhid: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

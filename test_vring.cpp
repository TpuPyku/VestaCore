// test_vring.cpp - vring.cpp on the PC (test_vring.bat): the sine, a ring's and a disc's coverage at points, their
// areas against the exact ones, the parts' ends (rays, more than half a turn, round caps).
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "vring.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void CheckNear(int got, int want, int tol, const char* what)
{
    if (abs(got - want) > tol)
        printf("  (%s: %d, want %d +- %d)\n", what, got, want, tol);
    Check(abs(got - want) <= tol, what);
}

enum { P = kVRingSub };   // a pixel

static double Area(const VRing* r)   // px^2 covered: every pixel's centre round the ring's
{
    int e = r->ro / P + 2;
    double s = 0;
    for (int y = -e; y < e; y++)
        for (int x = -e; x < e; x++)
            s += VRingCov(r, x * P + P / 2, y * P + P / 2) / 255.0;
    return s;
}

static double DiscArea(int rad)
{
    int e = rad / P + 2;
    double s = 0;
    for (int y = -e; y < e; y++)
        for (int x = -e; x < e; x++)
            s += VDiscCov(x * P + P / 2, y * P + P / 2, rad) / 255.0;
    return s;
}

static void CheckArea(double got, double want, const char* what)
{
    if (fabs(got - want) > want * 0.005 + 1)
        printf("  (%s: %.1f, want %.1f)\n", what, got, want);
    Check(fabs(got - want) <= want * 0.005 + 1, what);
}

static void TestSin()
{
    Check(VRingSin(0) == 0, "sin 0");
    Check(VRingSin(900) == 16384, "sin 90");
    Check(VRingSin(1800) == 0, "sin 180");
    Check(VRingSin(2700) == -16384, "sin 270");
    Check(VRingSin(450) == 11585, "sin 45");
    Check(VRingSin(300) == 8192, "sin 30");
    Check(VRingSin(5) == 143, "sin 0.5: between the table's degrees");
    Check(VRingSin(4) == 114, "sin 0.4: rounded");
    Check(VRingSin(899) == 16384, "sin 89.9");
    Check(VRingSin(1200) == 14189, "sin 120: the second quarter mirrored");
    Check(VRingSin(2100) == -8192, "sin 210: the third negative");
    Check(VRingSin(3300) == -8192, "sin 330: the fourth");
    Check(VRingSin(3605) == 143, "past a turn");
    Check(VRingSin(-5) == -143, "below 0");
    Check(VRingSin(-3595) == 143, "below a turn back");
    Check(VRingCos(0) == 16384, "cos 0");
    Check(VRingCos(900) == 0, "cos 90");
    Check(VRingCos(1200) == -8192, "cos 120");
    Check(VRingCos(2700) == 0, "cos 270");
    for (int a = 0; a <= 3600; a += 10)
        if (VRingSin(a) != (int)floor(16384 * sin(a * 3.14159265358979 / 1800) + 0.5)) {
            printf("  (sin %d: %d)\n", a, VRingSin(a));
            Check(false, "whole degrees: exact");
            break;
        }
    for (int a = -3600; a <= 7200; a += 7) {
        double s = 16384 * sin(a * 3.14159265358979 / 1800), c = 16384 * cos(a * 3.14159265358979 / 1800);
        if (fabs(VRingSin(a) - s) > 3 || fabs(VRingCos(a) - c) > 3) {
            printf("  (a %d: sin %d / %.1f, cos %d / %.1f)\n", a, VRingSin(a), s, VRingCos(a), c);
            Check(false, "sin, cos within 3 / 16384 everywhere");
            break;
        }
    }
}

static void TestWhole()
{
    VRing r;
    VRingSet(&r, 60 * P, 48 * P, 0, 3600, 0);
    Check(VRingCov(&r, 54 * P, 0) == 255 && VRingCov(&r, 0, 54 * P) == 255 && VRingCov(&r, -54 * P, 0) == 255 &&
              VRingCov(&r, 0, -54 * P) == 255, "the band's middle: covered all round");
    Check(VRingCov(&r, 0, 0) == 0 && VRingCov(&r, 40 * P, 0) == 0 && VRingCov(&r, 70 * P, 0) == 0, "in, out: not");
    CheckNear(VRingCov(&r, 60 * P, 0), 128, 1, "on the outer edge: half");
    CheckNear(VRingCov(&r, 48 * P, 0), 128, 1, "on the inner edge: half");
    CheckNear(VRingCov(&r, 0, -60 * P), 128, 1, "the outer edge up");
    Check(VRingCov(&r, 60 * P - 8, 0) == 255 && VRingCov(&r, 60 * P + 8, 0) == 0, "outer: half a pixel in, out");
    Check(VRingCov(&r, 48 * P + 8, 0) == 255 && VRingCov(&r, 48 * P - 8, 0) == 0, "inner: half a pixel in, out");
    CheckNear(VRingCov(&r, 60 * P + 4, 0), 64, 1, "outer: a quarter pixel out");
    CheckNear(VRingCov(&r, 48 * P + 4, 0), 191, 1, "inner: a quarter pixel in");
    int last = 256, down = 1;
    for (int d = 59 * P; d <= 61 * P; d++) {
        int c = VRingCov(&r, d, 0);
        down &= c <= last;
        last = c;
    }
    Check(down != 0, "across the outer edge: only less");
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48), "the whole ring's area");
    VRingSet(&r, 60 * P, 48 * P, 900, 5000, 0);
    Check(r.span == 3600, "more than a turn: the whole ring");
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48), "more than a turn: the whole area");
    VRingSet(&r, 10 * P, 4 * P, 0, 3600, 0);
    CheckArea(Area(&r), 3.14159265 * (100 - 16), "a small ring's area");
    VRingSet(&r, 5 * P, 0, 0, 3600, 0);
    Check(VRingCov(&r, 0, 0) == 255 && VRingCov(&r, 3, -4) == 255, "no hole: a disc, its centre too");
    CheckArea(Area(&r), 3.14159265 * 25, "no hole: a disc's area");
}

static void TestNone()
{
    VRing r;
    VRingSet(&r, 60 * P, 48 * P, 900, 900, VRING_CAP0 | VRING_CAP1);
    Check(r.span == 0 && VRingCov(&r, 0, 54 * P) == 0 && Area(&r) == 0, "no length: nothing, caps neither");
    VRingSet(&r, 60 * P, 48 * P, 900, 400, VRING_CAP0);
    Check(r.span == 0 && Area(&r) == 0, "backwards: nothing");
}

static void TestQuarter()
{
    VRing r;
    VRingSet(&r, 60 * P, 48 * P, 0, 900, 0);   // from the right down
    int m = 54 * 7071 / 10000 * P;
    Check(VRingCov(&r, m, m) == 255, "45 degrees: in");
    Check(VRingCov(&r, -m, m) == 0 && VRingCov(&r, m, -m) == 0 && VRingCov(&r, -m, -m) == 0, "the other quarters");
    CheckNear(VRingCov(&r, 54 * P, 0), 128, 1, "on the start's ray: half");
    CheckNear(VRingCov(&r, 0, 54 * P), 128, 1, "on the end's ray: half");
    Check(VRingCov(&r, 54 * P, 8) == 255 && VRingCov(&r, 54 * P, -8) == 0, "the start: half a pixel either side");
    Check(VRingCov(&r, -8, 54 * P) == 0 && VRingCov(&r, 8, 54 * P) == 255, "the end: half a pixel either side");
    CheckNear(VRingCov(&r, 54 * P, 4), 191, 1, "the start: a quarter pixel in");
    CheckNear(VRingCov(&r, 4, 54 * P), 191, 1, "the end: a quarter pixel in");
    CheckNear(VRingCov(&r, 36 * P, 48 * P), 128, 1, "the outer edge between: 36, 48 is 60 away");
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48) / 4, "a quarter's area");
    VRingSet(&r, 60 * P, 48 * P, 1800, 2700, 0);   // from the left up
    Check(VRingCov(&r, -m, -m) == 255 && VRingCov(&r, m, m) == 0 && VRingCov(&r, -m, m) == 0, "180..270: up left");
    VRingSet(&r, 60 * P, 48 * P, 3150, 4050, 0);   // round 0
    Check(VRingCov(&r, 54 * P, 0) == 255 && VRingCov(&r, 0, 54 * P) == 0 && VRingCov(&r, 0, -54 * P) == 0,
          "315..405: round the right");
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48) / 4, "315..405: a quarter");
}

static void TestBig()
{
    VRing r;
    VRingSet(&r, 60 * P, 48 * P, 1500, 3900, 0);   // the gauges' 240 degrees
    Check(VRingCov(&r, 0, -54 * P) == 255 && VRingCov(&r, -54 * P, 0) == 255 && VRingCov(&r, 54 * P, 0) == 255,
          "240: up, left, right");
    Check(VRingCov(&r, 0, 54 * P) == 0, "240: not down");
    int sx = 54 * P * -8660 / 10000, sy = 54 * P / 2;   // 150 degrees
    CheckNear(VRingCov(&r, sx, sy), 128, 1, "240: on the start's ray");
    CheckNear(VRingCov(&r, -sx, sy), 128, 1, "240: on the end's ray");
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48) * 2 / 3, "240: two thirds");
    VRingSet(&r, 60 * P, 48 * P, 0, 1800, 0);
    Check(VRingCov(&r, 0, 54 * P) == 255 && VRingCov(&r, 0, -54 * P) == 0, "a half: down only");
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48) / 2, "a half's area");
    VRingSet(&r, 60 * P, 48 * P, 0, 1801, 0);
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48) / 2, "just past a half");
    VRingSet(&r, 60 * P, 48 * P, 0, 3599, 0);
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48), "all but a tenth of a degree");
    VRingSet(&r, 60 * P, 48 * P, 1500, 1510, 0);
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48) / 360, "a degree: a sliver");
}

static void TestCaps()
{
    VRing r;
    VRingSet(&r, 60 * P, 48 * P, 0, 900, 0);
    Check(VRingCov(&r, -3 * P, 54 * P) == 0, "no cap: nothing past the end");
    VRingSet(&r, 60 * P, 48 * P, 0, 900, VRING_CAP1);
    Check(r.kr == 6 * P && r.k1x == 0 && r.k1y == 54 * P, "the end's cap: half the band round its middle");
    Check(VRingCov(&r, -3 * P, 54 * P) == 255, "the end's cap: past the end");
    CheckNear(VRingCov(&r, -6 * P, 54 * P), 128, 1, "the end's cap: its edge half");
    Check(VRingCov(&r, -7 * P, 54 * P) == 0, "the end's cap: no more");
    Check(VRingCov(&r, 54 * P, -3 * P) == 0, "the start: still square");
    Check(VRingCov(&r, 0, 54 * P) == 255, "on the end's ray: whole with the cap");
    CheckArea(Area(&r), 3.14159265 * ((60 * 60 - 48 * 48) / 4.0 + 36 / 2.0), "a quarter and half a cap");
    VRingSet(&r, 60 * P, 48 * P, 0, 900, VRING_CAP0);
    Check(r.k0x == 54 * P && r.k0y == 0, "the start's cap: on the start's ray");
    Check(VRingCov(&r, 54 * P, -3 * P) == 255 && VRingCov(&r, -3 * P, 54 * P) == 0, "the start's cap only");
    VRingSet(&r, 60 * P, 48 * P, 1500, 3900, VRING_CAP0 | VRING_CAP1);
    CheckArea(Area(&r), 3.14159265 * ((60 * 60 - 48 * 48) * 2 / 3.0 + 36), "240 with both caps");
    VRingSet(&r, 60 * P, 48 * P, 0, 3600, VRING_CAP0 | VRING_CAP1);
    CheckArea(Area(&r), 3.14159265 * (60 * 60 - 48 * 48), "the whole ring: caps add nothing");
}

static void TestDisc()
{
    Check(VDiscCov(0, 0, 9 * P) == 255, "the disc's centre");
    Check(VDiscCov(8 * P, 0, 9 * P) == 255 && VDiscCov(0, -8 * P, 9 * P) == 255, "a pixel in");
    CheckNear(VDiscCov(9 * P, 0, 9 * P), 128, 1, "its edge: half");
    CheckNear(VDiscCov(9 * P - 4, 0, 9 * P), 191, 1, "a quarter pixel in");
    Check(VDiscCov(9 * P + 8, 0, 9 * P) == 0 && VDiscCov(9 * P - 8, 0, 9 * P) == 255, "half a pixel out, in");
    Check(VDiscCov(-12 * P, 3, 9 * P) == 0, "out");
    CheckArea(DiscArea(9 * P), 3.14159265 * 81, "the disc's area");
    CheckArea(DiscArea(3 * P), 3.14159265 * 9, "a small disc's area");
    Check(VDiscCov(0, 0, 0) == 0 && VDiscCov(3, 0, -P) == 0, "no radius: nothing");
}

int main()
{
    TestSin();
    TestWhole();
    TestNone();
    TestQuarter();
    TestBig();
    TestCaps();
    TestDisc();
    printf("test_vring: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// test_veq.cpp - veq.cpp on the PC: the fine equalizer's response, its headroom, untouched when flat.
#include "veq.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

enum { kRate = 44100, kN = 44100 };
static short s_pcm[kN * 2];

static void Sine(double hz, double amp)   // stereo: the sine left, silence right
{
    for (int i = 0; i < kN; i++) {
        s_pcm[i * 2] = (short)(amp * sin(2 * 3.14159265358979 * hz * i / kRate));
        s_pcm[i * 2 + 1] = 0;
    }
}

static double Level(int ch)   // the RMS of the last half second, of one channel
{
    double s = 0;
    for (int i = kN / 2; i < kN; i++)
        s += (double)s_pcm[i * 2 + ch] * s_pcm[i * 2 + ch];
    return sqrt(s / (kN / 2));
}

static double Db(double a, double b)
{
    return 20 * log10(a / b);
}

static double Through(const int* g, double hz, double amp)   // the gain (dB) of the equalizer at hz
{
    Eq e;
    EqInit(&e, g, kRate, 2);
    Sine(hz, amp);
    double in = Level(0);
    EqRun(&e, s_pcm, kN);
    return Db(Level(0), in);
}

static void TestFlat()
{
    int g[EQ_BANDS] = { 0 };
    Eq e;
    EqInit(&e, g, kRate, 2);
    Sine(440, 20000);
    static short copy[kN * 2];
    memcpy(copy, s_pcm, sizeof(copy));
    EqRun(&e, s_pcm, kN);
    Check(!memcmp(copy, s_pcm, sizeof(copy)), "flat: the sound untouched");
}

static void TestBands()
{
    int g[EQ_BANDS] = { 0 };
    g[5] = 60;   // 1 kHz +6 dB: the rest as it was (the user 29.11: a boost dimmed the other bands)
    double at = Through(g, 1000, 8000), away = Through(g, 100, 8000);
    Check(fabs(at - away - 6) < 0.6, "+6 dB at 1 kHz: 6 dB above the away bands");
    Check(fabs(at - 6) < 0.6 && fabs(away) < 0.5, "+6 dB: the peak up 6, the rest untouched (no fixed headroom)");
    g[5] = -120;
    at = Through(g, 1000, 8000);
    away = Through(g, 100, 8000);
    Check(fabs(at + 12) < 1.5 && fabs(away) < 0.5, "-12 dB at 1 kHz: cut there only, no headroom for cuts");
    memset(g, 0, sizeof(g));
    g[0] = 120;
    at = Through(g, 31, 8000);
    Check(fabs(at - 12) < 1.0 && fabs(Through(g, 4000, 8000)) < 0.5, "31 Hz +12: the bass up, the highs as they were");
    g[0] = 30;
    Check(fabs(Through(g, 1000, 8000)) < 0.2 && fabs(Through(g, 4000, 8000)) < 0.2,
          "31 Hz +3 (a small rise): the mids and highs not dimmed");
    for (int i = 0; i < EQ_BANDS; i++)
        g[i] = -60;   // every band down: no headroom, all 6 dB lower (not taken as flat)
    Check(Through(g, 1000, 8000) < -5, "all bands -6: lower everywhere (the neighbours add up)");
    memset(g, 0, sizeof(g));
    g[5] = -120;
    Eq e1;
    EqInit(&e1, g, kRate, 1);
    short one[4] = { 30000, 0, 0, 0 };
    EqRun(&e1, one, 4);
    Check(one[0] != 30000, "the first sample is filtered too");
    memset(g, 0, sizeof(g));
    g[0] = 5;   // half a dB: a fine step
    double half = Through(g, 4000, 8000) - Through(g, 31, 8000);
    Check(half < -0.3 && half > -0.7, "0.5 dB: a step of half a decibel");
}

// The boosts' room: a limiter at the output, not a fixed cut of everything - the loud parts only, and let go after
static void TestLimit()
{
    int g[EQ_BANDS] = { 0 };
    g[0] = 120;   // 31 Hz +12 dB, a full-scale bass: 4 times over the top
    Eq e;
    EqInit(&e, g, kRate, 2);
    Sine(31, 30000);
    EqRun(&e, s_pcm, kN);
    int clipped = 0, peak = 0;
    for (int i = kN / 2; i < kN; i++) {
        int a = abs(s_pcm[i * 2]);
        clipped += a >= 32767;
        peak = a > peak ? a : peak;
    }
    Check(clipped == 0 && peak > 28000, "a loud boosted bass: held under the top, not clipped, the room used");
    for (int i = 0; i < kN; i++) {   // loud bass for a quarter second, then a quiet 1 kHz
        double t = (double)i / kRate;
        s_pcm[i * 2] = (short)(i < kN / 4 ? 30000 * sin(2 * 3.14159265358979 * 31 * t)
                                          : 3000 * sin(2 * 3.14159265358979 * 1000 * t));
        s_pcm[i * 2 + 1] = 0;
    }
    Eq f;
    EqInit(&f, g, kRate, 2);
    EqRun(&f, s_pcm, kN);
    Check(fabs(Db(Level(0), 3000 / sqrt(2.0))) < 0.3, "after the loud part: the quiet one at its full level again");
}

static void TestSafe()
{
    int g[EQ_BANDS];
    for (int i = 0; i < EQ_BANDS; i++)
        g[i] = 500;   // (clamped to 12 dB)
    Eq e;
    EqInit(&e, g, kRate, 2);
    Sine(1000, 32767);
    EqRun(&e, s_pcm, kN);
    bool smooth = true;   // no wrap-around: loud neighbours never flip from one sign's top to the other's
    for (int i = 1; i < kN; i++)
        smooth &= !((s_pcm[i * 2] > 16000 && s_pcm[i * 2 - 2] < -16000) ||
                    (s_pcm[i * 2] < -16000 && s_pcm[i * 2 - 2] > 16000));
    Check(smooth, "all at the most, a full-scale sine: no wrap-around");
    TestLimit();
    Check(Level(1) == 0, "the right channel silent stays silent");
    Eq z;
    EqInit(&z, g, 22050, 1);
    Check(z.run.n == 9, "22050 Hz: 16 kHz above its limit - left out");
    short imp[4000] = { 0 };
    imp[0] = 30000;
    EqRun(&z, imp, 4000);
    Check(imp[3999] == 0 && imp[3998] == 0, "an impulse dies away (stable at the most)");
    int flat[EQ_BANDS] = { 0 };
    EqChange(&e, flat);
    Sine(440, 20000);
    static short copy[kN * 2];
    memcpy(copy, s_pcm, sizeof(copy));
    EqRun(&e, s_pcm, kN);
    Check(!memcmp(copy, s_pcm, sizeof(copy)), "changed to flat while running: untouched again");
}

static void TestTwoChanges()   // two changes before the next run (a slider dragged): the last one filters
{
    int flat[EQ_BANDS] = { 0 }, boost[EQ_BANDS], mid[EQ_BANDS];
    for (int i = 0; i < EQ_BANDS; i++) {
        boost[i] = 120;
        mid[i] = i % 2 ? -60 : 45;
    }
    static Eq e, f;
    EqInit(&e, flat, kRate, 2);
    EqChange(&e, boost);
    EqChange(&e, mid);
    EqInit(&f, mid, kRate, 2);
    static short a[kN * 2];
    Sine(1000, 8000);
    memcpy(a, s_pcm, sizeof(a));
    EqRun(&e, a, kN);
    EqRun(&f, s_pcm, kN);
    Check(!memcmp(a, s_pcm, sizeof(a)), "two changes, then a run: as set with the last one");
    EqChange(&e, flat);
    Sine(1000, 8000);
    memcpy(a, s_pcm, sizeof(a));
    EqRun(&e, a, kN);
    Check(!memcmp(a, s_pcm, sizeof(a)), "then flat: untouched");
    EqInit(&f, boost, kRate, 2);
    e.seq++;            // another thread inside EqChange: its set half written
    e.next = f.run;
    Sine(1000, 8000);
    memcpy(a, s_pcm, sizeof(a));
    EqRun(&e, a, kN);
    Check(!memcmp(a, s_pcm, sizeof(a)), "a change being written: the run keeps the set it has (flat)");
    e.seq++;            // written
    EqRun(&e, a, kN);
    Check(memcmp(a, s_pcm, sizeof(a)) != 0, "written: the next run takes it");
}

static void TestText()
{
    int g[EQ_BANDS] = { -120, -5, 0, 5, 10, 20, 30, 40, 50, 120 }, b[EQ_BANDS];
    char t[120];
    Check(EqGainsText(g, t, sizeof(t)) > 0 && !strcmp(t, "-120,-5,0,5,10,20,30,40,50,120"), "text: written");
    Check(EqGainsParse(t, b) && !memcmp(g, b, sizeof(g)), "text: read back");
    Check(!EqGainsParse("1,2,3", b), "text: too few - none");
    Check(!EqGainsParse("1,2,3,4,5,6,7,8,9,x", b), "text: not a number - none");
    Check(EqGainsText(g, t, 10) < 0, "text: no room - none");
}

int main()
{
    TestFlat();
    TestBands();
    TestSafe();
    TestTwoChanges();
    TestText();
    printf("test_veq: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

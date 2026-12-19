// test_vobd.cpp - OBD2 and UDS through the CAN module (vobd.cpp) on the PC (test_vobd.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vobd.h"
#include "vcan3.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void Frames()
{
    // the request from the analysis of the module 1.39: UDS 19 02 08 to the engine's ECU
    static const unsigned char want[16] = { 0, 0, 0, 0, 0x07, 0xE0, 0x03, 0x19, 0x02, 0x08, 0xAA, 0xAA, 0xAA, 0xAA,
                                            0xFC, 0x4B };
    unsigned char f[16], q[3] = { 0x19, 0x02, 0x08 };
    memset(f, 0x55, 16);
    Check(VObdRequest(f, kVObdEngine, q, 3) && !memcmp(f, want, 16), "request: the known frame byte by byte");
    Check(VCan3Valid(f), "request: the module's frame (its sum)");
    unsigned char eight[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    Check(!VObdRequest(f, kVObdEngine, eight, 8), "request: 8 bytes - not a single frame");
    Check(!VObdRequest(f, kVObdEngine, eight, 0), "request: nothing - none");
    unsigned char seven[16];
    Check(VObdRequest(seven, kVObdBody, eight, 7) && seven[4] == 0x07 && seven[5] == 0x45 && seven[6] == 7 &&
          seven[13] == 7 && VCan3Valid(seven), "request: 7 bytes fill the frame, the body's ID");
    Check(VObdRequest(seven, kVObdAmt, eight, 3) && seven[4] == 0x07 && seven[5] == 0xE1 && kVObdAmtAns == 0x7E9,
          "request: the AMT unit's ID, its answer's");
    static const unsigned char flow[16] = { 0, 0, 0, 0, 0x07, 0xE0, 0x30, 0, 0, 0, 0, 0, 0, 0, 0xFE, 0xE9 };
    VObdFlow(f, kVObdEngine);
    Check(!memcmp(f, flow, 16) && VCan3Valid(f), "flow control: 30 00 00, all the rest at once");
    unsigned char d[8] = { 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80 };
    VObdFrame(f, 0x7E8, d);
    Check(f[2] == 0 && f[3] == 0 && f[4] == 0x07 && f[5] == 0xE8 && !memcmp(f + 6, d, 8) && VCan3Valid(f),
          "frame: the ID and the data");
    VObdFrame(f, 0x18DAF110, d);
    Check(f[2] == 0x18 && f[3] == 0xDA && f[4] == 0xF1 && f[5] == 0x10, "frame: a 29-bit ID, all four bytes");
    unsigned char one[16], q1[1] = { 0x09 };
    Check(VObdRequest(one, kVObdEngine, q1, 1) && one[6] == 1 && one[7] == 0x09 && one[8] == 0xAA,
          "request: one byte - the shortest");
}

static void Answer(unsigned char* f, int id, const unsigned char* d8)
{
    VObdFrame(f, id, d8);
}

// ESP's DID 4BA3 (2026-12-19): 263 bytes - a first frame and 37 consecutive ones, the numbers round 2F -> 20
static void Rx263()
{
    VObdRx rx;
    unsigned char f[16], d[8], want[263];
    for (int i = 0; i < 263; i++)
        want[i] = (unsigned char)(i * 7 + 1);
    VObdRxStart(&rx, 0x760);
    d[0] = 0x11;
    d[1] = 0x07;
    memcpy(d + 2, want, 6);
    Answer(f, 0x760, d);
    Check(VObdRxFeed(&rx, f) == VOBD_FLOW && rx.len == 263, "rx 263: the first frame - flow control asked");
    int r = VOBD_MORE, frames = 0;
    for (int at = 6; at < 263 && r == VOBD_MORE; at += 7) {
        memset(d, 0xAA, 8);
        d[0] = (unsigned char)(0x20 | ((frames + 1) & 15));
        memcpy(d + 1, want + at, 263 - at < 7 ? 263 - at : 7);
        Answer(f, 0x760, d);
        r = VObdRxFeed(&rx, f);
        frames++;
    }
    Check(r == VOBD_DONE && frames == 37 && rx.have == 263 && !memcmp(rx.buf, want, 263),
          "rx 263: put together whole (the padding of the last frame left out)");
}

static void Rx()
{
    VObdRx rx;
    unsigned char f[16];
    VObdRxStart(&rx, kVObdEngineAns);
    unsigned char sf[8] = { 0x04, 0x43, 0x01, 0x01, 0x33, 0xAA, 0xAA, 0xAA };
    Answer(f, kVObdBodyAns, sf);
    Check(VObdRxFeed(&rx, f) == VOBD_OTHER, "rx: another ID's - not ours");
    Answer(f, kVObdEngineAns, sf);
    Check(VObdRxFeed(&rx, f) == VOBD_DONE && rx.len == 4 && !memcmp(rx.buf, sf + 1, 4), "rx: a single frame");
    VObdRxStart(&rx, kVObdBodyAns);
    unsigned char ff[8] = { 0x10, 0x0B, 0x59, 0x02, 0xFF, 0x91, 0x23, 0x45 };
    unsigned char cf[8] = { 0x21, 0x2F, 0x01, 0x33, 0x00, 0x08, 0xAA, 0xAA };
    Answer(f, kVObdBodyAns, ff);
    Check(VObdRxFeed(&rx, f) == VOBD_FLOW && rx.len == 11 && rx.have == 6, "rx: a first frame - flow control asked");
    Answer(f, kVObdBodyAns, cf);
    static const unsigned char all[11] = { 0x59, 0x02, 0xFF, 0x91, 0x23, 0x45, 0x2F, 0x01, 0x33, 0x00, 0x08 };
    Check(VObdRxFeed(&rx, f) == VOBD_DONE && rx.len == 11 && rx.have == 11 && !memcmp(rx.buf, all, 11),
          "rx: put together, its length only (the padding left out)");
    VObdRxStart(&rx, kVObdBodyAns);
    unsigned char ff2[8] = { 0x10, 0x14, 1, 2, 3, 4, 5, 6 };   // 20 bytes: 6 + 7 + 7
    unsigned char c1[8] = { 0x21, 7, 8, 9, 10, 11, 12, 13 }, c2[8] = { 0x22, 14, 15, 16, 17, 18, 19, 20 };
    Answer(f, kVObdBodyAns, ff2);
    VObdRxFeed(&rx, f);
    Answer(f, kVObdBodyAns, c1);
    Check(VObdRxFeed(&rx, f) == VOBD_MORE && rx.have == 13, "rx: more to come");
    Answer(f, kVObdBodyAns, c2);
    Check(VObdRxFeed(&rx, f) == VOBD_DONE && rx.len == 20 && rx.buf[19] == 20 && rx.buf[12] == 13,
          "rx: three frames in order");
    VObdRxStart(&rx, kVObdBodyAns);
    Answer(f, kVObdBodyAns, ff2);
    VObdRxFeed(&rx, f);
    Answer(f, kVObdBodyAns, c2);
    Check(VObdRxFeed(&rx, f) == VOBD_BROKEN, "rx: a consecutive frame out of order - broken");
    VObdRxStart(&rx, kVObdBodyAns);
    Answer(f, kVObdBodyAns, c1);
    Check(VObdRxFeed(&rx, f) == VOBD_BROKEN, "rx: a consecutive frame with no first one - broken");
    unsigned char big[8] = { 0x12, 0x01, 0, 0, 0, 0, 0, 0 };   // 513 bytes: more than it holds
    Answer(f, kVObdBodyAns, big);
    Check(VObdRxFeed(&rx, f) == VOBD_BROKEN, "rx: an answer longer than its room - broken");
    unsigned char empty[8] = { 0x00, 0, 0, 0, 0, 0, 0, 0 }, odd[8] = { 0x30, 0, 0, 0, 0, 0, 0, 0 };
    Answer(f, kVObdBodyAns, empty);
    Check(VObdRxFeed(&rx, f) == VOBD_BROKEN, "rx: a single frame of nothing - broken");
    Answer(f, kVObdBodyAns, odd);
    Check(VObdRxFeed(&rx, f) == VOBD_OTHER, "rx: a flow control from another tool - not an answer");
    unsigned char sf8[8] = { 0x08, 1, 2, 3, 4, 5, 6, 7 };
    Answer(f, kVObdBodyAns, sf8);
    Check(VObdRxFeed(&rx, f) == VOBD_BROKEN, "rx: a single frame longer than 7 - broken");
    unsigned char sf1[8] = { 0x01, 0x7F, 0, 0, 0, 0, 0, 0 }, sf7[8] = { 0x07, 1, 2, 3, 4, 5, 6, 7 };
    Answer(f, kVObdBodyAns, sf1);
    Check(VObdRxFeed(&rx, f) == VOBD_DONE && rx.len == 1 && rx.buf[0] == 0x7F, "rx: a single frame of one byte");
    Answer(f, kVObdBodyAns, sf7);
    Check(VObdRxFeed(&rx, f) == VOBD_DONE && rx.len == 7 && rx.buf[6] == 7, "rx: a single frame of seven");
    unsigned char ff256[8] = { 0x12, 0x00, 1, 2, 3, 4, 5, 6 };
    Answer(f, kVObdBodyAns, ff256);
    Check(VObdRxFeed(&rx, f) == VOBD_FLOW && rx.len == 512, "rx: a first frame of 512 - just its room");
    Rx263();
}

static bool Codes(const unsigned char* p, int len, int want, const char* a, const char* b)
{
    char out[kVObdDtcMax][10];
    int n = VObdDtcs(p, len, out, kVObdDtcMax);
    return n == want && (want < 1 || !strcmp(out[0], a)) && (want < 2 || !strcmp(out[1], b));
}

static void Dtcs()
{
    static const unsigned char m3[6] = { 0x43, 0x02, 0x01, 0x33, 0x01, 0x71 };
    Check(Codes(m3, 6, 2, "P0133", "P0171"), "dtc: mode 03, two engine codes");
    static const unsigned char cu[6] = { 0x43, 0x02, 0x41, 0x23, 0xC1, 0x00 };
    Check(Codes(cu, 6, 2, "C0123", "U0100"), "dtc: the letters C and U by the top bits");
    static const unsigned char pad[8] = { 0x47, 0x03, 0x01, 0x33, 0x00, 0x00, 0x81, 0x23 };
    Check(Codes(pad, 8, 2, "P0133", "B0123"), "dtc: mode 07 (pending), a 00 00 skipped, B");
    static const unsigned char none[2] = { 0x4A, 0x00 };
    Check(Codes(none, 2, 0, "", ""), "dtc: mode 0A, none");
    static const unsigned char uds[11] = { 0x59, 0x02, 0xFF, 0x91, 0x23, 0x45, 0x2F, 0x01, 0x33, 0x00, 0x08 };
    Check(Codes(uds, 11, 2, "B1123-45", "P0133-00"), "dtc: UDS 59 02 - three bytes and the status each");
    static const unsigned char udsodd[9] = { 0x59, 0x02, 0xFF, 0x91, 0x23, 0x45, 0x2F, 0x01, 0x33 };
    Check(Codes(udsodd, 9, 1, "B1123-45", ""), "dtc: UDS - a record cut short left out");
    static const unsigned char refused[3] = { 0x7F, 0x19, 0x31 };
    Check(Codes(refused, 3, -1, "", ""), "dtc: a refusal - not an answer");
    static const unsigned char other[3] = { 0x41, 0x0C, 0x10 };
    Check(Codes(other, 3, -1, "", ""), "dtc: another service - not an answer");
    static const unsigned char udsother[3] = { 0x59, 0x03, 0xFF };
    Check(Codes(udsother, 3, -1, "", ""), "dtc: UDS 59 but not 02 - not one");
    static const unsigned char m3odd[5] = { 0x43, 0x02, 0x01, 0x33, 0x01 };
    Check(Codes(m3odd, 5, 1, "P0133", ""), "dtc: a code cut short left out");
    Check(Codes(m3, 1, 0, "", ""), "dtc: only the service byte - none");
    static const unsigned char udsnone[3] = { 0x59, 0x02, 0xFF };
    Check(Codes(udsnone, 3, 0, "", ""), "dtc: UDS, the mask and no codes");
    static const unsigned char uds10[12] = { 0x59, 0x02, 0xFF, 0x91, 0x23, 0x45, 0x2F, 0x01, 0x33, 0x00, 0x08, 0x99 };
    Check(Codes(uds10, 10, 1, "B1123-45", ""), "dtc: UDS, a record of three bytes at the end - left out");
    char one[1][10];
    Check(VObdDtcs(uds, 11, one, 1) == 1 && !strcmp(one[0], "B1123-45"), "dtc: UDS cut to the room given");
    char out[1][10];
    Check(VObdDtcs(m3, 6, out, 1) == 1 && !strcmp(out[0], "P0133"), "dtc: cut to the room given");
    char c[10];
    VObdCode(0xFF, 0xFF, c);
    Check(!strcmp(c, "U3FFF"), "code: all the bits - U, then 3 (two bits), F, FF");
}

static bool Pid(const unsigned char* p, int len, int wantPid, int wantVal)
{
    int pid = -1, val = -1;
    return VObdPid(p, len, &pid, &val) && pid == wantPid && val == wantVal;
}

static void Pids()
{
    static const unsigned char v[4] = { 0x41, 0x42, 0x37, 0xD2 }, l[3] = { 0x41, 0x04, 0x80 },
        th[3] = { 0x41, 0x11, 0x26 }, fu[3] = { 0x41, 0x2F, 0xFF }, in[3] = { 0x41, 0x0F, 0x5A },
        co[3] = { 0x41, 0x05, 0x82 }, rp[4] = { 0x41, 0x0C, 0x1A, 0xF8 }, sp[3] = { 0x41, 0x0D, 0x3C },
        ma[4] = { 0x41, 0x10, 0x01, 0x15 }, st[6] = { 0x41, 0x01, 0x85, 0x07, 0x65, 0x00 };
    Check(Pid(v, 4, 0x42, 14290), "pid 42: the voltage, mV");
    Check(Pid(l, 3, 0x04, 50), "pid 04: the load, %");
    Check(Pid(th, 3, 0x11, 14), "pid 11: the throttle, %");
    Check(Pid(fu, 3, 0x2F, 100), "pid 2F: the fuel, %");
    Check(Pid(in, 3, 0x0F, 50), "pid 0F: the intake, minus 40");
    Check(Pid(co, 3, 0x05, 90), "pid 05: the coolant, minus 40");
    static const unsigned char am[3] = { 0x41, 0x46, 0x1E };
    Check(Pid(am, 3, 0x46, -10), "pid 46: outside, minus 40");
    Check(Pid(rp, 4, 0x0C, 1726), "pid 0C: the revs, a quarter");
    Check(Pid(sp, 3, 0x0D, 60), "pid 0D: the speed");
    Check(Pid(ma, 4, 0x10, 277), "pid 10: the air flow, g/s x 100");
    Check(Pid(st, 6, 0x01, 0x85), "pid 01: its byte A (the lamp, the count)");
    static const unsigned char o1[4] = { 0x41, 0x14, 0x5A, 0xFF }, o2[4] = { 0x41, 0x15, 0xA0, 0x80 },
        o8[3] = { 0x41, 0x1B, 0xFF }, s0[3] = { 0x41, 0x06, 0x80 }, lt[3] = { 0x41, 0x07, 0x9A },
        lean[3] = { 0x41, 0x08, 0xFF }, rich[3] = { 0x41, 0x09, 0x00 }, o0[3] = { 0x41, 0x13, 0x03 };
    Check(Pid(o1, 4, 0x14, 450) && Pid(o2, 4, 0x15, 800), "pid 14, 15: the oxygen sensors, A x 5 mV");
    Check(Pid(o8, 3, 0x1B, 1275), "pid 1B: bank 2's sensor 4, the top of the range");
    Check(!Pid(o0, 3, 0x13, 15), "pid 13: the sensors present - not a value");
    Check(Pid(s0, 3, 0x06, 0) && Pid(lt, 3, 0x07, 20), "pid 06, 07: the fuel trims, (A - 128) x 100 / 128 %");
    Check(Pid(lean, 3, 0x08, 99) && Pid(rich, 3, 0x09, -100), "pid 08, 09: bank 2's trims, both ends");
    static const unsigned char l1[3] = { 0x41, 0x04, 0xFE }, l2[3] = { 0x41, 0x04, 0xFF }, t2[3] = { 0x41, 0x11, 0xFF },
        f1[3] = { 0x41, 0x2F, 0xFE }, r3[4] = { 0x41, 0x0C, 0x1A, 0xFB };
    Check(Pid(l1, 3, 0x04, 99) && Pid(l2, 3, 0x04, 100) && Pid(t2, 3, 0x11, 100) && Pid(f1, 3, 0x2F, 99),
          "pid 04, 11, 2F: A x 100 / 255, rounded down at both ends");
    Check(Pid(r3, 4, 0x0C, 1726), "pid 0C: a quarter, rounded down");
    static const unsigned char r0[4] = { 0x41, 0x0C, 0, 0 }, m0[4] = { 0x41, 0x10, 0, 0 };
    Check(Pid(r0, 4, 0x0C, 0) && Pid(m0, 4, 0x10, 0), "pid: two bytes of zero - a value 0, not none");
    static const unsigned char unk[3] = { 0x41, 0x99, 0x00 }, notm1[3] = { 0x42, 0x0C, 0x10 },
        shortrpm[3] = { 0x41, 0x0C, 0x1A }, shortv[3] = { 0x41, 0x42, 0x37 }, nob[2] = { 0x41, 0x04 };
    int pid, val;
    Check(!VObdPid(unk, 3, &pid, &val), "pid: not known here");
    Check(!VObdPid(notm1, 3, &pid, &val), "pid: not a mode 01 answer");
    Check(!VObdPid(shortrpm, 3, &pid, &val) && !VObdPid(shortv, 3, &pid, &val), "pid: two bytes wanted, one came");
    Check(!VObdPid(nob, 2, &pid, &val), "pid: no data byte");
}

int main()
{
    Frames();
    Rx();
    Dtcs();
    Pids();
    printf("test_vobd: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

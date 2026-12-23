// test_vobdgw.cpp - the OBD2 adapter's gateway (vobdgw.cpp) on the PC (test_vobdgw.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vobdgw.h"
#include "vobd.h"


static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static bool Frame(const unsigned char* f, int id, const unsigned char* d8)
{
    unsigned char w[16];
    VObdFrame(w, id, d8);
    return !memcmp(f, w, 16);
}

static void Lines()
{
    unsigned char f[16];
    static const unsigned char sp[8] = { 0x03, 0x41, 0x0D, 0x32, 0xAA, 0xAA, 0xAA, 0xAA };
    Check(VObdGwLine("7E8 03 41 0D 32 AA AA AA AA", f) && Frame(f, 0x7E8, sp), "line: the ID and 8 bytes");
    static const unsigned char few[8] = { 0x03, 0x41, 0x0D, 0x32, 0, 0, 0, 0 };
    Check(VObdGwLine("7E8 03 41 0D 32", f) && Frame(f, 0x7E8, few), "line: fewer bytes - the rest 0");
    static const unsigned char body[8] = { 0x10, 0x0B, 0x59, 0x02, 0xFF, 0x90, 0x15, 0x16 };
    Check(VObdGwLine("765 10 0B 59 02 FF 90 15 16", f) && Frame(f, 0x765, body), "line: another unit's ID");
    Check(VObdGwLine(" 7e8 03 41 0d 32 ", f) && Frame(f, 0x7E8, few), "line: small letters, spaces around");
    static const unsigned char zero[8] = { 0x03, 0x41, 0x0D, 0x00, 0, 0, 0, 0 };
    Check(VObdGwLine("7E8 03 41 0D 00", f) && Frame(f, 0x7E8, zero), "line: a byte 00 - a byte");
    Check(!VObdGwLine("NO DATA", f), "line: NO DATA - none");
    Check(!VObdGwLine("SEARCHING...", f), "line: SEARCHING - none");
    Check(!VObdGwLine("?", f) && !VObdGwLine("", f), "line: ? and nothing - none");
    Check(!VObdGwLine("CAN ERROR", f), "line: CAN ERROR - none (C A N not an ID)");
    Check(!VObdGwLine("7E8", f), "line: an ID with no byte - none");
    Check(!VObdGwLine("7E8 03 41 0D 32 AA AA AA AA 55", f), "line: 9 bytes - none");
    Check(!VObdGwLine("7E8 3 41", f) && !VObdGwLine("7E8 0341", f), "line: a byte not of two digits - none");
    Check(!VObdGwLine("41 0D 32", f), "line: no headers (the ID two digits) - none");
    Check(!VObdGwLine("0: 49 02 01 58 54 41", f), "line: a formatted part - none");
}

static void Answers()
{
    unsigned char f[4][16];
    static const unsigned char a[8] = { 0x10, 0x14, 0x49, 0x02, 0x01, 0x58, 0x54, 0x41 },
        b[8] = { 0x21, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37 };
    int n = VObdGwAnswer("7E8 10 14 49 02 01 58 54 41\n7E8 21 31 32 33 34 35 36 37\n", f, 4);
    Check(n == 2 && Frame(f[0], 0x7E8, a) && Frame(f[1], 0x7E8, b), "answer: a long one's frames in order");
    Check(VObdGwAnswer("SEARCHING...\n7E8 21 31 32 33 34 35 36 37", f, 4) == 1 && Frame(f[0], 0x7E8, b),
          "answer: the text lines skipped, the last line without its end");
    Check(VObdGwAnswer("NO DATA", f, 4) == 0, "answer: NO DATA - no frame");
    Check(VObdGwAnswer("7E8 21 31\n7E8 22 32\n7E8 23 33", f, 2) == 2, "answer: at most maxN");
    Check(VObdGwAnswer("", f, 4) == 0, "answer: nothing");
}

static void Questions()
{
    unsigned char q[16], d[3] = { 0x19, 0x02, 0xFF };
    char hex[20];
    int id = 0;
    VObdRequest(q, kVObdBody, d, 3);
    Check(VObdGwHex(q, &id, hex) && id == kVObdBody && !strcmp(hex, "1902FF"), "hex: the unit and the data bytes");
    unsigned char vin[2] = { 0x09, 0x02 };
    VObdRequest(q, kVObdEngine, vin, 2);
    Check(VObdGwHex(q, &id, hex) && id == kVObdEngine && !strcmp(hex, "0902"), "hex: the engine's VIN question");
    unsigned char seven[7] = { 1, 2, 3, 4, 5, 6, 0xAB };
    VObdRequest(q, kVObdEngine, seven, 7);
    Check(VObdGwHex(q, &id, hex) && !strcmp(hex, "010203040506AB"), "hex: seven bytes, the most");
    static const unsigned char ff[8] = { 0x10, 0x0B, 1, 2, 3, 4, 5, 6 }, fc[8] = { 0x30, 0, 0, 0, 0, 0, 0, 0 },
        z[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    unsigned char one[1] = { 0x03 };
    VObdRequest(q, kVObdEngine, one, 1);
    Check(VObdGwHex(q, &id, hex) && !strcmp(hex, "03"), "hex: one byte, the least");
    static const unsigned char pci8[8] = { 0x08, 1, 2, 3, 4, 5, 6, 7 };
    VObdFrame(q, kVObdEngine, pci8);
    Check(!VObdGwHex(q, &id, hex), "hex: a length of 8 - not a single frame");
    VObdFrame(q, kVObdEngine, ff);
    Check(!VObdGwHex(q, &id, hex), "hex: a first frame - not a question");
    VObdFrame(q, kVObdEngine, fc);
    Check(!VObdGwHex(q, &id, hex), "hex: a flow control - not a question");
    VObdFrame(q, kVObdEngine, z);
    Check(!VObdGwHex(q, &id, hex), "hex: no byte - not a question");
}

static bool Cmds(int req, int ans, const char* const* want, int n)
{
    char c[kVObdGwCmdMax][16];
    if (VObdGwSetup(req, ans, c) != n)
        return false;
    for (int i = 0; i < n; i++)
        if (strcmp(c[i], want[i]))
            return false;
    return true;
}

static void Setups()
{
    static const char* const eng[3] = { "ATSH7E0", "ATCRA7E8", "ATFCSM0" };
    Check(Cmds(kVObdEngine, kVObdEngineAns, eng, 3), "setup: the engine - the adapter's own flow control");
    static const char* const amt[3] = { "ATSH7E1", "ATCRA7E9", "ATFCSM0" };
    Check(Cmds(kVObdAmt, kVObdAmtAns, amt, 3), "setup: AMT 7E1 / 7E9 - its own too (answer - 8)");
    static const char* const body[5] = { "ATSH745", "ATCRA765", "ATFCSH745", "ATFCSD300000", "ATFCSM1" };
    Check(Cmds(kVObdBody, kVObdBodyAns, body, 5), "setup: the body 745 / 765 - the flow control to 745 set");
    static const char* const any[4] = { "ATSH744", "ATCF700", "ATCM700", "ATFCSM0" };
    Check(Cmds(0x744, kVObdGwAny, any, 4), "setup: any 7xx answer - the filter 700, the mask 700, its own flow");
}

static void Shared()
{
    unsigned char q[16], got[kVObdGwFrames][16], d[2] = { 0x01, 0x0D };
    int ans = 0;
    Check(!VObdGwUp(), "shm: no adapter yet");
    Check(!VObdGwWanted(), "shm: nobody asked yet");
    Check(VObdGwTake(q, &ans) == 0, "shm: no question yet");
    VObdGwBeat();
    Check(VObdGwUp(), "shm: the adapter up after its beat");
    VObdRequest(q, kVObdEngine, d, 2);
    LONG n = VObdGwAsk(q, kVObdEngineAns);
    Check(n > 0 && VObdGwWanted(), "shm: a question - wanted");
    Check(VObdGwGot(n, got, kVObdGwFrames) == -1, "shm: not answered yet");
    unsigned char tq[16];
    Check(VObdGwTake(tq, &ans) == n && ans == kVObdEngineAns && !memcmp(tq, q, 16), "shm: the question taken whole");
    unsigned char f[2][16];
    VObdGwLine("7E8 03 41 0D 32", f[0]);
    VObdGwLine("7E8 03 41 0C 10", f[1]);
    VObdGwPut(n, f, 2);
    Check(VObdGwTake(tq, &ans) == 0, "shm: answered - no question waits");
    Check(VObdGwGot(n, got, kVObdGwFrames) == 2 && !memcmp(got[1], f[1], 16), "shm: the answer's frames");
    Check(VObdGwGot(n, got, 1) == 1, "shm: at most maxN of them");
    // (HU 2026-12-23: pointing the adapter at the ABS unit takes 3 s and more - VestaHome took the adapter back meanwhile)
    n = VObdGwAsk(q, kVObdEngineAns);
    for (int i = 0; i < 8; i++) {
        Sleep(kVObdGwWantMs / 6);
        VObdGwGot(n, got, kVObdGwFrames);
    }
    Check(VObdGwWanted(), "shm: the asker still waits for its answer - still wanted");
    VObdGwPut(n, f, 1);
    Sleep(kVObdGwWantMs + 100);
    VObdGwGot(n, got, kVObdGwFrames);
    Check(!VObdGwWanted(), "shm: answered, no new question - not wanted");
    LONG m = VObdGwAsk(q, kVObdEngineAns);
    Check(m != n && VObdGwGot(m, got, kVObdGwFrames) == -1, "shm: the next question - not answered");
    VObdGwPut(m, f, 0);
    Check(VObdGwGot(m, got, kVObdGwFrames) == 0, "shm: answered with none (NO DATA)");
    VObdGwPut(m, f, kVObdGwFrames + 5);
    Check(VObdGwGot(m, got, kVObdGwFrames) <= kVObdGwFrames, "shm: more than its room - cut");
}

int main()
{
    Lines();
    Answers();
    Questions();
    Setups();
    Shared();
    printf("test_vobdgw: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

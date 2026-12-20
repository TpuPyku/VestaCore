// test_vpad.cpp - the gamepad's shared state (vpad.cpp) on the PC (test_vpad.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vpad.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Norm()
{
    Check(VPadNorm(0, 0, 255) == -128, "norm: the bottom of 0..255");
    Check(VPadNorm(255, 0, 255) == 127, "norm: the top");
    Check(VPadNorm(128, 0, 255) == 0, "norm: 0x80 - the middle (PXN-9613's resting stick)");
    Check(VPadNorm(127, 0, 255) == -1, "norm: just under the middle");
    Check(VPadNorm(-32768, -32768, 32767) == -128 && VPadNorm(32767, -32768, 32767) == 127, "norm: a 16-bit range");
    Check(VPadNorm(0, -32768, 32767) == 0, "norm: a signed axis' middle");
    Check(VPadNorm(300, 0, 255) == 127 && VPadNorm(-5, 0, 255) == -128, "norm: clamped outside the range");
    Check(VPadNorm(5, 7, 7) == 0 && VPadNorm(5, 9, 2) == 0, "norm: an empty or upside-down range - 0");
}

static void Hat()
{
    Check(VPadHat(0, 0, 7) == 0 && VPadHat(7, 0, 7) == 7 && VPadHat(2, 0, 7) == 2, "hat: 0..7");
    Check(VPadHat(8, 0, 7) == -1 && VPadHat(15, 0, 7) == -1, "hat: outside - released (PXN-9613: 8)");
    Check(VPadHat(1, 1, 8) == 0 && VPadHat(8, 1, 8) == 7 && VPadHat(0, 1, 8) == -1, "hat: a 1..8 hat");
    Check(VPadHat(1, 0, 3) == 2 && VPadHat(3, 0, 3) == 6, "hat: a 4-way hat - doubled");
    Check(VPadHat(0, 0, 0) == -1 && VPadHat(2, 0, 2) == -1, "hat: another range - none");
}

static VPadState Pad(int hat, int x, int y)
{
    VPadState s;
    memset(&s, 0, sizeof(s));
    s.hat = hat;
    s.axesHave = 3;
    s.axis[VPA_X] = (short)x;
    s.axis[VPA_Y] = (short)y;
    return s;
}

static void Dirs()
{
    Check(VPadDirs(Pad(-1, 0, 0), 64) == 0, "dirs: nothing");
    Check(VPadDirs(Pad(0, 0, 0), 64) == VPD_UP, "dirs: hat up");
    Check(VPadDirs(Pad(1, 0, 0), 64) == (VPD_UP | VPD_RIGHT), "dirs: hat up-right");
    Check(VPadDirs(Pad(2, 0, 0), 64) == VPD_RIGHT && VPadDirs(Pad(3, 0, 0), 64) == (VPD_DOWN | VPD_RIGHT), "dirs: 2 3");
    Check(VPadDirs(Pad(4, 0, 0), 64) == VPD_DOWN && VPadDirs(Pad(5, 0, 0), 64) == (VPD_DOWN | VPD_LEFT), "dirs: 4 5");
    Check(VPadDirs(Pad(6, 0, 0), 64) == VPD_LEFT && VPadDirs(Pad(7, 0, 0), 64) == (VPD_UP | VPD_LEFT), "dirs: 6 7");
    Check(VPadDirs(Pad(-1, -100, 0), 64) == VPD_LEFT && VPadDirs(Pad(-1, 100, 0), 64) == VPD_RIGHT, "dirs: stick x");
    Check(VPadDirs(Pad(-1, 0, -100), 64) == VPD_UP && VPadDirs(Pad(-1, 0, 100), 64) == VPD_DOWN, "dirs: stick y");
    Check(VPadDirs(Pad(-1, 64, -64), 64) == 0, "dirs: the dead zone is dead");
    Check(VPadDirs(Pad(-1, 65, -65), 64) == (VPD_RIGHT | VPD_UP), "dirs: just past it");
    Check(VPadDirs(Pad(6, 100, 0), 64) == (VPD_LEFT | VPD_RIGHT), "dirs: the hat and the stick together");
    VPadState none = Pad(-1, 100, 100);
    none.axesHave = 0;
    Check(VPadDirs(none, 64) == 0, "dirs: no stick in the reports - its zeros mean nothing");
}

static void Seq()
{
    VPadShm shm, in, out;
    memset(&shm, 0, sizeof(shm));
    Check(!VPadGet(&shm, &out), "get: no magic - none");
    memset(&in, 0, sizeof(in));
    in.connected = 1;
    in.vid = 0x11FF;
    in.st.buttons = 5;
    VPadPut(&shm, in);
    Check(shm.magic == VPAD_MAGIC && shm.seq == 2, "put: the magic, the sequence even again");
    Check(VPadGet(&shm, &out) && out.vid == 0x11FF && out.st.buttons == 5 && out.connected == 1, "get: the copy");
    shm.seq = 3;
    Check(!VPadGet(&shm, &out), "get: always being written - none");
}

static void Os()
{
    VPadShm out;
    Check(!VPadRead(&out), "read: nobody published - none (and nothing made by the reader)");
    HANDLE map;
    VPadShm* w = VPadPublish(&map);
    Check(w != NULL, "publish: made");
    if (!w)
        return;
    VPadShm in;
    memset(&in, 0, sizeof(in));
    in.connected = 1;
    in.reports = 7;
    VPadPut(w, in);
    Check(VPadRead(&out) && out.reports == 7, "read: the published state");
    in.connected = 0;
    VPadPut(w, in);
    Check(!VPadRead(&out) && out.reports == 7, "read: unplugged - false, the copy still there");
    UnmapViewOfFile(w);
    CloseHandle(map);
}

static void Slots()
{
    wchar_t n[16];
    VPadShmName(0, n);
    Check(wcscmp(n, L"VestaPad") == 0, "slots: slot 0 - the old name");
    VPadShmName(1, n);
    Check(wcscmp(n, L"VestaPad2") == 0, "slots: slot 1 - VestaPad2");
    VPadShmName(3, n);
    Check(wcscmp(n, L"VestaPad4") == 0, "slots: slot 3 - VestaPad4");
    VPadShm out;
    Check(!VPadReadSlot(1, &out), "slots: slot 1 unpublished - false");
    Check(!VPadReadSlot(-1, &out) && !VPadReadSlot(VPAD_SLOTS, &out), "slots: out of range - false");
    HANDLE map;
    VPadShm* w = VPadPublishSlot(1, &map);
    VPadShm in;
    memset(&in, 0, sizeof(in));
    in.connected = 1;
    in.st.buttons = 0x22;
    VPadPut(w, in);
    Check(VPadReadSlot(1, &out) && out.st.buttons == 0x22, "slots: slot 1 read");
    in.connected = 0;
    in.st.buttons = 0;
    VPadPut(w, in);
    Check(!VPadReadSlot(1, &out) && out.st.buttons == 0, "slots: slot 1 freed - false, no stale buttons");
    UnmapViewOfFile(w);
    CloseHandle(map);
}

int main()
{
    Norm();
    Hat();
    Dirs();
    Seq();
    Os();
    Slots();
    printf("test_vpad: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

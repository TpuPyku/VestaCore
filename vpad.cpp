// vpad.cpp - VestaCore: the gamepad's shared state (vpad.h)
#include <string.h>
#include "vpad.h"

int VPadNorm(long v, long lmin, long lmax)
{
    if (lmax <= lmin)
        return 0;
    if (v <= lmin)
        return -128;
    if (v >= lmax)
        return 127;
    // (v - lmin) of (lmax - lmin) over 255 steps, rounded: 0x80 of 0..255 is 0
    __int64 span = (__int64)lmax - lmin;
    return (int)((((__int64)v - lmin) * 510 + span) / (span * 2)) - 128;
}

int VPadHat(long v, long lmin, long lmax)
{
    long n = lmax - lmin + 1;
    if (v < lmin || v > lmax || (n != 8 && n != 4))
        return -1;
    return (int)((v - lmin) * (8 / n));
}

unsigned VPadDirs(const VPadState& s, int dead)
{
    static const unsigned char kHat[8] = {
        VPD_UP, VPD_UP | VPD_RIGHT, VPD_RIGHT, VPD_DOWN | VPD_RIGHT, VPD_DOWN, VPD_DOWN | VPD_LEFT, VPD_LEFT,
        VPD_UP | VPD_LEFT
    };
    unsigned d = s.hat >= 0 && s.hat < 8 ? kHat[s.hat] : 0;
    if (s.axesHave & 1 << VPA_X)
        d |= s.axis[VPA_X] < -dead ? VPD_LEFT : s.axis[VPA_X] > dead ? VPD_RIGHT : 0;
    if (s.axesHave & 1 << VPA_Y)
        d |= s.axis[VPA_Y] < -dead ? VPD_UP : s.axis[VPA_Y] > dead ? VPD_DOWN : 0;
    return d;
}

void VPadPut(VPadShm* shm, const VPadShm& in)
{
    long seq = shm->seq;
    shm->seq = seq | 1;   // (odd: being written)
    memcpy((char*)shm + 8, (const char*)&in + 8, sizeof(VPadShm) - 8);   // (past magic and seq)
    shm->magic = VPAD_MAGIC;
    shm->seq = (seq | 1) + 1;
}

bool VPadGet(const VPadShm* shm, VPadShm* out)
{
    for (int i = 0; i < 5 && shm->magic == VPAD_MAGIC; i++) {
        long seq = shm->seq;
        if (seq & 1)
            continue;
        memcpy(out, (const void*)shm, sizeof(VPadShm));
        if (shm->seq == seq)
            return true;
    }
    return false;
}

void VPadShmName(int slot, wchar_t* out)
{
    wcscpy(out, VPAD_SHM_NAME);
    if (slot > 0 && slot < 9) {
        size_t n = wcslen(out);
        out[n] = (wchar_t)(L'1' + slot);
        out[n + 1] = 0;
    }
}

static const VPadShm* Mapped(int slot)   // the driver's memory (NULL: none made yet - asked again next time)
{
    static HANDLE map[VPAD_SLOTS];
    static const VPadShm* shm[VPAD_SLOTS];
    wchar_t name[16];
    if (slot < 0 || slot >= VPAD_SLOTS)
        return NULL;
    if (shm[slot])
        return shm[slot];
    VPadShmName(slot, name);
    map[slot] = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(VPadShm), name);
    if (!map[slot])
        return NULL;
    if (GetLastError() != ERROR_ALREADY_EXISTS) {   // (nobody publishes: not made by a reader)
        CloseHandle(map[slot]);
        map[slot] = NULL;
        return NULL;
    }
    shm[slot] = (const VPadShm*)MapViewOfFile(map[slot], FILE_MAP_READ, 0, 0, 0);
    return shm[slot];
}

bool VPadReadSlot(int slot, VPadShm* out)
{
    const VPadShm* shm = Mapped(slot);
    return shm && VPadGet(shm, out) && out->connected;
}

bool VPadRead(VPadShm* out)
{
    return VPadReadSlot(0, out);
}

VPadShm* VPadPublishSlot(int slot, HANDLE* map)
{
    wchar_t name[16];
    VPadShmName(slot, name);
    *map = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(VPadShm), name);
    if (!*map)
        return NULL;
    VPadShm* shm = (VPadShm*)MapViewOfFile(*map, FILE_MAP_ALL_ACCESS, 0, 0, 0);
    if (!shm) {
        CloseHandle(*map);
        *map = NULL;
    }
    return shm;
}

VPadShm* VPadPublish(HANDLE* map)
{
    return VPadPublishSlot(0, map);
}

// vcan3shm.cpp - COM3's one reader and its state shared (vcan3shm.h)
#include "vcan3shm.h"
#include <string.h>

bool VCan3OwnWanted(bool panelExe, bool panelRuns, DWORD upMs, bool comRead)
{
    return panelExe && !panelRuns && upMs >= 60000 && !comRead;
}

HANDLE VCan3OwnerTake()
{
    HANDLE h = CreateMutex(NULL, FALSE, VCAN3_MUTEX);
    if (!h)
        return NULL;
    DWORD w = WaitForSingleObject(h, 0);   // (abandoned: its owner died - ours now)
    if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED)
        return h;
    CloseHandle(h);
    return NULL;
}

void VCan3OwnerDrop(HANDLE owner)
{
    if (!owner)
        return;
    ReleaseMutex(owner);
    CloseHandle(owner);
}

// The shared state: seq odd while it is written (one writer, the owner), 0 - never written; tick - GetTickCount then
struct VCan3Shm {
    volatile LONG seq;
    DWORD         tick;
    VCan3         c;
};

static VCan3Shm* Shm()   // made at the first use, kept (CE has no OpenFileMapping: the same name gives the same one)
{
    static VCan3Shm* s_shm;
    if (!s_shm) {
        HANDLE m = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(VCan3Shm), VCAN3_SHM);
        if (m)
            s_shm = (VCan3Shm*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(VCan3Shm));
    }
    return s_shm;
}

bool VCan3ShmPut(const VCan3* c)
{
    VCan3Shm* s = Shm();
    if (!s)
        return false;
    InterlockedIncrement((LONG*)&s->seq);
    s->c = *c;
    s->tick = GetTickCount();
    InterlockedIncrement((LONG*)&s->seq);
    return true;
}

bool VCan3ShmGet(VCan3* out, DWORD* ageMs)   // (one look: being written or changed meanwhile - the next look)
{
    VCan3Shm* s = Shm();
    LONG a = s ? s->seq : 0;
    if (!a || (a & 1))
        return false;
    *out = s->c;
    DWORD tick = s->tick;
    if (s->seq != a)
        return false;
    *ageMs = GetTickCount() - tick;
    return true;
}

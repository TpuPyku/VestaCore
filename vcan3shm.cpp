// vcan3shm.cpp - COM3's one reader and its state shared (vcan3shm.h)
#include "vcan3shm.h"
#include <string.h>

bool VCan3OwnWanted(bool panelExe, bool panelRuns, DWORD upMs, bool comRead, bool panelOff)
{
    return panelExe && !panelRuns && (panelOff || upMs >= 60000) && !comRead;
}

HANDLE VCan3OwnerTake()
{
    return VCan3OwnerWait(0);
}

HANDLE VCan3OwnerWait(DWORD ms)
{
    HANDLE h = CreateMutex(NULL, FALSE, VCAN3_MUTEX);
    if (!h)
        return NULL;
    DWORD w = WaitForSingleObject(h, ms);   // (abandoned: its owner died - ours now)
    if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED)
        return h;
    CloseHandle(h);
    return NULL;
}

static HANDLE WantEvent()   // (manual reset: set while VestaHome wants COM3)
{
    static HANDLE s_ev;
    if (!s_ev)
        s_ev = CreateEvent(NULL, TRUE, FALSE, VCAN3_WANT);
    return s_ev;
}

void VCan3Want(bool on)
{
    HANDLE ev = WantEvent();
    if (ev && on)
        SetEvent(ev);
    else if (ev)
        ResetEvent(ev);
}

bool VCan3Wanted()
{
    HANDLE ev = WantEvent();
    return ev && WaitForSingleObject(ev, 0) == WAIT_OBJECT_0;
}

void VCan3OwnerDrop(HANDLE owner)
{
    if (!owner)
        return;
    ReleaseMutex(owner);
    CloseHandle(owner);
}

HANDLE VCan3PortOpen(int tries)
{
    for (int i = 0; i < tries; i++) {
        if (i)
            Sleep(300);
        HANDLE h = CreateFile(L"COM3:", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        DCB dcb;
        memset(&dcb, 0, sizeof(dcb));
        dcb.DCBlength = sizeof(dcb);
        GetCommState(h, &dcb);
        dcb.BaudRate = 115200;   // as the panel has it (115200 8N1)
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        dcb.fBinary = TRUE;
        dcb.fOutxCtsFlow = dcb.fOutxDsrFlow = FALSE;
        dcb.fDtrControl = DTR_CONTROL_ENABLE;
        dcb.fRtsControl = RTS_CONTROL_ENABLE;
        SetCommState(h, &dcb);
        COMMTIMEOUTS to = { 20, 0, 200, 0, 0 };
        SetCommTimeouts(h, &to);
        return h;
    }
    return INVALID_HANDLE_VALUE;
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

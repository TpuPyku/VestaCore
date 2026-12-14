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

// The shared state: seq odd while it is written (one writer, the owner), 0 - never written; tick - GetTickCount then;
// size - the state's bytes (the old mapping: kVCan3OldSize always; the new one: its writer's sizeof(VCan3))
struct VCan3Shm {
    volatile LONG seq;
    DWORD         tick;
    DWORD         size;   // (the new mapping only: the old one is seq, tick, the state)
};

static VCan3Shm* Map(const wchar_t* name, DWORD bytes)   // (CE has no OpenFileMapping: the same name, the same one)
{
    HANDLE m = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, bytes, name);
    return m ? (VCan3Shm*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, bytes) : NULL;
}

static VCan3Shm* Old()   // made at the first use, kept
{
    static VCan3Shm* s_old;
    if (!s_old)
        s_old = Map(VCAN3_SHM, 8 + kVCan3OldSize);
    return s_old;
}

static VCan3Shm* New()
{
    static VCan3Shm* s_new;
    if (!s_new)
        s_new = Map(VCAN3_SHMX, kVCan3ShmXSize);
    return s_new;
}

static unsigned char* State(VCan3Shm* s, bool isNew)
{
    return (unsigned char*)s + (isNew ? 12 : 8);
}

static void Write(VCan3Shm* s, bool isNew, const VCan3* c, DWORD tick)
{
    InterlockedIncrement((LONG*)&s->seq);
    memcpy(State(s, isNew), c, isNew ? sizeof(VCan3) : kVCan3OldSize);
    if (isNew)
        s->size = sizeof(VCan3);
    s->tick = tick;
    InterlockedIncrement((LONG*)&s->seq);
}

bool VCan3ShmPut(const VCan3* c)
{
    VCan3Shm* o = Old();
    VCan3Shm* n = New();
    if (!o || !n)
        return false;
    DWORD tick = GetTickCount();
    Write(o, false, c, tick);
    Write(n, true, c, tick);
    return true;
}

// One look (being written or changed meanwhile - none): the state into out, the fields it lacks zero
static bool Look(VCan3Shm* s, bool isNew, VCan3* out, DWORD* tick)
{
    LONG a = s ? s->seq : 0;
    if (!a || (a & 1))
        return false;
    DWORD size = isNew ? s->size : kVCan3OldSize;
    if (size < kVCan3OldSize)
        return false;
    memset(out, 0, sizeof(*out));
    memcpy(out, State(s, isNew), size < sizeof(VCan3) ? size : sizeof(VCan3));
    *tick = s->tick;
    return s->seq == a;
}

bool VCan3ShmGet(VCan3* out, DWORD* ageMs)
{
    VCan3 old;
    DWORD to = 0, tn = 0;
    bool hasOld = Look(Old(), false, &old, &to);
    bool hasNew = Look(New(), true, out, &tn);
    // the new one, unless an older writer (VestaHome or VestaTrip before 2026-12-14) puts the old one since: the
    // new one then left behind by a writer gone (both written at once - the same tick; 1 s for a look between them)
    if (hasOld && (!hasNew || (long)(to - tn) > kVCan3ShmLagMs)) {
        *out = old;
        tn = to;
    } else if (!hasNew) {
        return false;
    }
    *ageMs = GetTickCount() - tn;
    return true;
}

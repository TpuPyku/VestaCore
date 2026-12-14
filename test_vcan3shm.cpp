// test_vcan3shm.cpp - COM3's one reader and its state shared (vcan3shm.cpp) on the PC (test_vcan3shm.bat).
#include <windows.h>
#include <stdio.h>
#include "vcan3shm.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Wanted()
{
    Check(VCan3OwnWanted(true, false, 60000, false), "wanted: the panel there, off, a minute up, nobody reads");
    Check(!VCan3OwnWanted(false, false, 60000, false), "not: no panel installed (its module is not ours to read)");
    Check(!VCan3OwnWanted(true, true, 60000, false), "not: the panel runs - COM3 is its");
    Check(!VCan3OwnWanted(true, false, 59999, false), "not: the first minute - the panel may still start");
    Check(!VCan3OwnWanted(true, false, 60000, true), "not: read already");
    // (the user 2026-12-10: the CAN data 10-20 s after the boot - the panel off by the switch, the loader never starts
    // it: no minute to wait)
    Check(VCan3OwnWanted(true, false, 0, false, true), "wanted at once: the panel off at this boot");
    Check(!VCan3OwnWanted(true, true, 0, false, true), "not: off at the boot, yet it runs - COM3 is its");
    Check(!VCan3OwnWanted(true, false, 0, true, true), "not: off at the boot, read already");
    Check(!VCan3OwnWanted(false, false, 0, false, true), "not: off at the boot, no panel installed");
}

static volatile LONG s_other;   // the other thread's take: 1 got it, -1 not

static DWORD WINAPI OtherTakes(LPVOID)
{
    HANDLE h = VCan3OwnerTake();
    s_other = h ? 1 : -1;
    VCan3OwnerDrop(h);
    return 0;
}

static int OtherTake()   // another program's take, as near as one process gets: another thread
{
    s_other = 0;
    HANDLE t = CreateThread(NULL, 0, OtherTakes, NULL, 0, NULL);
    WaitForSingleObject(t, 5000);
    CloseHandle(t);
    return s_other;
}

static void Owner()
{
    HANDLE mine = VCan3OwnerTake();
    Check(mine != NULL, "owner: taken when nobody has it");
    Check(OtherTake() == -1, "owner: another one is refused while it is held");
    VCan3OwnerDrop(mine);
    Check(OtherTake() == 1, "owner: dropped - another one takes it");
    VCan3OwnerDrop(NULL);   // (none: nothing done)
}

static void Shared()
{
    VCan3 c, got;
    DWORD age = 12345;
    Check(!VCan3ShmGet(&got, &age), "shared: nothing put yet - none");
    VCan3Init(&c);
    c.hasRpm = true;
    c.rpm = 2150;
    c.hasTrip = true;
    c.use10 = 74;
    Check(VCan3ShmPut(&c), "shared: put");
    c.rpm = 999;   // (a copy was put, not the caller's state)
    memset(&got, 0, sizeof(got));
    Check(VCan3ShmGet(&got, &age), "shared: got");
    Check(got.hasRpm && got.rpm == 2150 && got.hasTrip && got.use10 == 74, "shared: the values as put");
    Check(age < 1000, "shared: its age - just now");
}

// The older programs' mapping, as they have it (VestaHome, VestaTrip before 2026-12-14): seq, tick, VCan3 of then
struct OldShm {
    volatile LONG seq;
    DWORD         tick;
    unsigned char c[196];
};

static OldShm* OldMap()
{
    HANDLE m = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(OldShm), VCAN3_SHM);
    return m ? (OldShm*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(OldShm)) : NULL;
}

static void Versions()
{
    Check(kVCan3OldSize == 196, "versions: the old layout's size - VCan3 up to hasVolt, as before the voltage");
    VCan3 c, got;
    DWORD age = 0;
    VCan3Init(&c);
    c.hasRpm = true;
    c.rpm = 800;
    c.hasVolt = true;
    c.voltRaw = 160;
    c.volt100 = 1376;
    Check(VCan3ShmPut(&c) && VCan3ShmGet(&got, &age), "versions: put, got");
    Check(got.hasVolt && got.volt100 == 1376 && got.voltRaw == 160 && got.rpm == 800, "versions: the voltage too");
    OldShm* o = OldMap();
    VCan3 seen;
    memcpy(&seen, o->c, sizeof(o->c));
    Check(o && !(o->seq & 1) && seen.hasRpm && seen.rpm == 800, "versions: an older reader - its fields in the old one");
    HANDLE m = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, kVCan3ShmXSize, VCAN3_SHMX);
    DWORD* x = m ? (DWORD*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, kVCan3ShmXSize) : NULL;
    Check(x && x[2] == sizeof(VCan3), "versions: the new one - its writer's size");
    Check(x && !memcmp(x + 3, &c, sizeof(c)), "versions: the new one - the state after seq, tick, size");
    // an older writer since (the old one only, 2 s later): taken, no voltage
    o->seq++;
    seen.rpm = 900;
    memcpy(o->c, &seen, sizeof(o->c));
    o->tick += 2000;
    o->seq++;
    Check(VCan3ShmGet(&got, &age) && got.rpm == 900 && !got.hasVolt, "versions: an older writer - the old one");
    o->tick -= 1000;   // (the same tick give or take a look: the new one)
    Check(VCan3ShmGet(&got, &age) && got.rpm == 800 && got.hasVolt, "versions: 1 s apart - still the new one");
    x[2] = kVCan3OldSize - 1;   // (a size not even the old layout's: not read)
    Check(VCan3ShmGet(&got, &age) && got.rpm == 900, "versions: a broken size - the old one");
    o->seq = 0;
    Check(!VCan3ShmGet(&got, &age), "versions: a broken size, no old one - none");
    x[2] = kVCan3OldSize;   // (a writer of the old layout's size in the new one: the later fields zero)
    Check(VCan3ShmGet(&got, &age) && got.rpm == 800 && !got.hasVolt, "versions: a smaller writer - its fields only");
    x[0]++;
    Check(!VCan3ShmGet(&got, &age), "versions: being written, no old one - none");
    x[0]++;
}

static volatile LONG s_dropAfter;   // the other thread holds it that long, then drops it

static DWORD WINAPI HoldsThenDrops(LPVOID)
{
    HANDLE h = VCan3OwnerTake();
    s_other = h ? 1 : -1;
    Sleep(s_dropAfter);
    VCan3OwnerDrop(h);
    return 0;
}

static void Waits()
{
    s_other = 0;
    s_dropAfter = 300;
    HANDLE t = CreateThread(NULL, 0, HoldsThenDrops, NULL, 0, NULL);
    while (!s_other)
        Sleep(5);
    Check(VCan3OwnerWait(50) == NULL, "wait: held longer than waited - refused");
    HANDLE h = VCan3OwnerWait(3000);
    Check(h != NULL, "wait: let go meanwhile - taken");
    VCan3OwnerDrop(h);
    WaitForSingleObject(t, 5000);
    CloseHandle(t);
}

static void Want()
{
    Check(!VCan3Wanted(), "want: nobody asked");
    VCan3Want(true);
    Check(VCan3Wanted(), "want: VestaHome asked");
    VCan3Want(true);
    Check(VCan3Wanted(), "want: asked twice - still");
    VCan3Want(false);
    Check(!VCan3Wanted(), "want: let go");
}

int main()
{
    Shared();   // (first: "nothing put yet")
    Versions();
    Wanted();
    Owner();
    Waits();
    Want();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// vpad.h - VestaCore: a USB gamepad for our games (the user 2026-12-20: "поддержка джойстика для игр"). The unit's
// USBHID.DLL hands a HID gamepad (usage page 1, usage 5) or joystick (1, 4) to the client driver VestaPad.dll (RetroCE
// repo: it runs inside the OS's device manager); the driver decodes each input report through the OS's HID parser and
// puts the state into the named shared memory VestaPad (+ sets the named event VestaPadEvent); any program reads it
// (VPadRead) - RetroCE, later DoomCE and CityChase. Several pads (the user 2026-12-21: a second player): a slot each in
// attach order, the slot's own shared memory - slot 0 VestaPad (as before), slot n VestaPad<n+1>; a slot freed at the
// detach (connected 0, the state cleared) is the next attach's.
// The PC builds publish the same from the Windows HID API (RetroCEPC), so the readers are the same there.
#ifndef VPAD_H
#define VPAD_H

#include <windows.h>

#define VPAD_SHM_NAME   L"VestaPad"
#define VPAD_EVENT_NAME L"VestaPadEvent"

enum {
    VPAD_MAGIC = 0x44415056,   // 'VPAD'
    VPAD_RAW = 32,             // the raw report kept (the log, the next layouts)
    VPAD_HOME = 31,            // the button bit of any consumer-page key (PXN-9613's Home: consumer 0x223)
    VPAD_SLOTS = 4             // the pads at once (slot 0 - the first attached)
};

// The axes, -128..127 from the report's logical range (centre 0 for sticks; a trigger rests at -128)
enum VPadAxis { VPA_X, VPA_Y, VPA_Z, VPA_RX, VPA_RY, VPA_RZ, VPA_ACCEL, VPA_BRAKE, VPA_COUNT };

struct VPadState {
    unsigned long buttons;     // bit i: HID button i + 1 (page 9, 1..31); bit VPAD_HOME: a consumer key
    int           hat;         // -1 released, 0 up, 1 up-right ... 7 up-left (clockwise)
    unsigned long axesHave;    // bit per VPadAxis present in the pad's reports
    short         axis[VPA_COUNT];
};

struct VPadShm {
    unsigned long magic;
    volatile long seq;         // odd while being written (the reader copies again)
    unsigned long connected;   // 1 while a pad is attached
    unsigned long vid, pid;
    unsigned long reports;     // reports decoded since the attach
    unsigned long tick;        // GetTickCount of the last one
    VPadState     st;
    unsigned long rawLen;
    unsigned char raw[VPAD_RAW];
};

// ---- pure (test_vpad)

// A report's value in its logical range to -128..127 (clamped; an empty range: 0)
int VPadNorm(long v, long lmin, long lmax);
// A hat switch's value: 0..7 (a 4-way hat 0..3 - doubled), -1 outside its range (released)
int VPadHat(long v, long lmin, long lmax);

// The directions a game reads: the hat, else the left stick past dead (of 127)
enum { VPD_UP = 1, VPD_DOWN = 2, VPD_LEFT = 4, VPD_RIGHT = 8 };
unsigned VPadDirs(const VPadState& s, int dead);

// The seqlock: the writer's copy in (seq odd while it writes) / the reader's copy out (false: torn 5 times, or none)
void VPadPut(VPadShm* shm, const VPadShm& in);
bool VPadGet(const VPadShm* shm, VPadShm* out);

// The slot's shared memory name: VestaPad, VestaPad2, VestaPad3... (out: 16 wchar_t)
void VPadShmName(int slot, wchar_t* out);

// ---- the OS

// The reader: the shared memory opened when some driver made it (never made by a reader); false - no pad now
// (none attached, or no driver at all). out: the whole copy (its st - the pad's state).
bool VPadRead(VPadShm* out);
bool VPadReadSlot(int slot, VPadShm* out);   // (slot 0..VPAD_SLOTS-1; VPadRead - slot 0)

// The writer (the driver, the PC's reader): the shared memory made (or opened); NULL - not
VPadShm* VPadPublish(HANDLE* map);
VPadShm* VPadPublishSlot(int slot, HANDLE* map);

#endif

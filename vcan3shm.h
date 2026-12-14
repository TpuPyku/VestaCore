// vcan3shm.h - VestaCore: the CAN module's COM3 for all our programs (the user 2026-11-30, VestaTrip: "не конфликтовать
// на компортах"). COM3 opens for one program only, and only while can_panel.exe is off (it holds the port and must
// get it at boot): the one holding the named mutex VestaCOM3_Owner reads it, decodes it (vcan3.h) and puts each new
// state into the shared memory VestaCAN3; the others take it from there. VestaHome's COM3 bridge (branch canrec) and
// the add-on VestaTrip both work so: whichever comes first reads the port.
#ifndef VCAN3SHM_H
#define VCAN3SHM_H

#include <windows.h>
#include <stddef.h>
#include "vcan3.h"

#define VCAN3_MUTEX  L"VestaCOM3_Owner"
#define VCAN3_SHM    L"VestaCAN3"
#define VCAN3_WANT   L"VestaCOM3_Want"

enum { kVCan3FreshMs = 5000 };   // a state older than that: nobody reads COM3 now

// Open COM3 now? The panel installed (its exe there) and not running, the unit up a minute at least (the panel
// starts in it), and no program of ours reading it already (the canrec bridge's rule, 2026-11-28). panelOff: the panel
// off at this boot (VestaHome's "CAN-панель при запуске" off - the loader never starts it): at once, no minute to wait
// (the user 2026-12-10).
bool VCan3OwnWanted(bool panelExe, bool panelRuns, DWORD upMs, bool comRead, bool panelOff = false);

// COM3's owner among our programs: the mutex taken (NULL - another program has it); dropped when the port is let go.
HANDLE VCan3OwnerTake();
void   VCan3OwnerDrop(HANDLE owner);
// The same, waiting up to ms for the one who has it to let it go.
HANDLE VCan3OwnerWait(DWORD ms);

// VestaHome first (its recording and its bridge give the navigators their GPS): while it wants COM3 (the named
// event VestaCOM3_Want), another owner lets it go at once and takes the state from the shared memory instead.
void VCan3Want(bool on);   // VestaHome: on before it takes COM3, off after it let it go
bool VCan3Wanted();        // the others: VestaHome wants it now

// COM3 opened as the panel has it (115200 8N1; reads return after 20 ms of quiet), tries x 300 ms (an ended panel's
// handle goes a little later); INVALID_HANDLE_VALUE - it did not open.
HANDLE VCan3PortOpen(int tries);

// The shared memory, two mappings (2026-12-14, the voltage: VestaHome and VestaTrip of different versions together):
// VestaCAN3 - seq, tick and VCan3 up to hasVolt (kVCan3OldSize bytes: the layout the older readers map, never
// changed); VestaCAN3x - seq, tick, size and the whole VCan3 (kVCan3ShmXSize fixed, room for fields to come: size -
// its writer's sizeof). The owner writes both; a reader takes the new one, or the old one (the later fields zero)
// when only an older writer puts it.
#define VCAN3_SHMX   L"VestaCAN3x"
enum { kVCan3ShmXSize = 1024, kVCan3ShmLagMs = 1000 };
#define kVCan3OldSize ((DWORD)offsetof(VCan3, hasVolt))

// The owner: the decoded state out to the others (the mappings made at the first call); false - no shared memory.
bool VCan3ShmPut(const VCan3* c);
// The others: the last state and its age (ms); false - none put since the unit started (or being written: next time).
bool VCan3ShmGet(VCan3* out, DWORD* ageMs);

#endif

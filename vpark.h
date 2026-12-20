// vpark.h - VestaCore: "parked only" (BoomboxCE's YouTube video 2026-12-20; VestaHome's video and DoomCE keep their
// own for now): the car's speed from what our programs share - the CAN module's state (VestaCAN3), the CAN panel's
// "@" line or the GPS (VestaGPS) - and the moving / stopped decision with a margin against flicker.
// Plain Win32 (COREDLL on CE), no C++11. Needs vcan3shm.cpp + vcan3.cpp.
#ifndef VPARK_H
#define VPARK_H

#include <windows.h>

enum { kVParkGo = 8, kVParkStop = 3 };   // km/h: moving from 8, stopped again under 3 (VestaHome's video)

// The speed now, km/h; 0 - stopped or nobody knows it (VestaHome's rule: unknown plays). The PC build: always 0.
int  VParkKmh(DWORD now);
// Moving now? wasMoving - the last answer (the margin: a car at 5 km/h keeps what it was).
bool VParkMoving(bool wasMoving, int kmh);

#endif

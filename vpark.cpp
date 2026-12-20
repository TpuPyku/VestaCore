// vpark.cpp - VestaCore: the car's speed for "parked only" (vpark.h).
#include "vpark.h"
#include "vcan3shm.h"
#include "vgps.h"

bool VParkMoving(bool wasMoving, int kmh)
{
    return wasMoving ? kmh >= kVParkStop : kmh >= kVParkGo;
}

#ifdef UNDER_CE
static bool GpsRead(GpsState* st)   // VestaHome's (or another program's) GPS from the shared memory "VestaGPS"
{
    static HANDLE map;
    static const GpsShm* shm;
    if (!shm) {
        if (!map) {
            map = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(GpsShm), VGPS_SHM_NAME);
            if (map && GetLastError() != ERROR_ALREADY_EXISTS) {   // nobody publishes: not ours to keep
                CloseHandle(map);
                map = NULL;
            }
        }
        shm = map ? (const GpsShm*)MapViewOfFile(map, FILE_MAP_READ, 0, 0, 0) : NULL;
        if (!shm)
            return false;
    }
    for (int i = 0; i < 5 && shm->magic == VGPS_MAGIC; i++) {
        LONG seq = shm->seq;
        if (seq & 1)
            continue;
        *st = shm->state;
        if (shm->seq == seq)
            return true;
    }
    return false;
}

int VParkKmh(DWORD now)
{
    VCan3 c;
    DWORD age;
    if (VCan3ShmGet(&c, &age) && age < 1000 && c.hasCar)
        return (c.carKmh100 + 50) / 100;
    GpsState g;
    if (!GpsRead(&g))
        return 0;
    if (g.carTick && now - g.carTick < 3000)   // the CAN panel's "@,<km/h>" on the GPS port
        return g.carSpeed;
    return g.valid && now - g.fixTick < 5000 ? (int)g.speedKmh : 0;
}
#else
int VParkKmh(DWORD now)
{
    (void)now;
    return 0;
}
#endif

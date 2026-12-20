// vpadpc.h - VestaCore (the PC builds: RetroCEPC, DoomCEPC): the PC's USB gamepad published as the unit's driver
// does (vpadpc.cpp)
#ifndef VPADPC_H
#define VPADPC_H

void PcPadStart(void (*log)(const char* fmt, ...));   // its own thread; the log: the pad's caps, its first reports
void PcPadStop();

#endif

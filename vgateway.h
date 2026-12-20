// vgateway.h - VestaCore: the default gateways (the user 2026-12-20, BoomboxCE: the unit on the phone's hotspot finds
// the phone's server at its gateway). iphlpapi.dll's GetIpForwardTable loaded at run time (the exe still imports
// COREDLL + WS2 only). Plain Win32, no C++11.
#ifndef VGATEWAY_H
#define VGATEWAY_H

#include <windows.h>

// The routing table as GetIpForwardTable gives it (its count, then rows of 14 DWORDs: MIB_IPFORWARDROW): the next
// hops of the default routes (0.0.0.0/0), host order (0xC0A82B01 = 192.168.43.1), up to cap; their count.
int VGatewayRows(const DWORD* table, DWORD* out, int cap);
// The unit's default gateways now: their count; -1 - no iphlpapi.dll or no GetIpForwardTable there.
int VGateways(DWORD* out, int cap);

#endif

// vgateway.cpp - VestaCore: the default gateways (vgateway.h).
#include "vgateway.h"

enum { kRowDwords = 14, kMaxRows = 64 };

static DWORD Swap(DWORD v)   // network order to host
{
    return (v >> 24) | ((v >> 8) & 0xFF00) | ((v << 8) & 0xFF0000) | (v << 24);
}

int VGatewayRows(const DWORD* table, DWORD* out, int cap)
{
    const DWORD* row = table + 1;
    int n = 0;
    for (DWORD i = 0; i < table[0] && i < kMaxRows && n < cap; i++, row += kRowDwords)
        if (!row[0] && !row[1] && row[3])   // (dest 0.0.0.0, mask 0, a next hop)
            out[n++] = Swap(row[3]);
    return n;
}

typedef DWORD (WINAPI* GetForwardFn)(void* table, ULONG* size, BOOL order);

int VGateways(DWORD* out, int cap)
{
    static DWORD table[1 + kRowDwords * kMaxRows];
    HMODULE dll = LoadLibrary(L"iphlpapi.dll");
#ifdef UNDER_CE
    GetForwardFn get = dll ? (GetForwardFn)GetProcAddress(dll, L"GetIpForwardTable") : NULL;
#else
    GetForwardFn get = dll ? (GetForwardFn)GetProcAddress(dll, "GetIpForwardTable") : NULL;
#endif
    if (!get) {
        if (dll)
            FreeLibrary(dll);
        return -1;
    }
    ULONG size = sizeof(table);
    int n = get(table, &size, FALSE) == NO_ERROR ? VGatewayRows(table, out, cap) : 0;
    FreeLibrary(dll);
    return n;
}

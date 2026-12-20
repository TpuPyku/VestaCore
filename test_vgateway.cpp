// test_vgateway.cpp - the default gateways (vgateway.cpp) and "parked only" (vpark.cpp) on the PC (test_vgateway.bat).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "vgateway.h"
#include "vpark.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static void Row(DWORD* table, int i, DWORD dest, DWORD mask, DWORD hop)
{
    DWORD* r = table + 1 + i * 14;
    r[0] = dest;
    r[1] = mask;
    r[3] = hop;
}

static void Rows()
{
    static DWORD t[1 + 14 * 70];
    memset(t, 0, sizeof(t));
    t[0] = 4;
    Row(t, 0, 0x0001A8C0, 0x00FFFFFF, 0);            // 192.168.1.0/24 on the link: not a default route
    Row(t, 1, 0, 0, 0x012BA8C0);                     // 0.0.0.0/0 via 192.168.43.1 (network order)
    Row(t, 2, 0, 0x00FFFFFF, 0x0101A8C0);            // a mask: not the default route
    Row(t, 3, 0, 0, 0xFE01A8C0);                     // a second default route
    DWORD out[4];
    Check(VGatewayRows(t, out, 4) == 2, "rows: the two default routes");
    Check(out[0] == 0xC0A82B01, "rows: host order - 192.168.43.1");
    Check(out[1] == 0xC0A801FE, "rows: the second one");
    Check(VGatewayRows(t, out, 1) == 1 && out[0] == 0xC0A82B01, "rows: no more than cap");
    Row(t, 1, 0, 0, 0);
    Check(VGatewayRows(t, out, 4) == 1 && out[0] == 0xC0A801FE, "rows: no next hop - none");
    t[0] = 0;
    Check(VGatewayRows(t, out, 4) == 0, "rows: an empty table");
    t[0] = 70;
    Row(t, 64, 0, 0, 0x01020304);
    Check(VGatewayRows(t, out, 4) == 1, "rows: no more than 64 rows read");
}

static void Park()
{
    Check(!VParkMoving(false, 0) && !VParkMoving(false, 7), "park: stopped under 8 km/h");
    Check(VParkMoving(false, 8), "park: moving from 8");
    Check(VParkMoving(true, 3) && VParkMoving(true, 5), "park: moving down to 3");
    Check(!VParkMoving(true, 2), "park: stopped again under 3");
    Check(VParkKmh(GetTickCount()) == 0, "park: the PC build knows no speed");
}

int main()
{
    Rows();
    Park();
    printf("test_vgateway: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

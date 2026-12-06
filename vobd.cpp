// vobd.cpp - OBD2 and UDS through the CAN module's COM3 (vobd.h)
#include "vobd.h"
#include <stdio.h>
#include <string.h>

void VObdFrame(unsigned char* f, int canId, const unsigned char* d8)
{
    f[0] = f[1] = 0;
    f[2] = (unsigned char)(canId >> 24);
    f[3] = (unsigned char)(canId >> 16);
    f[4] = (unsigned char)(canId >> 8);
    f[5] = (unsigned char)canId;
    memcpy(f + 6, d8, 8);
    unsigned sum = 0;
    for (int i = 0; i < 14; i++)
        sum += f[i];
    sum = (0x10000 - sum) & 0xFFFF;
    f[14] = (unsigned char)(sum >> 8);
    f[15] = (unsigned char)sum;
}

bool VObdRequest(unsigned char* f, int canId, const unsigned char* data, int n)
{
    if (n < 1 || n > 7)
        return false;
    unsigned char d[8];
    memset(d, 0xAA, 8);
    d[0] = (unsigned char)n;
    memcpy(d + 1, data, n);
    VObdFrame(f, canId, d);
    return true;
}

void VObdFlow(unsigned char* f, int canId)
{
    static const unsigned char d[8] = { 0x30, 0, 0, 0, 0, 0, 0, 0 };
    VObdFrame(f, canId, d);
}

void VObdRxStart(VObdRx* rx, int answerId)
{
    rx->id = answerId;
    rx->len = rx->have = rx->next = 0;
}

static int Take(VObdRx* rx, const unsigned char* d, int n)   // data bytes in, up to the answer's length
{
    int room = rx->len - rx->have;
    if (n > room)
        n = room;
    memcpy(rx->buf + rx->have, d, n);
    rx->have += n;
    return rx->have >= rx->len ? VOBD_DONE : VOBD_MORE;
}

int VObdRxFeed(VObdRx* rx, const unsigned char* f16)
{
    if ((f16[4] << 8 | f16[5]) != rx->id)
        return VOBD_OTHER;
    const unsigned char* d = f16 + 6;
    int kind = d[0] >> 4;
    if (kind == 0) {   // a single frame
        rx->len = d[0] & 15;
        rx->have = 0;
        if (rx->len < 1 || rx->len > 7)
            return VOBD_BROKEN;
        return Take(rx, d + 1, rx->len);
    }
    if (kind == 1) {   // a first frame
        rx->len = (d[0] & 15) << 8 | d[1];
        rx->have = 0;
        rx->next = 1;
        if (rx->len > kVObdRxMax)
            return VOBD_BROKEN;
        Take(rx, d + 2, 6);
        return VOBD_FLOW;
    }
    if (kind == 2) {   // a consecutive frame: in order after a first one
        if (!rx->next || (d[0] & 15) != (rx->next & 15))
            return VOBD_BROKEN;
        rx->next++;
        return Take(rx, d + 1, 7);
    }
    return VOBD_OTHER;   // (a flow control of another tool's request)
}

void VObdCode(int hi, int lo, char* out)
{
    static const char letter[4] = { 'P', 'C', 'B', 'U' };
    sprintf(out, "%c%X%X%02X", letter[hi >> 6 & 3], hi >> 4 & 3, hi & 15, lo & 0xFF);
}

int VObdDtcs(const unsigned char* p, int len, char (*out)[10], int maxN)
{
    int n = 0;
    if (len >= 1 && (p[0] == 0x43 || p[0] == 0x47 || p[0] == 0x4A)) {   // OBD: the count, then 2 bytes a code
        for (int i = 2; i + 1 < len && n < maxN; i += 2)
            if (p[i] || p[i + 1])
                VObdCode(p[i], p[i + 1], out[n++]);
        return n;
    }
    if (len >= 3 && p[0] == 0x59 && p[1] == 0x02) {   // UDS: the mask, then 3 bytes and the status a code
        for (int i = 3; i + 3 < len && n < maxN; i += 4) {
            VObdCode(p[i], p[i + 1], out[n]);
            sprintf(out[n] + 5, "-%02X", p[i + 2]);
            n++;
        }
        return n;
    }
    return -1;
}

// The mode 01 PIDs known here: lo..hi, the value from A (or A B when two), (x + add) x mul / div
struct PidDef { unsigned char lo, hi, two; int add, mul, div; };
static const PidDef kPids[] = {
    { 0x01, 0x01, 0, 0, 1, 1 },    { 0x04, 0x04, 0, 0, 100, 255 }, { 0x11, 0x11, 0, 0, 100, 255 },
    { 0x2F, 0x2F, 0, 0, 100, 255 }, { 0x05, 0x05, 0, -40, 1, 1 },  { 0x0F, 0x0F, 0, -40, 1, 1 },
    { 0x0D, 0x0D, 0, 0, 1, 1 },    { 0x06, 0x09, 0, -128, 100, 128 }, { 0x14, 0x1B, 0, 0, 5, 1 },
    { 0x0C, 0x0C, 1, 0, 1, 4 },    { 0x10, 0x10, 1, 0, 1, 1 },     { 0x42, 0x42, 1, 0, 1, 1 },
    { 0x46, 0x46, 0, -40, 1, 1 } };

bool VObdPid(const unsigned char* p, int len, int* pid, int* val)
{
    if (len < 3 || p[0] != 0x41)
        return false;
    *pid = p[1];
    for (int i = 0; i < (int)(sizeof(kPids) / sizeof(kPids[0])); i++) {
        const PidDef& d = kPids[i];
        if (p[1] < d.lo || p[1] > d.hi)
            continue;
        if (d.two && len < 4)
            return false;
        *val = ((d.two ? p[2] << 8 | p[3] : p[2]) + d.add) * d.mul / d.div;
        return true;
    }
    return false;
}

// vobdgw.cpp - the OBD2 adapter lent through VestaHome (vobdgw.h)
#include "vobdgw.h"
#include "vobd.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int Hex(char c)   // a hex digit's value, -1 not one
{
    if (!isxdigit((unsigned char)c))
        return -1;
    return isdigit((unsigned char)c) ? c - '0' : toupper((unsigned char)c) - 'A' + 10;
}

// k hex digits at p, then a space or the end: their value; -1 not so
static int Field(const char* p, int k)
{
    int v = 0;
    for (int i = 0; i < k; i++) {
        int d = Hex(p[i]);
        if (d < 0)
            return -1;
        v = v << 4 | d;
    }
    return p[k] == ' ' || !p[k] ? v : -1;
}

static const char* Skip(const char* p)
{
    while (*p == ' ')
        p++;
    return p;
}

bool VObdGwLine(const char* line, unsigned char* f16)
{
    const char* p = Skip(line);
    int id = Field(p, 3), n = 0;
    unsigned char d[8];
    memset(d, 0, sizeof(d));
    if (id < 0)
        return false;
    for (p = Skip(p + 3); *p; p = Skip(p + 2)) {
        int b = Field(p, 2);
        if (b < 0 || n == 8)
            return false;
        d[n++] = (unsigned char)b;
    }
    if (!n)
        return false;
    VObdFrame(f16, id, d);
    return true;
}

int VObdGwAnswer(const char* text, unsigned char (*f)[16], int maxN)
{
    int n = 0;
    while (*text && n < maxN) {
        int len = (int)strcspn(text, "\r\n");
        char line[64];
        if (len < (int)sizeof(line)) {   // (longer: not a frame's)
            memcpy(line, text, len);
            line[len] = 0;
            n += VObdGwLine(line, f[n]);
        }
        text += len;
        text += strspn(text, "\r\n");
    }
    return n;
}

bool VObdGwHex(const unsigned char* q16, int* reqId, char* hex)
{
    int n = q16[6];   // (the single frame's PCI: 0N)
    if (n < 1 || n > 7)
        return false;
    *reqId = q16[2] << 24 | q16[3] << 16 | q16[4] << 8 | q16[5];
    for (int i = 0; i < n; i++)
        sprintf(hex + 2 * i, "%02X", q16[7 + i]);
    hex[2 * n] = 0;
    return true;
}

int VObdGwSetup(int reqId, int ansId, char (*cmd)[16])
{
    sprintf(cmd[0], "ATSH%03X", reqId);
    if (ansId == kVObdGwAny) {
        strcpy(cmd[1], "ATCF700");
        strcpy(cmd[2], "ATCM700");
        strcpy(cmd[3], "ATFCSM0");
        return 4;
    }
    sprintf(cmd[1], "ATCRA%03X", ansId);
    if (ansId == reqId + 8) {
        strcpy(cmd[2], "ATFCSM0");
        return 3;
    }
    sprintf(cmd[2], "ATFCSH%03X", reqId);
    strcpy(cmd[3], "ATFCSD300000");
    strcpy(cmd[4], "ATFCSM1");
    return 5;
}

// The shared part: ask - the asker's last question's number, done - the last answered; beat, asked - GetTickCount
// of VestaHome's last beat and of the last question (0 never)
struct VObdGwShm {
    volatile LONG ask, done;
    DWORD         beat, asked;
    int           ansId;
    unsigned char q[16];
    int           n;
    unsigned char f[kVObdGwFrames][16];
};

static VObdGwShm* Shm()   // (CE has no OpenFileMapping: the same name gives the same one)
{
    static VObdGwShm* s_shm;
    if (!s_shm) {
        HANDLE m = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(VObdGwShm), VOBDGW_SHM);
        if (m)
            s_shm = (VObdGwShm*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(VObdGwShm));
    }
    return s_shm;
}

static bool Recent(DWORD t, DWORD ms)
{
    return t && GetTickCount() - t < ms;
}

static DWORD Now()   // (never 0: 0 is "never")
{
    DWORD t = GetTickCount();
    return t ? t : 1;   // (not t | 1: a moment ahead of the clock - its age would wrap)
}

bool VObdGwUp()
{
    VObdGwShm* s = Shm();
    return s && Recent(s->beat, kVObdGwUpMs);
}

LONG VObdGwAsk(const unsigned char* q16, int ansId)
{
    VObdGwShm* s = Shm();
    if (!s)
        return 0;
    memcpy(s->q, q16, 16);
    s->ansId = ansId;
    s->asked = Now();
    LONG n = s->ask + 1;
    if (n <= 0)
        n = 1;
    InterlockedExchange((LONG*)&s->ask, n);
    return n;
}

int VObdGwGot(LONG n, unsigned char (*f)[16], int maxN)
{
    VObdGwShm* s = Shm();
    if (!s || s->done != n) {
        if (s && s->ask == n)   // (the adapter pointed at a unit: it takes seconds)
            s->asked = Now();
        return -1;
    }
    int k = s->n < maxN ? s->n : maxN;
    memcpy(f, s->f, k * 16);
    return k;
}

void VObdGwBeat()
{
    VObdGwShm* s = Shm();
    if (s)
        s->beat = Now();
}

bool VObdGwWanted()
{
    VObdGwShm* s = Shm();
    return s && Recent(s->asked, kVObdGwWantMs);
}

LONG VObdGwTake(unsigned char* q16, int* ansId)
{
    VObdGwShm* s = Shm();
    LONG n = s ? s->ask : 0;
    if (!n || n == s->done)
        return 0;
    memcpy(q16, s->q, 16);
    *ansId = s->ansId;
    return n;
}

void VObdGwPut(LONG n, const unsigned char (*f)[16], int count)
{
    VObdGwShm* s = Shm();
    if (!s)
        return;
    s->n = count < kVObdGwFrames ? count : kVObdGwFrames;
    memcpy(s->f, f, s->n * 16);
    InterlockedExchange((LONG*)&s->done, n);
}

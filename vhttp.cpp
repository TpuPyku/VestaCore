// vhttp.cpp - VestaCore: the HTTP/1.1 client of VestaHome and OSMapsCE (it was OSMapsCE's native_osm/http.cpp and
// VestaHome's copy of it, https.cpp; one since 2026-11-04). See vhttp.h.
#include <winsock2.h>
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "vhttp.h"
#include "vsock.h"

extern "C" {
#include "bearssl.h"
}
#include "trust_anchors.inc"
#include "vder.h"

// HTTP/1.1 client with keep-alive, plain or TLS (BearSSL). One connection per host, a few hosts at a time (tile
// server, traffic provider, weather), shared by the program's threads; the endless streams (internet radio) each on a
// connection of their own.
//
// TLS: certificates are checked against the built-in roots (make_ta.py) or the caller's (NetOpen); a server by its
// IPv4 address - that address in its certificate (vder.h: BearSSL matches DNS names only). The unit's clock
// is reset on boot, so the validation date is the latest of: system clock, GPS date,
// build date.

static const int kConnectTimeoutSec = 10;
static const int kReadTimeoutSec    = 15;
static const int kMaxConns          = 3;

// A server by its IPv4 address: BearSSL's chain check (no name), then the address in the server's certificate
// (kept while it comes; bigger than ee - refused).
struct IpX509 {
    const br_x509_class*     vtable;
    br_x509_minimal_context* inner;
    unsigned char            ip[4];
    unsigned char            ee[4096];
    int                      len, depth;
    bool                     cut;
};

struct NetStream {   // a socket, plain or TLS: the pool's connections, the streams, MQTT (vhttp.h)
    SOCKET                  s;      // (first: SockRead and SockWrite get its address)
    bool                    tls;
    volatile bool           aborted;
    br_ssl_client_context   sc;
    br_x509_minimal_context xc;
    br_sslio_context        ioc;
    IpX509                  byIp;   // (a server by its address)
    unsigned char           iobuf[BR_SSL_BUFSIZE_BIDI];
};

struct Conn {
    char                    host[64];
    NetStream               net;           // its socket and TLS (net.tls: https)
    bool                    open;
    DWORD                   lastUse;
    bool                    tlsReady;      // context initialized: next reset may resume the session
    bool                    busy;          // a thread's request on it now
    bool                    spare;         // none free in the pool: its own, closed and freed after
};

// The connections are shared by the threads (the tiles' downloads, the maps' screen - offmaps.cpp: the user
// 2026-10-30, the regions' list never came while the tiles were downloading - one took the other's socket): a thread
// takes a free one under s_connCs and gives it back after its request.
static Conn*                s_conns[kMaxConns];
static CRITICAL_SECTION     s_connCs;
static volatile LONG        s_connCsDone;
static br_x509_trust_anchor s_tas[TA_COUNT];
static CRITICAL_SECTION     s_sharedLock;  // the DNS cache and the trust anchors: the requests' threads and the streams
static HttpSetup            s_setup;

#define Log(...) (s_setup.log ? s_setup.log(__VA_ARGS__) : (void)0)

void HttpInit(const HttpSetup* setup)
{
    s_setup = *setup;
    InitializeCriticalSection(&s_sharedLock);
}
static volatile LONG        s_gpsDays;     // days since 0 AD from GPS, 0 = unknown

// ---------------------------------------------------------------- time for X.509

// Days since January 1st, 0 AD (proleptic Gregorian), as BearSSL wants it.
static unsigned long DaysFromCivil(int y, int m, int d)
{
    // days since 1970-01-01, H. Hinnant's algorithm; 1970-01-01 = 719528 days since 0 AD
    y -= m <= 2;
    long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (unsigned long)(era * 146097 + (long)doe - 719468 + 719528);
}

static unsigned long BuildDays()
{
    static const char* months = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char* d = __DATE__;   // "Oct  2 2026"
    char mon[4] = { d[0], d[1], d[2], 0 };
    const char* p = strstr(months, mon);
    int month = p ? (int)(p - months) / 3 + 1 : 1;
    return DaysFromCivil(atoi(d + 7), month, atoi(d + 4));
}

void HttpSetGpsDate(int yyyymmdd)
{
    if (yyyymmdd > 20000000)
        s_gpsDays = (LONG)DaysFromCivil(yyyymmdd / 10000, yyyymmdd / 100 % 100, yyyymmdd % 100);
}

static void ValidationTime(unsigned long* days, unsigned long* secs)
{
    SYSTEMTIME t;
    GetSystemTime(&t);
    unsigned long d = DaysFromCivil(t.wYear, t.wMonth, t.wDay);
    *secs = t.wHour * 3600UL + t.wMinute * 60UL + t.wSecond;
    unsigned long b = BuildDays();
    if ((unsigned long)s_gpsDays > d)
        d = (unsigned long)s_gpsDays;
    if (b > d) {
        d = b;
        *secs = 12 * 3600UL;
    }
    *days = d;
}

// ---------------------------------------------------------------- entropy
// BearSSL has no system random source on Windows CE. The OS one is taken if the image has
// it (CeGenRandom or CryptGenRandom in coredll), plus timers and addresses as extra seed.

typedef BOOL (WINAPI *CeGenRandomFn)(DWORD, PBYTE);

static void InjectEntropy(br_ssl_engine_context* eng)
{
    unsigned char buf[64];
    int n = 0;
#ifdef UNDER_CE
    HMODULE core = GetModuleHandle(L"coredll.dll");
    CeGenRandomFn gen = core ? (CeGenRandomFn)GetProcAddress(core, L"CeGenRandom") : NULL;
    if (gen && gen(32, buf))
        n = 32;
#endif
    LARGE_INTEGER pc;
    QueryPerformanceCounter(&pc);
    DWORD extra[6] = { GetTickCount(), pc.LowPart, pc.HighPart, (DWORD)(size_t)&pc,
                       GetCurrentThreadId(), (DWORD)(size_t)eng };
    memcpy(buf + n, extra, sizeof(extra));
    n += sizeof(extra);
    SYSTEMTIME t;
    GetSystemTime(&t);
    memcpy(buf + n, &t, sizeof(t) < sizeof(buf) - n ? sizeof(t) : sizeof(buf) - n);
    n += sizeof(t) < sizeof(buf) - n ? sizeof(t) : sizeof(buf) - n;
    br_ssl_engine_inject_entropy(eng, buf, n);
}

// ---------------------------------------------------------------- sockets

static bool WaitSocket(SOCKET s, bool write, int sec)
{
    fd_set set, err;
    FD_ZERO(&set);
    FD_ZERO(&err);
    FD_SET(s, &set);
    FD_SET(s, &err);
    timeval tv;
    tv.tv_sec = sec;
    tv.tv_usec = 0;
    int r = write ? VSockSelect(NULL, &set, &err, &tv) : VSockSelect(&set, NULL, &err, &tv);
    return r > 0 && FD_ISSET(s, &set);
}

// Waits for the stream's socket in short pieces, so that NetAbort is only a flag: the socket shut down from another
// thread under a read broke inside CE's recv and took the program with it (the desk unit 2026-12-30).
static int NetWait(const NetStream* n, bool write, int ms)   // 1 ready, 0 nothing in ms, -1 broken or aborted
{
    DWORD t0 = GetTickCount();
    for (;;) {
        if (n->aborted)
            return -1;
        int left = ms - (int)(GetTickCount() - t0), step = left < 200 ? left > 0 ? left : 0 : 200;
        fd_set set, err;
        FD_ZERO(&set);
        FD_ZERO(&err);
        FD_SET(n->s, &set);
        FD_SET(n->s, &err);
        timeval tv = { 0, step * 1000 };
        int r = write ? VSockSelect(NULL, &set, &err, &tv) : VSockSelect(&set, NULL, &err, &tv);
        if (r)
            return r > 0 && FD_ISSET(n->s, &set) && !n->aborted ? 1 : -1;
        if (left <= step)
            return 0;
    }
}

static int SockRead(void* ctx, unsigned char* buf, size_t len)
{
    const NetStream* n = (const NetStream*)ctx;
    if (NetWait(n, false, kReadTimeoutSec * 1000) <= 0)
        return -1;
    int k = VSockRecv(n->s, (char*)buf, (int)len);
    return k > 0 ? k : -1;
}

static int SockWrite(void* ctx, const unsigned char* buf, size_t len)
{
    const NetStream* n = (const NetStream*)ctx;
    if (NetWait(n, true, kReadTimeoutSec * 1000) <= 0)
        return -1;
    int k = VSockSend(n->s, (const char*)buf, (int)len);
    return k > 0 ? k : -1;
}

// Resolved addresses are kept, as in YaMapsCE: the traffic servers close the connection after every picture,
// so a lookup per request made every hiccup of the unit's DNS (through the phone) an error - "no network
// (DNS)" again and again, with lookups of 1.5-11 s. A host is resolved once and again after kDnsTtlMs or a
// failed connect; when the lookup fails, its last address is used.
static const DWORD kDnsTtlMs = 30 * 60 * 1000;
struct DnsEntry { char host[64]; unsigned long addr; DWORD tick; bool fresh; };
static DnsEntry s_dns[8];

static int Resolve(const char* host, unsigned long* addr)
{
    *addr = inet_addr(host);   // (an address already: no name server asked - none without a network)
    if (*addr != INADDR_NONE)
        return NET_OK;
    DnsEntry* e = NULL;
    for (int i = 0; i < 8 && !e; i++)
        if (!strcmp(s_dns[i].host, host))
            e = &s_dns[i];
    if (e && e->fresh && GetTickCount() - e->tick < kDnsTtlMs) {
        *addr = e->addr;
        return NET_OK;
    }
    hostent* he = VSockHost(host);
    if (!he) {
        if (e) {
            Log("http: gethostbyname(%s) failed (%d), using the last address", host, WSAGetLastError());
            *addr = e->addr;
            return NET_OK;
        }
        Log("http: gethostbyname(%s) failed (%d)", host, WSAGetLastError());
        return NET_DNS;
    }
    if (!e) {   // a free slot, or the oldest one
        e = &s_dns[0];
        for (int i = 1; i < 8; i++)
            if (!s_dns[i].host[0] || (e->host[0] && s_dns[i].tick < e->tick))
                e = &s_dns[i];
        strncpy(e->host, host, sizeof(e->host) - 1);
        e->host[sizeof(e->host) - 1] = 0;
    }
    memcpy(&e->addr, he->h_addr_list[0], 4);
    e->tick = GetTickCount();
    e->fresh = true;
    *addr = e->addr;
    return NET_OK;
}

// The address didn't answer: look the host up again next time (its address is still the fallback).
static void ResolveAgain(const char* host)
{
    for (int i = 0; i < 8; i++)
        if (!strcmp(s_dns[i].host, host))
            s_dns[i].fresh = false;
}

static int Connect(const char* host, int port, SOCKET* out)
{
    unsigned long addr;
    EnterCriticalSection(&s_sharedLock);
    int dns = Resolve(host, &addr);
    LeaveCriticalSection(&s_sharedLock);
    if (dns != NET_OK)
        return dns;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET)
        return NET_CONNECT;
    sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons((u_short)port);
    sa.sin_addr.s_addr = addr;
    u_long nb = 1;
    ioctlsocket(s, FIONBIO, &nb);
    if ((VSockConnect(s, (sockaddr*)&sa, sizeof(sa)) != 0 && WSAGetLastError() != WSAEWOULDBLOCK) ||
        !WaitSocket(s, true, kConnectTimeoutSec)) {
        int e = WSAGetLastError(), so = 0, sl = sizeof(so);   // (the socket's own: 10061 refused, 10060 timed out)
        if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&so, &sl) == 0 && so)
            e = so;
        Log("http: connect to %s:%d failed (%d)", host, port, e);
        closesocket(s);
        EnterCriticalSection(&s_sharedLock);
        ResolveAgain(host);
        LeaveCriticalSection(&s_sharedLock);
        return NET_CONNECT;
    }
    nb = 0;
    ioctlsocket(s, FIONBIO, &nb);
    *out = s;
    return NET_OK;
}

// ---------------------------------------------------------------- connections

static void EnsureTrustAnchors()
{
    EnterCriticalSection(&s_sharedLock);
    if (!s_tas[0].dn.data)
        InitTrustAnchors(s_tas);
    LeaveCriticalSection(&s_sharedLock);
}

static void CloseConn(Conn* c)
{
    if (c->open)
        closesocket(c->net.s);
    c->open = false;
}

// A free connection to the host (its own kept, else a new slot, else the oldest free one for it), busy now; all
// busy - a spare of its own. NULL: no memory.
static Conn* PickConn(const char* host, bool https)
{
    int freeSlot = -1;
    Conn* oldest = NULL;
    for (int i = 0; i < kMaxConns; i++) {
        Conn* c = s_conns[i];
        if (!c) {
            if (freeSlot < 0)
                freeSlot = i;
            continue;
        }
        if (c->busy)
            continue;
        if (!strcmp(c->host, host) && c->net.tls == https)
            return c;
        if (!oldest || c->lastUse < oldest->lastUse)
            oldest = c;
    }
    Conn* c;
    if (freeSlot >= 0 || !oldest) {
        c = (Conn*)calloc(1, sizeof(Conn));
        if (!c)
            return NULL;
        if (freeSlot >= 0)
            s_conns[freeSlot] = c;
        else
            c->spare = true;
    } else {
        c = oldest;
        CloseConn(c);
        c->tlsReady = false;   // other host: no session to resume
    }
    strncpy(c->host, host, sizeof(c->host) - 1);
    c->host[sizeof(c->host) - 1] = 0;
    c->net.tls = https;
    return c;
}

static Conn* GetConn(const char* host, bool https)   // a connection for this thread's request (ReleaseConn after)
{
    if (!InterlockedExchange((LONG*)&s_connCsDone, 1))
        InitializeCriticalSection(&s_connCs);
    EnterCriticalSection(&s_connCs);
    Conn* c = PickConn(host, https);
    if (c)
        c->busy = true;
    LeaveCriticalSection(&s_connCs);
    return c;
}

static void ReleaseConn(Conn* c)
{
    EnterCriticalSection(&s_connCs);
    c->busy = false;
    LeaveCriticalSection(&s_connCs);
    if (c->spare) {   // (not in the pool: no one else has it)
        CloseConn(c);
        free(c);
    }
}

static int OpenConn(Conn* c)
{
    int err = Connect(c->host, c->net.tls ? 443 : 80, &c->net.s);
    if (err != NET_OK)
        return err;
    c->open = true;
    if (!c->net.tls)
        return NET_OK;

    bool resume = c->tlsReady;
    if (!c->tlsReady) {
        EnsureTrustAnchors();
        br_ssl_client_init_full(&c->net.sc, &c->net.xc, s_tas, TA_COUNT);
        br_ssl_engine_set_buffer(&c->net.sc.eng, c->net.iobuf, sizeof(c->net.iobuf), 1);
        c->tlsReady = true;
    }
    unsigned long days, secs;
    ValidationTime(&days, &secs);
    br_x509_minimal_set_time(&c->net.xc, days, secs);
    InjectEntropy(&c->net.sc.eng);
    if (!br_ssl_client_reset(&c->net.sc, c->host, resume ? 1 : 0)) {
        Log("http: TLS reset failed (%d)", br_ssl_engine_last_error(&c->net.sc.eng));
        CloseConn(c);
        return NET_TLS;
    }
    br_sslio_init(&c->net.ioc, &c->net.sc.eng, SockRead, &c->net.s, SockWrite, &c->net.s);
    return NET_OK;
}

// A socket's bytes, through TLS when tls is given (the pooled connections and the streams alike).
static int IoWrite(SOCKET* s, br_sslio_context* tls, const void* data, int len)   // 0: all sent
{
    if (tls)
        return br_sslio_write_all(tls, data, len) >= 0 && br_sslio_flush(tls) >= 0 ? 0 : -1;
    for (int sent = 0; sent < len;) {
        int k = SockWrite(s, (const unsigned char*)data + sent, len - sent);
        if (k < 0)
            return -1;
        sent += k;
    }
    return 0;
}

static int IoRead(SOCKET* s, br_sslio_context* tls, char* buf, int len)
{
    return tls ? br_sslio_read(tls, buf, len) : SockRead(s, (unsigned char*)buf, len);
}

static int NetRaw(NetStream* n, char* buf, int len)
{
    return n->aborted ? -1 : IoRead(&n->s, n->tls ? &n->ioc : NULL, buf, len);
}

int NetWrite(NetStream* n, const void* data, int len)
{
    return n->aborted ? -1 : IoWrite(&n->s, n->tls ? &n->ioc : NULL, data, len);
}

// ---------------------------------------------------------------- HTTP

// Reads exactly len bytes (from the leftover buffer first).
struct Reader {
    Conn* c;
    char  buf[4096];
    int   pos, end;
};

static int ReadByte(Reader* r)
{
    if (r->pos == r->end) {
        int n = NetRaw(&r->c->net, r->buf, sizeof(r->buf));
        if (n <= 0)
            return -1;
        r->pos = 0;
        r->end = n;
    }
    return (unsigned char)r->buf[r->pos++];
}

static bool ReadLine(Reader* r, char* line, int max)
{
    int n = 0;
    for (;;) {
        int ch = ReadByte(r);
        if (ch < 0)
            return false;
        if (ch == '\n')
            break;
        if (ch != '\r' && n < max - 1)
            line[n++] = (char)ch;
    }
    line[n] = 0;
    return true;
}

static bool ReadBytes(Reader* r, char* out, int len)
{
    while (len > 0) {
        if (r->pos == r->end) {
            int n = NetRaw(&r->c->net, r->buf, sizeof(r->buf));
            if (n <= 0)
                return false;
            r->pos = 0;
            r->end = n;
        }
        int k = r->end - r->pos < len ? r->end - r->pos : len;
        memcpy(out, r->buf + r->pos, k);
        r->pos += k;
        out += k;
        len -= k;
    }
    return true;
}

static bool Grow(char** body, int* cap, int need)
{
    if (need <= *cap)
        return true;
    if (need > s_setup.maxBody)
        return false;
    int c = *cap ? *cap : 64 * 1024;
    while (c < need)
        c *= 2;
    char* b = (char*)realloc(*body, c + 1);
    if (!b)
        return false;
    *body = b;
    *cap = c;
    return true;
}

// One request on an open connection. *answered tells whether the server answered anything:
// a dead keep-alive connection fails before that and the request is retried.
// The request: its path may be long (a redirect's signed URL: ~1 KB), with the extra headers
static int Request(Conn* c, const char* path, const char* ifNoneMatch, const HttpExtra* extra)
{
    char cond[160] = "";
    if (ifNoneMatch && ifNoneMatch[0])
        _snprintf(cond, sizeof(cond), "If-None-Match: %s\r\n", ifNoneMatch);
    const char* more = extra && extra->headers ? extra->headers : "";
    bool post = extra && extra->post;   // (a POST: its body after the head, its length told)
    if (post)
        _snprintf(cond + strlen(cond), sizeof(cond) - strlen(cond), "Content-Length: %d\r\n", extra->postLen);
    int cap = (int)(strlen(path) + strlen(more) + strlen(c->host) + strlen(s_setup.userAgent) + strlen(s_setup.accept) + 512);
    char* req = (char*)malloc(cap);
    if (!req)
        return NET_MEMORY;
    int n = _snprintf(req, cap,
        "%s %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: %s\r\nAccept: %s\r\n%s%sConnection: keep-alive\r\n\r\n",
        post ? "POST" : "GET", path, c->host, s_setup.userAgent, s_setup.accept, cond, more);
    int err = n < 0 || NetWrite(&c->net, req, n) < 0 ? NET_CONNECT : NET_OK;
    if (err == NET_OK && post && extra->postLen > 0 && NetWrite(&c->net, extra->post, extra->postLen) < 0)
        err = NET_CONNECT;
    free(req);
    return err;
}

static void Value(const char* line, int skip, char* out, int cap)   // a header's value (past its name and spaces)
{
    const char* v = line + skip;
    while (*v == ' ')
        v++;
    strncpy(out, v, cap - 1);
    out[cap - 1] = 0;
}

static int Exchange(Conn* c, const char* path, const char* ifNoneMatch, unsigned char** bodyOut, int* bodyLen,
                    int* status, char* etag, int etagCap, bool* answered, const HttpExtra* extra)
{
    *answered = false;
    int sent = Request(c, path, ifNoneMatch, extra);
    if (sent != NET_OK)
        return sent;

    Reader* r = (Reader*)malloc(sizeof(Reader));
    if (!r)
        return NET_MEMORY;
    r->c = c;
    r->pos = r->end = 0;

    char line[4096];   // (a redirect's Location: ~1 KB)
    int result = NET_OK;
    char* body = NULL;
    int cap = 0, len = 0;
    int contentLength = -1;
    bool chunked = false, closeAfter = false;

    if (!ReadLine(r, line, sizeof(line))) {
        result = NET_TIMEOUT;
        goto done;
    }
    *answered = true;
    if (strncmp(line, "HTTP/1.", 7) != 0) {
        result = NET_HTTP;
        goto done;
    }
    *status = atoi(line + 9);
    closeAfter = line[7] == '0';
    for (;;) {
        if (!ReadLine(r, line, sizeof(line))) {
            result = NET_TIMEOUT;
            goto done;
        }
        if (!line[0])
            break;
        if (!_strnicmp(line, "Content-Length:", 15))
            contentLength = atoi(line + 15);
        else if (!_strnicmp(line, "Transfer-Encoding:", 18) && strstr(line + 18, "chunked"))
            chunked = true;
        else if (!_strnicmp(line, "Connection:", 11) && strstr(line + 11, "close"))
            closeAfter = true;
        else if (etag && !_strnicmp(line, "ETag:", 5))
            Value(line, 5, etag, etagCap);
        else if (extra && extra->location && !_strnicmp(line, "Location:", 9))
            Value(line, 9, extra->location, extra->locCap);
        else if (extra && extra->date && !_strnicmp(line, "Date:", 5))
            Value(line, 5, extra->date, extra->dateCap);
    }

    if (*status == 304) {
        // not modified: never has a body, even without Content-Length
    } else if (chunked) {
        for (;;) {
            if (!ReadLine(r, line, sizeof(line))) {
                result = NET_TIMEOUT;
                goto done;
            }
            int size = (int)strtol(line, NULL, 16);
            if (size <= 0)
                break;
            if (!Grow(&body, &cap, len + size)) {
                result = NET_MEMORY;
                goto done;
            }
            if (!ReadBytes(r, body + len, size) || !ReadLine(r, line, sizeof(line))) {
                result = NET_TIMEOUT;
                goto done;
            }
            len += size;
        }
        while (ReadLine(r, line, sizeof(line)) && line[0]) {}   // trailers
    } else if (contentLength >= 0) {
        if (!Grow(&body, &cap, contentLength)) {
            result = NET_MEMORY;
            goto done;
        }
        if (!ReadBytes(r, body, contentLength)) {
            result = NET_TIMEOUT;
            goto done;
        }
        len = contentLength;
    } else {
        // no length: the body ends when the server closes the connection
        closeAfter = true;
        for (;;) {
            if (!Grow(&body, &cap, len + 4096)) {
                result = NET_MEMORY;
                goto done;
            }
            int k = r->end - r->pos;
            if (k > 0) {
                memcpy(body + len, r->buf + r->pos, k);
                len += k;
                r->pos = r->end;
                continue;
            }
            k = NetRaw(&c->net, body + len, 4096);
            if (k <= 0)
                break;
            len += k;
        }
    }

done:
    free(r);
    if (result != NET_OK) {
        free(body);
        CloseConn(c);
        return result;
    }
    if (closeAfter)
        CloseConn(c);
    if (!body && !Grow(&body, &cap, 1))
        return NET_MEMORY;
    body[len] = 0;
    *bodyOut = (unsigned char*)body;
    *bodyLen = len;
    return NET_OK;
}

static int Fetch(Conn* c, const char* host, const char* path, unsigned char** body, int* bodyLen, int* status,
                 const char* ifNoneMatch, char* etag, int etagCap, const HttpExtra* extra)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        bool reused = c->open;
        if (!c->open) {
            int err = OpenConn(c);
            if (err != NET_OK)
                return err;
        }
        bool answered;
        int err = Exchange(c, path, ifNoneMatch, body, bodyLen, status, etag, etagCap, &answered, extra);
        c->lastUse = GetTickCount();
        if (err == NET_OK)
            return NET_OK;
        if (c->net.tls && !answered) {
            int tls = br_ssl_engine_last_error(&c->net.sc.eng);
            if (tls != BR_ERR_OK && tls != BR_ERR_IO) {
                Log("http: TLS error %d with %s", tls, host);
                CloseConn(c);
                c->tlsReady = false;
                return NET_TLS;
            }
        }
        if (!answered)   // (the user's log 2026-10-30: the catalog "HTTP 0" with nothing about it)
            Log("http: %s: no answer (%d, TLS %d, %s)", host, err, c->net.tls ? br_ssl_engine_last_error(&c->net.sc.eng) : 0,
                reused ? "kept" : "new");
        if (!reused || answered)
            return err;
        // the server had closed the idle keep-alive connection: try once more on a new one
    }
    return NET_CONNECT;
}

int HttpGet(const char* host, bool https, const char* path, unsigned char** body, int* bodyLen, int* status,
            const char* ifNoneMatch, char* etag, int etagCap, const HttpExtra* extra)
{
    *status = 0;
    if (etag)
        etag[0] = 0;
    if (extra && extra->date)
        extra->date[0] = 0;
    Conn* c = GetConn(host, https);
    if (!c)
        return NET_MEMORY;
    int err = Fetch(c, host, path, body, bodyLen, status, ifNoneMatch, etag, etagCap, extra);
    ReleaseConn(c);
    return err;
}

void HttpCloseAll()
{
    for (int i = 0; i < kMaxConns; i++)
        if (s_conns[i]) {
            CloseConn(s_conns[i]);
            free(s_conns[i]);
            s_conns[i] = NULL;
        }
}

// ---------------------------------------------------------------- streams (internet radio)
// One endless GET per stream on its own connection (not one of s_conns: it may play for hours). HTTP/1.0, so the servers send the body as it is, without chunks, until they close;
// redirects (also http -> https) are followed. The reader blocks in HttpStreamRead; HttpStreamAbort from another
// thread and the read returns (NetWait).

struct HttpStream {
    NetStream net;
    char      buf[4096];   // what came with the headers
    int       pos, end;
    int       length;      // Content-Length, -1 none
    int       status;      // the answer's HTTP status
};

// IpX509's BearSSL class: each call passed on to the minimal engine (inner), the server's certificate kept.
#define IP_X509(ctx) ((IpX509*)(ctx))
#define IP_INNER(ctx) (&IP_X509(ctx)->inner->vtable)

static void IpStartChain(const br_x509_class** ctx, const char*)
{
    IP_X509(ctx)->len = IP_X509(ctx)->depth = 0;
    IP_X509(ctx)->cut = false;
    (*IP_INNER(ctx))->start_chain(IP_INNER(ctx), NULL);
}

static void IpStartCert(const br_x509_class** ctx, uint32_t length)
{
    (*IP_INNER(ctx))->start_cert(IP_INNER(ctx), length);
}

static void IpAppend(const br_x509_class** ctx, const unsigned char* buf, size_t len)
{
    IpX509* x = IP_X509(ctx);
    if (!x->depth && len > sizeof(x->ee) - x->len)
        x->cut = true;
    else if (!x->depth) {
        memcpy(x->ee + x->len, buf, len);
        x->len += (int)len;
    }
    (*IP_INNER(ctx))->append(IP_INNER(ctx), buf, len);
}

static void IpEndCert(const br_x509_class** ctx)
{
    IP_X509(ctx)->depth++;
    (*IP_INNER(ctx))->end_cert(IP_INNER(ctx));
}

static unsigned IpEndChain(const br_x509_class** ctx)
{
    IpX509* x = IP_X509(ctx);
    unsigned r = (*IP_INNER(ctx))->end_chain(IP_INNER(ctx));
    if (!r && (x->cut || !VDerSanHasIp(x->ee, x->len, x->ip, 4)))
        r = BR_ERR_X509_BAD_SERVER_NAME;
    return r;
}

static const br_x509_pkey* IpGetPkey(const br_x509_class* const* ctx, unsigned* usages)
{
    return (*IP_INNER(ctx))->get_pkey(IP_INNER(ctx), usages);
}

static const br_x509_class kIpX509 = {
    sizeof(IpX509), IpStartChain, IpStartCert, IpAppend, IpEndCert, IpEndChain, IpGetPkey
};

// The socket, and TLS set up (its handshake comes with the first write or read).
static int NetStart(NetStream* n, const char* host, int port, bool tls, const NetCa* ca)
{
    n->tls = tls;
    int err = Connect(host, port, &n->s);
    if (err != NET_OK) {
        n->s = INVALID_SOCKET;
        return err;
    }
    if (!tls)
        return NET_OK;
    const br_x509_trust_anchor* tas = s_tas;
    size_t count = TA_COUNT;
    if (ca) {
        tas = (const br_x509_trust_anchor*)ca->anchors;
        count = ca->count;
    } else {
        EnsureTrustAnchors();
    }
    br_ssl_client_init_full(&n->sc, &n->xc, tas, count);
    br_ssl_engine_set_buffer(&n->sc.eng, n->iobuf, sizeof(n->iobuf), 1);
    unsigned long days, secs;
    ValidationTime(&days, &secs);
    br_x509_minimal_set_time(&n->xc, days, secs);
    InjectEntropy(&n->sc.eng);
    unsigned long ip = inet_addr(host);
    bool byAddress = ip != INADDR_NONE;   // (no name to send or to match: the address in its certificate)
    if (byAddress) {
        n->byIp.vtable = &kIpX509;
        n->byIp.inner = &n->xc;
        memcpy(n->byIp.ip, &ip, 4);
        br_ssl_engine_set_x509(&n->sc.eng, &n->byIp.vtable);
    }
    if (!br_ssl_client_reset(&n->sc, byAddress ? NULL : host, 0))
        return NET_TLS;
    br_sslio_init(&n->ioc, &n->sc.eng, SockRead, &n->s, SockWrite, &n->s);
    return NET_OK;
}

static int NetTlsError(NetStream* n, int otherwise)
{
    if (!n->tls)
        return otherwise;
    int tls = br_ssl_engine_last_error(&n->sc.eng);
    return tls != BR_ERR_OK && tls != BR_ERR_IO ? NET_TLS : otherwise;
}


// "http(s)://host[:port]/path" -> its parts; false if it is not such a URL.
static bool SplitUrl(const char* url, bool* https, char* host, int hostCap, int* port, char* path, int pathCap)
{
    const char* p;
    if (!_strnicmp(url, "http://", 7)) {
        *https = false;
        p = url + 7;
    } else if (!_strnicmp(url, "https://", 8)) {
        *https = true;
        p = url + 8;
    } else {
        return false;
    }
    const char* slash = strchr(p, '/');
    const char* hend = slash ? slash : p + strlen(p);
    const char* colon = (const char*)memchr(p, ':', hend - p);
    int hl = (int)((colon ? colon : hend) - p);
    if (hl <= 0 || hl >= hostCap)
        return false;
    memcpy(host, p, hl);
    host[hl] = 0;
    *port = colon ? atoi(colon + 1) : *https ? 443 : 80;
    if (*port <= 0 || *port > 65535)
        return false;
    _snprintf(path, pathCap, "%s", slash ? slash : "/");
    path[pathCap - 1] = 0;
    return true;
}

static bool StreamLine(HttpStream* st, char* line, int max)
{
    int n = 0;
    for (;;) {
        if (st->pos == st->end) {
            int k = NetRaw(&st->net, st->buf, sizeof(st->buf));
            if (k <= 0)
                return false;
            st->pos = 0;
            st->end = k;
        }
        char ch = st->buf[st->pos++];
        if (ch == '\n')
            break;
        if (ch != '\r' && n < max - 1)
            line[n++] = ch;
    }
    line[n] = 0;
    return true;
}

static void Copy(char* to, int cap, const char* from)
{
    strncpy(to, from, cap - 1);
    to[cap - 1] = 0;
}

// One request on a new connection: NET_OK with the headers read (the body comes next), or with a redirect's
// address in `location` (absolute).
static int StreamRequest(HttpStream* st, const char* url, char* location, int locCap, int* metaint, char* name,
                         int nameCap, char* type, int typeCap)
{
    char host[128], path[1024];
    int port;
    bool https;
    location[0] = 0;
    st->length = -1;
    if (!SplitUrl(url, &https, host, sizeof(host), &port, path, sizeof(path)))
        return NET_HTTP;
    int err = NetStart(&st->net, host, port, https, NULL);
    if (err != NET_OK)
        return err;
    char hostHdr[140], req[1400];
    if (port == (https ? 443 : 80))
        Copy(hostHdr, sizeof(hostHdr), host);
    else
        _snprintf(hostHdr, sizeof(hostHdr), "%s:%d", host, port);
    hostHdr[sizeof(hostHdr) - 1] = 0;
    int n = _snprintf(req, sizeof(req), "GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: %s\r\n"
                      "Accept: */*\r\nIcy-MetaData: 1\r\nConnection: close\r\n\r\n", path, hostHdr, s_setup.userAgent);
    if (n < 0)
        return NET_HTTP;
    if (NetWrite(&st->net, req, n) != 0)
        return NetTlsError(&st->net, NET_CONNECT);
    char line[1024];
    if (!StreamLine(st, line, sizeof(line)))
        return NetTlsError(&st->net, NET_TIMEOUT);
    int status;
    if (!strncmp(line, "HTTP/1.", 7) && strlen(line) >= 12)
        status = atoi(line + 9);
    else if (!strncmp(line, "ICY ", 4))   // old SHOUTcast servers
        status = atoi(line + 4);
    else
        return NET_HTTP;
    st->status = status;
    for (;;) {
        if (!StreamLine(st, line, sizeof(line)))
            return NET_TIMEOUT;
        if (!line[0])
            break;
        const char* v = strchr(line, ':');
        if (!v)
            continue;
        for (v++; *v == ' '; v++) {}
        if (!_strnicmp(line, "Location:", 9)) {
            if (v[0] == '/')   // relative: on the same server
                _snprintf(location, locCap, "%s://%s%s", https ? "https" : "http", hostHdr, v);
            else
                _snprintf(location, locCap, "%s", v);
            location[locCap - 1] = 0;
        } else if (!_strnicmp(line, "Content-Length:", 15)) {
            st->length = atoi(v);
        } else if (!_strnicmp(line, "icy-metaint:", 12)) {
            *metaint = atoi(v);
        } else if (!_strnicmp(line, "icy-name:", 9)) {
            Copy(name, nameCap, v);
        } else if (!_strnicmp(line, "Content-Type:", 13)) {
            Copy(type, typeCap, v);
        }
    }
    if (status >= 300 && status < 400 && location[0])
        return NET_OK;
    location[0] = 0;
    return status == 200 ? NET_OK : NET_HTTP;
}

static void NetFree(NetStream* n)   // its socket (the memory is the caller's)
{
    if (n->s != INVALID_SOCKET)
        closesocket(n->s);
}

static void StreamFree(HttpStream* st)
{
    NetFree(&st->net);
    free(st);
}

static HttpStream* StreamOpen(const char* url, int* err, int* metaint, char* name, int nameCap, char* type,
                              int typeCap, int* status, char* body, int bodyCap)
{
    char cur[1024], next[1024];
    Copy(cur, sizeof(cur), url);
    *metaint = 0;
    name[0] = type[0] = 0;
    for (int hop = 0; hop < 5; hop++) {
        HttpStream* st = (HttpStream*)calloc(1, sizeof(HttpStream));
        if (!st) {
            *err = NET_MEMORY;
            return NULL;
        }
        st->net.s = INVALID_SOCKET;
        *err = StreamRequest(st, cur, next, sizeof(next), metaint, name, nameCap, type, typeCap);
        if (status)
            *status = st->status;
        if (*err == NET_OK && !next[0])
            return st;
        if (*err == NET_HTTP && st->status >= 400 && body && bodyCap > 1) {   // (the server's own error text)
            int n = 0, k;
            while (n < bodyCap - 1 && (st->length < 0 || n < st->length) &&
                   (k = HttpStreamRead(st, body + n, bodyCap - 1 - n)) > 0)
                n += k;
            body[n] = 0;
        }
        StreamFree(st);
        if (*err != NET_OK)
            return NULL;
        strcpy(cur, next);   // a redirect
        *metaint = 0;
    }
    *err = NET_HTTP;
    return NULL;
}

HttpStream* HttpStreamOpen(const char* url, int* err, int* metaint, char* name, int nameCap, char* type,
                           int typeCap)
{
    return StreamOpen(url, err, metaint, name, nameCap, type, typeCap, NULL, NULL, 0);
}

HttpStream* HttpStreamOpenErr(const char* url, int* err, int* status, char* body, int bodyCap)
{
    int metaint;
    char name[8], type[48];
    if (body && bodyCap > 0)
        body[0] = 0;
    return StreamOpen(url, err, &metaint, name, sizeof(name), type, sizeof(type), status, body, bodyCap);
}

int HttpStreamRead(HttpStream* st, char* buf, int len)
{
    if (st->pos < st->end) {
        int k = st->end - st->pos < len ? st->end - st->pos : len;
        memcpy(buf, st->buf + st->pos, k);
        st->pos += k;
        return k;
    }
    return NetRaw(&st->net, buf, len);
}

int HttpStreamLength(HttpStream* st)
{
    return st->length;
}

void HttpStreamAbort(HttpStream* st)
{
    NetAbort(&st->net);
}

void HttpStreamClose(HttpStream* st)
{
    StreamFree(st);
}

// ---------------------------------------------------------------- raw streams (MQTT)

NetStream* NetOpen(const char* host, int port, bool tls, const NetCa* ca, int* err)
{
    NetStream* n = (NetStream*)calloc(1, sizeof(NetStream));
    if (!n) {
        *err = NET_MEMORY;
        return NULL;
    }
    *err = NetStart(n, host, port, tls, ca);
    if (*err == NET_OK && tls && br_sslio_flush(&n->ioc) < 0)   // the handshake now: a bad certificate shows here
        *err = NetTlsError(n, NET_CONNECT);
    if (*err == NET_OK)
        return n;
    NetClose(n);
    return NULL;
}

static bool Buffered(NetStream* n)   // decrypted bytes already in BearSSL's buffer: no need to wait for the socket
{
    return n->tls && (br_ssl_engine_current_state(&n->sc.eng) & BR_SSL_RECVAPP);
}

int NetRead(NetStream* n, char* buf, int len, int waitMs)
{
    if (n->aborted)
        return -1;
    if (!Buffered(n)) {   // nothing yet: wait on the socket alone, so a quiet wait does not break the TLS engine
        int r = NetWait(n, false, waitMs);
        if (r <= 0)
            return r;
    }
    return NetRaw(n, buf, len);
}

void NetAbort(NetStream* n)
{
    n->aborted = true;   // (NetWait sees it; the reader closes the socket)
}

void NetClose(NetStream* n)
{
    NetFree(n);
    free(n);
}

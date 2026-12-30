// test_vsock.cpp - vsock.h: a fault inside a socket's call is a failed call, the caller goes on; the usual answers
// pass unchanged. Exit code: the failed checks.
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>

static bool s_fault;   // the made-up stack: true - it faults, as CE's wspm.dll did
static int Stack(int answer)
{
    if (s_fault)
        RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, NULL);
    return answer;
}
static int TestConnect(SOCKET, const sockaddr*, int) { WSASetLastError(WSAEWOULDBLOCK); return Stack(-1); }
static int TestRecv(SOCKET, char* b, int n, int) { b[0] = 'r'; return Stack(n); }
static int TestSend(SOCKET, const char*, int n, int) { return Stack(n); }
static int TestSelect(int, fd_set*, fd_set*, fd_set*, const timeval* tv) { return Stack((int)tv->tv_sec); }
static hostent s_found;
static hostent* TestHost(const char*) { Stack(0); return &s_found; }
#define connect TestConnect
#define recv TestRecv
#define send TestSend
#define select TestSelect
#define gethostbyname TestHost
#include "vsock.h"

static int s_failed, s_checks;
static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static bool Aborted(int r)   // failed, and with the error of a connection broken off
{
    bool ok = r == SOCKET_ERROR && WSAGetLastError() == WSAECONNABORTED;
    WSASetLastError(0);
    return ok;
}

int main()
{
    WSADATA w;
    WSAStartup(MAKEWORD(2, 2), &w);
    char b[4] = "";
    sockaddr sa = { 0 };
    timeval tv = { 3, 0 };
    Check(VSockConnect(1, &sa, sizeof(sa)) == -1 && WSAGetLastError() == WSAEWOULDBLOCK, "connect: its answer and error kept");
    Check(VSockRecv(1, b, 4) == 4 && b[0] == 'r', "recv: the bytes");
    Check(VSockSend(1, "abc", 3) == 3, "send: the bytes");
    Check(VSockSelect(NULL, NULL, NULL, &tv) == 3, "select: its answer");
    Check(VSockHost("x") == &s_found, "gethostbyname: its answer");
    s_fault = true;
    Check(Aborted(VSockConnect(1, &sa, sizeof(sa))), "connect: a fault is a failed call");
    Check(Aborted(VSockRecv(1, b, 4)), "recv: a fault is a failed call");
    Check(Aborted(VSockSend(1, "abc", 3)), "send: a fault is a failed call");
    Check(Aborted(VSockSelect(NULL, NULL, NULL, &tv)), "select: a fault is a failed call");
    Check(!VSockHost("x") && WSAGetLastError() == WSAECONNABORTED, "gethostbyname: a fault is no address");
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// test_vclip.cpp - vclip.cpp on the PC with the real clipboard (test_vclip.bat); the text there before is put back.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "vclip.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

int main()
{
    wchar_t* was = VClipGet(NULL);   // (the user's text: back after)
    Check(VClipPut(NULL, L"Привет, mqtt\r\n2"), "put");
    wchar_t* got = VClipGet(NULL);
    Check(got && !wcscmp(got, L"Привет, mqtt\r\n2"), "got back whole");
    free(got);
    Check(VClipPut(NULL, L""), "an empty text put");
    got = VClipGet(NULL);
    Check(!got, "an empty text: none");
    free(got);
    if (OpenClipboard(NULL)) {
        EmptyClipboard();
        CloseClipboard();
    }
    Check(!VClipGet(NULL), "an empty clipboard: none");
    HWND other = CreateWindow(L"STATIC", L"", 0, 0, 0, 1, 1, NULL, NULL, NULL, NULL);   // the clipboard held by it
    if (other && OpenClipboard(other)) {
        HWND me = CreateWindow(L"STATIC", L"", 0, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
        Check(!VClipPut(me, L"z") && !VClipGet(me), "the clipboard held by another window: not put, none got");
        CloseClipboard();
        DestroyWindow(me);
    }
    DestroyWindow(other);
    if (was)
        VClipPut(NULL, was);
    free(was);
    printf("test_vclip: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// vpadcfg.cpp - VestaCore: the gamepad's settings and the driver's registry entry (vpadcfg.h)
#include <stdlib.h>
#include <string.h>
#include "vpad.h"
#include "vpadcfg.h"

unsigned long VPadButtonMask(const char* list)
{
    unsigned long mask = 0;
    const char* p = list;
    while (*p) {
        p += strspn(p, " ,");
        if (!strncmp(p, "home", 4)) {
            mask |= 1UL << VPAD_HOME;
            p += 4;
            continue;
        }
        char* end;
        long n = strtol(p, &end, 10);
        if (end == p)
            break;
        if (n >= 1 && n < VPAD_HOME)
            mask |= 1UL << (n - 1);
        p = end;
    }
    return mask;
}

#ifdef UNDER_CE
static const wchar_t* const kKeys[] = {
    L"Drivers\\HID\\LoadClients\\Default\\Default\\1_5\\VestaPad",   // a gamepad
    L"Drivers\\HID\\LoadClients\\Default\\Default\\1_4\\VestaPad",   // a joystick
};

bool VPadDriverGet(wchar_t* dll, int cap)
{
    HKEY k;
    dll[0] = 0;
    if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, kKeys[0], 0, 0, &k) != ERROR_SUCCESS)
        return false;
    DWORD type, cb = (DWORD)(cap - 1) * sizeof(wchar_t);
    bool ok = RegQueryValueEx(k, L"DLL", NULL, &type, (BYTE*)dll, &cb) == ERROR_SUCCESS && type == REG_SZ;
    RegCloseKey(k);
    dll[ok ? cb / sizeof(wchar_t) : 0] = 0;
    return ok && dll[0];
}

bool VPadDriverSet(const wchar_t* dll)
{
    bool ok = true;
    for (int i = 0; i < 2; i++) {
        HKEY k;
        DWORD how;
        if (!dll) {
            RegDeleteKey(HKEY_LOCAL_MACHINE, kKeys[i]);
            continue;
        }
        if (RegCreateKeyEx(HKEY_LOCAL_MACHINE, kKeys[i], 0, NULL, 0, 0, NULL, &k, &how) != ERROR_SUCCESS) {
            ok = false;
            continue;
        }
        ok = RegSetValueEx(k, L"DLL", 0, REG_SZ, (const BYTE*)dll, (DWORD)(wcslen(dll) + 1) * sizeof(wchar_t)) ==
             ERROR_SUCCESS && ok;
        RegCloseKey(k);
    }
    return ok;
}
#else
bool VPadDriverGet(wchar_t* dll, int)
{
    dll[0] = 0;
    return false;
}

bool VPadDriverSet(const wchar_t*)
{
    return false;
}
#endif

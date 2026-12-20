// vpadcfg.h - VestaCore: the games' side of the USB gamepad (RetroCE, DoomCE; the user 2026-12-21: "DoomCE - добавь
// поддержку джойстика"): a button list from the settings, and the driver's one registry entry. USBHID.DLL loads the
// HID client VestaPad.dll (RetroCE's repo) from HKLM\Drivers\HID\LoadClients\Default\Default\1_5 (gamepad) and 1_4
// (joystick) \VestaPad "DLL"; the unit's registry is new each boot, so a game writes it at its start - one entry for
// every game (two DLL copies loaded at once would each count their own slots).
#ifndef VPADCFG_H
#define VPADCFG_H

#include <windows.h>

// ---- pure (test_vpadhid)

// "1,4,home" - HID buttons by number (1..30) and "home" (VPAD_HOME, a consumer key) into VPadState.buttons' bits; the
// rest ignored; 0 - none
unsigned long VPadButtonMask(const char* list);

// ---- the OS (Windows CE only; the PC: false, nothing done)

// The driver registered now: its DLL's path (cap: wchar_t); false - no entry
bool VPadDriverGet(wchar_t* dll, int cap);
// The entry written (both usages) for this DLL; NULL - removed
bool VPadDriverSet(const wchar_t* dll);

#endif

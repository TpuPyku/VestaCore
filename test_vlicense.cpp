// test_vlicense.cpp - vlicense.cpp on the PC: the unit's ID text, a license file checked against a test key
// (tools/testdata/license_test_priv.pem - for these tests only; its files made with tools/make_license.py sign).
#include "vlicense.h"
#include "vlicwhy.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "test_mcuring.h"

static int s_checks, s_failed;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static const unsigned char kTestPub[65] = {   // the test key's public half (make_license.py keygen)
    0x04, 0x56, 0x87, 0xCE, 0x21, 0xCB, 0x7B, 0x24, 0xBD, 0x50, 0x50, 0x20, 0x69,
    0x12, 0x91, 0x5B, 0x2A, 0x7B, 0xD6, 0x9C, 0xEA, 0x26, 0x0C, 0x51, 0x62, 0x01,
    0x3C, 0xAD, 0x6B, 0x5C, 0xED, 0xF2, 0x3A, 0xE1, 0x3E, 0x04, 0x64, 0xBC, 0xCA,
    0xCA, 0xF1, 0x39, 0xF0, 0xEA, 0x9F, 0x4F, 0x32, 0x95, 0xA8, 0x91, 0x85, 0x5D,
    0x01, 0x2B, 0x98, 0x1D, 0x29, 0xC5, 0x5E, 0x81, 0x68, 0x09, 0x50, 0x54, 0x16,
};
static const char kFile[] = "VestaHome support license\nid=VH-ABCDE-FGH12\n"
                            "sig=cRR+aQwqOWLY9NnbjMqsu1+aRGUN5L9GN4wxgLUbqRVNB3ATWeJCz5e2O+aEMQMNyzwEigaAHTRaZQGqraj8ig==\n";

static bool Verify(const char* text, const wchar_t* id)
{
    return LicenseVerify(text, (int)strlen(text), id, kTestPub, sizeof(kTestPub));
}

static void TestId()
{
    unsigned char hw[21];
    for (int i = 0; i < 21; i++)
        hw[i] = (unsigned char)i;
    wchar_t id[LICENSE_ID_LEN];
    LicenseIdText(hw, 21, id);
    Check(!wcscmp(id, L"VH-EPQEK-Q69ZF"), "the ID: SHA-256 of the unit's bytes, 50 bits in 10 letters (as make_license.py id)");
    hw[20] ^= 1;
    wchar_t other[LICENSE_ID_LEN];
    LicenseIdText(hw, 21, other);
    Check(wcscmp(id, other) != 0, "another unit - another ID");
}

static void TestFile()
{
    Check(Verify(kFile, L"VH-ABCDE-FGH12"), "the author's file for this ID: valid");
    Check(!Verify(kFile, L"VH-ABCDE-FGH13"), "the same file on another unit: not valid");
    char crlf[300] = "VestaHome support license\r\nid=VH-ABCDE-FGH12\r\nsig=cRR+aQwqOWLY9NnbjMqsu1+aRGUN5L9GN4wxgLUbqRVNB3ATW"
                     "eJCz5e2O+aEMQMNyzwEigaAHTRaZQGqraj8ig==\r\n";
    Check(Verify(crlf, L"VH-ABCDE-FGH12"), "saved by Notepad (CRLF): still valid");
    char bad[300];
    strcpy(bad, kFile);
    char* s = strstr(bad, "sig=") + 10;
    *s = *s == 'A' ? 'B' : 'A';
    Check(!Verify(bad, L"VH-ABCDE-FGH12"), "a signature's letter changed: not valid");
    strcpy(bad, kFile);
    memcpy(strstr(bad, "id=") + 3, "VH-ABCDE-FGH13", 14);
    Check(!Verify(bad, L"VH-ABCDE-FGH13"), "the ID in the file changed to this unit's: the signature does not match");
    Check(!Verify("VestaHome support license\nid=VH-ABCDE-FGH12\n", L"VH-ABCDE-FGH12"), "no signature: not valid");
    Check(!Verify("sig=cRR+aQ==\nid=VH-ABCDE-FGH12\n", L"VH-ABCDE-FGH12"), "a short signature: not valid");
    Check(!Verify("", L"VH-ABCDE-FGH12") && !Verify("junk", L"VH-ABCDE-FGH12"), "empty, junk: not valid");
    Check(!LicenseValid(kFile, (int)strlen(kFile), L"VH-ABCDE-FGH12"), "the test key's file under the real key: not valid");
    // (the mutator's survivors: the id on the first line; a signature with '0', '/' and '+' - each letter decoded)
    Check(Verify("id=VH-0Z9Y8-X7W6V\nsig=epTtf7hbvNb913Byulc7DIURy7HEbHhFEJJ9u96UwhJPjLeRfme/IGunPuO0eo3xdc3cXK2/HuhMT+Tm"
                 "Cyb23g==", L"VH-0Z9Y8-X7W6V"), "no title line, the id first, no line end at the close: valid");
    Check(!LicenseVerify(kFile, 40, L"VH-ABCDE-FGH12", kTestPub, sizeof(kTestPub)),
          "only the given length read (the signature cut off): not valid");
}

static int Level(const char* text)
{
    return LicenseVerify(text, (int)strlen(text), L"VH-ABCDE-FGH12", kTestPub, sizeof(kTestPub));
}

static void TestLevels()   // a subscriber (1) or a co-author (2), the level signed with the ID (2026-11-18)
{
    static const char kCoauthor[] = "VestaHome support license\nid=VH-ABCDE-FGH12\nlevel=2\n"
        "sig=D1XfibHg2sYVLgSI1i+FcZWZLbJLLLQvX3crMy1fwzMAjb7XCjNkziYd4DlSFFqgEtL4iamB+7GcVvGGL45OcA==\n";
    Check(Level(kFile) == LICENSE_SUPPORTER, "a key without a level (all made before levels): a subscriber");
    Check(Level(kCoauthor) == LICENSE_COAUTHOR, "a co-author's key: level 2");
    char t[300];
    strcpy(t, kCoauthor);
    *strstr(t, "level=2") = '\0';
    strcat(t, strstr(kCoauthor, "sig="));
    Check(Level(t) == LICENSE_NONE, "the level line taken out of a co-author's key: not valid");
    strcpy(t, kCoauthor);
    strstr(t, "level=2")[6] = '1';
    Check(Level(t) == LICENSE_NONE, "level=2 turned into 1: not valid");
    strcpy(t, kFile);
    *strstr(t, "sig=") = '\0';
    strcat(t, "level=2\n");
    strcat(t, strstr(kFile, "sig="));
    Check(Level(t) == LICENSE_NONE, "level=2 added to a subscriber's key: not valid");
    strcpy(t, kCoauthor);
    strstr(t, "level=2")[6] = 'x';
    Check(Level(t) == LICENSE_NONE, "a level not a digit: not valid");
    strcpy(t, kCoauthor);
    strcpy(strstr(t, "level=2"), "level=22\n");
    strcat(t, strstr(kCoauthor, "sig="));
    Check(Level(t) == LICENSE_NONE, "a level of two digits: not valid");
    strcpy(t, kFile);
    *strstr(t, "sig=") = '\0';
    strcat(t, "level=1\n");
    strcat(t, strstr(kFile, "sig="));
    Check(Level(t) == LICENSE_SUPPORTER, "level=1 written out in a subscriber's key: still a subscriber");
    strcpy(t, kCoauthor);
    strstr(t, "level=2")[6] = '3';
    Check(Level(t) == LICENSE_NONE, "an unknown level: not valid");
}

static void TestUnit()   // (the PC: the system volume's serial number; the unit: its HAL device id, else MACs)
{
    unsigned char a[64], b[64];
    int source = -1;
    int n = LicenseUnitBytes(a, sizeof(a), &source);
    Check(n == 4 && source == LICENSE_SRC_PC && LicenseUnitBytes(b, sizeof(b), NULL) == 4 && !memcmp(a, b, 4),
          "the unit's bytes: the same each time, their source told");
    wchar_t id[LICENSE_ID_LEN], same[LICENSE_ID_LEN];
    LicenseIdText(a, n, same);
    LicenseUnitId(id);
    Check(!wcscmp(id, same) && !wcsncmp(id, L"VH-", 3), "this unit's ID: the text of its bytes");
}

static void TestMachineParts()   // the MCU's three messages -> the text "Details" shows
{
    LicenseMachine m;
    memset(&m, 0, sizeof(m));
    wchar_t t[64];
    Check(!LicenseMachineText(&m, t, 64) && !wcscmp(t, L"\x2014"), "parts: none - a dash");
    static const unsigned char a[5] = { 0, 0x41, 0x80, 0x05, 0x14 }, b[5] = { 0, 0x20, 0x18, 0x06, 0x24 };
    LicenseMachineTake(&m, 0x4118, a, 5);
    Check(!LicenseMachineText(&m, t, 64) && !wcscmp(t, L"41800514  "), "parts: the model only - not whole");
    LicenseMachineTake(&m, 0x4111, b, 5);
    static const unsigned char c[14] = { 0, ' ', ' ', '0', '9', '3', 1, '5', '1', ' ', 'x', 'y', 'z', 'w' };
    LicenseMachineTake(&m, 0x4112, c, 14);
    Check(LicenseMachineText(&m, t, 64) && !wcscmp(t, L"41800514 180624 093 51 xy"),
          "parts: whole; the number's spaces in front dropped, a control character a space, 11 characters at most");
    LicenseMachineTake(&m, 0x4112, c, 2);
    LicenseMachineTake(&m, 0x4118, a, 4);
    LicenseMachineTake(&m, 0x4111, b, 4);
    LicenseMachineTake(&m, 0x4105, a, 5);
    Check(LicenseMachineText(&m, t, 64) && !wcscmp(t, L"41800514 180624 093 51 xy"), "parts: short or other - unchanged");
    static const unsigned char d[4] = { 0, '7', ' ', ' ' };
    LicenseMachineTake(&m, 0x4112, d, 4);
    Check(LicenseMachineText(&m, t, 64) && !wcscmp(t, L"41800514 180624 7"), "parts: the spaces after dropped");
    Check(LicenseMachineText(&m, t, 9) && !wcscmp(t, L"41800514"), "parts: cut to the room");
    static const unsigned char e[3] = { 0, '5', '6' }, f[4] = { 0, ' ', ' ', ' ' }, g[4] = { 0, 0x7E, 0x7F, '1' };
    LicenseMachineTake(&m, 0x4112, e, 3);
    Check(LicenseMachineText(&m, t, 64) && !wcscmp(t, L"41800514 180624 56"), "parts: a number of two characters");
    LicenseMachineTake(&m, 0x4112, f, 4);
    Check(!LicenseMachineText(&m, t, 64), "parts: a number of spaces only - not whole");
    LicenseMachineTake(&m, 0x4112, g, 4);
    Check(LicenseMachineText(&m, t, 64) && !wcscmp(t, L"41800514 180624 ~ 1"), "parts: ~ kept, DEL a space");
    LicenseMachine q;
    memset(&q, 0, sizeof(q));
    LicenseMachineTake(&q, 0x4118, a, 5);
    LicenseMachineTake(&q, 0x4111, b, 5);
    Check(!LicenseMachineText(&q, t, 64), "parts: no number - not whole");
    memset(&q, 0, sizeof(q));
    LicenseMachineTake(&q, 0x4118, a, 5);
    LicenseMachineTake(&q, 0x4112, e, 3);
    Check(!LicenseMachineText(&q, t, 64), "parts: no date - not whole");
}

// The machine ID read from the ring (a test ring of its own name): kept once whole, never changed after.
static void TestMachineRing(const unsigned char* a, int n1, const wchar_t* id1)
{
    unsigned char b[LICENSE_UNIT_MAX];
    wchar_t got[64], id[LICENSE_ID_LEN];
    int source = -1;
    LicenseMachineRing(L"VestaMCUtest1");
    Check(!LicenseMachineRead(got, 64) && !got[0], "ring: none - no machine ID");
    int n = LicenseUnitBytes(b, sizeof(b), &source);
    Check(source == LICENSE_SRC_PC && n == 4, "no machine ID on the PC: the volume's serial number");
    Check(LicenseLegacyBytes(b + 8, sizeof(b) - 8) == 4 && !memcmp(b, b + 8, 4), "the old bytes: on the PC the same");
    McuShm* r = TestRing(L"VestaMCUtest1");
    Check(!LicenseMachineRead(got, 64), "ring: empty - none");
    static const unsigned char x[5] = { 0, 0x41, 0x80, 0x05, 0x14 };
    TestPost(r, 0x4118, x, 5);
    Check(!LicenseMachineRead(got, 64), "ring: a part only - none");
    TestMachinePost(r, "093151");
    Check(LicenseMachineRead(got, 64) && !wcscmp(got, L"41800514 180624 093151"), "ring: the machine ID");
    n = LicenseUnitBytes(b, sizeof(b), &source);
    Check(source == LICENSE_SRC_MCU && n == n1 && !memcmp(a, b, n), "the unit's bytes: the machine ID's");
    LicenseUnitId(id);
    Check(!wcscmp(id, id1), "the unit's ID: of the machine ID");
    TestMachinePost(r, "149000");
    Check(LicenseMachineRead(got, 64) && !wcscmp(got, L"41800514 180624 093151"),
          "ring: another written after - the kept one stays");
    LicenseMachineRing(L"VestaMCUtest2");   // forgotten; a ring with two answers: the latest
    McuShm* r2 = TestRing(L"VestaMCUtest2");
    TestMachinePost(r2, "111111");
    TestMachinePost(r2, "222222");
    Check(LicenseMachineRead(got, 64) && !wcscmp(got, L"41800514 180624 222222"), "ring: the latest answer");
    LicenseMachineRing(L"VestaMCUtest3");
    McuShm* r3 = TestRing(L"VestaMCUtest3");
    r3->magic = 0;
    TestMachinePost(r3, "333333");
    Check(!LicenseMachineRead(got, 64), "ring: not the proxy's (no magic) - none");
    r3->magic = MCU_SHM_MAGIC;
    TestMachinePost(r3, "444444");
    Check(LicenseMachineRead(got, 64) && !wcscmp(got, L"41800514 180624 444444"), "ring: the proxy's again - the latest answer");
    LicenseMachineRing(NULL);
}

// The unit's machine ID from the MCU (2026-11-25: the HAL's device id is the same on every unit): read from the MCU
// proxy's ring, the ID made of it; the HAL's bytes only as the old key of the passwords.
static void TestMachine()
{
    unsigned char a[LICENSE_UNIT_MAX], b[LICENSE_UNIT_MAX];
    Check(LicenseMachineBytes(L"41800514 180624 093151", a, sizeof(a)) > 0, "a machine ID: its bytes");
    Check(!LicenseMachineBytes(L"", a, sizeof(a)) && !LicenseMachineBytes(NULL, a, sizeof(a)),
          "no machine ID: no bytes");
    Check(!LicenseMachineBytes(L"4180\x01", a, sizeof(a)), "a control character: not a machine ID");
    Check(!LicenseMachineBytes(L"41800514 180624 093151 41800514 180624 093151 41800514", a, sizeof(a)),
          "longer than 48: not a machine ID");
    Check(LicenseMachineBytes(L"4180", a, 8) == 8 && !memcmp(a, "MCU14180", 8), "a machine ID: \"MCU1\" and its text");
    Check(!LicenseMachineBytes(L"4180", a, 7), "a machine ID: no room - none");
    Check(LicenseMachineBytes(L"123456789012345678901234567890123456789012345678", a, sizeof(a)) == 52,
          "a machine ID of 48: the longest");
    Check(LicenseMachineBytes(L" ~", a, sizeof(a)) == 6 && !LicenseMachineBytes(L"\x7F", a, sizeof(a)),
          "a machine ID: from the space to the tilde");
    int n1 = LicenseMachineBytes(L"41800514 180624 093151", a, sizeof(a));
    int n2 = LicenseMachineBytes(L"41800514 180624 149000", b, sizeof(b));
    wchar_t id1[LICENSE_ID_LEN], id2[LICENSE_ID_LEN];
    LicenseIdText(a, n1, id1);
    LicenseIdText(b, n2, id2);
    Check(wcscmp(id1, id2) != 0, "two units' machine IDs: two IDs");

    Check(!Verify(kFile, L""), "an unknown ID (\"\"): no file fits");
    TestMachineParts();
    TestMachineRing(a, n1, id1);
}

static void TestPath()   // a license file read from its path (VestaHome's folder; VestaAuto reads it itself)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    _snwprintf(path, MAX_PATH, L"%svlicense_test.key", dir);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put;
    WriteFile(f, kFile, (DWORD)strlen(kFile), &put, NULL);
    CloseHandle(f);
    bool found = false;
    Check(LicenseFileVerify(path, L"VH-ABCDE-FGH12", kTestPub, sizeof(kTestPub), &found) && found,
          "the file at its path: found, valid");
    found = true;
    Check(!LicenseFileVerify(path, L"VH-ABCDE-FGH13", kTestPub, sizeof(kTestPub), &found) && found,
          "found, another unit's: not valid");
    Check(!LicenseFileValid(path, L"VH-ABCDE-FGH12", &found) && found, "the real key: the test file not valid");
    DeleteFileW(path);
    found = true;
    Check(!LicenseFileVerify(path, L"VH-ABCDE-FGH12", kTestPub, sizeof(kTestPub), &found) && !found,
          "no file: not valid, not found");
    Check(!LicenseFileValid(path, L"VH-ABCDE-FGH12", NULL), "no file, no `found` asked: not valid");
}

// The key bot's licenses (VestaKeyBot 2026-12-09: signed on the author's home server with its own key, kLicenseBotPub;
// these two signed there for the made-up ID): valid licenses, never the author's signature (the installer's, vupdate)
static const char kBot2[] = "VestaHome support license\nid=VH-ABCDE-FGH12\nlevel=2\n"
                            "sig=tVfMCSI2ESeg8UQBKQuJepT3dS3hxw7f5FoSx5PuTk0LJ8K/mabWNwUrCMMoPhSTnH2URRxl4OfEdMcbtDr1Yw==\n";
static const char kBot1[] = "VestaHome support license\nid=VH-ABCDE-FGH12\n"
                            "sig=niIkeaasw1BBpKun+JRyzy69wsBo21CwEHRe5LPxHQK58hcjIprZfMHNPWAQRA+JaF/Twcx2aYLY/bJ38fS9gw==\n";

static void TestBotKey()
{
    Check(LicenseValid(kBot2, (int)strlen(kBot2), L"VH-ABCDE-FGH12") == LICENSE_COAUTHOR, "the bot's co-author key: valid");
    Check(LicenseValid(kBot1, (int)strlen(kBot1), L"VH-ABCDE-FGH12") == LICENSE_SUPPORTER, "the bot's subscriber key: valid");
    Check(!LicenseValid(kBot2, (int)strlen(kBot2), L"VH-ABCDE-FGH13"), "the bot's key on another unit: not valid");
    Check(!Level(kBot2), "the bot's key under another key (the test one): not valid");
    const char* sig = strstr(kBot2, "sig=") + 4;
    Check(!LicenseSigned(sig, 88, "VestaHome support 2|VH-ABCDE-FGH12", 34, NULL, 0),
          "the author's signature (NULL - the installer's, the update's): the bot's key never taken");
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    _snwprintf(path, MAX_PATH, L"%svlicense_bot.key", dir);
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put;
    WriteFile(f, kBot2, (DWORD)strlen(kBot2), &put, NULL);
    CloseHandle(f);
    bool found = false;
    Check(LicenseFileValid(path, L"VH-ABCDE-FGH12", &found) == LICENSE_COAUTHOR && found, "the bot's key file: valid");
    Check(!LicenseFileValid(path, L"VH-ABCDE-FGH13", &found) && found, "the bot's key file, another unit: not valid");
    DeleteFileW(path);
}

static void PutKey(const wchar_t* path, const char* text)
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD put;
    WriteFile(f, text, (DWORD)strlen(text), &put, NULL);
    CloseHandle(f);
}

static void TestBestLevel()   // the highest of the key files looked at
{
    wchar_t dir[MAX_PATH], a[MAX_PATH], b[MAX_PATH];
    GetTempPathW(MAX_PATH, dir);
    _snwprintf(a, MAX_PATH, L"%svlicense_a.key", dir);
    _snwprintf(b, MAX_PATH, L"%svlicense_b.key", dir);
    const wchar_t* two[2] = { a, b };
    const wchar_t* id = L"VH-ABCDE-FGH12";
    bool found = true;
    Check(LicenseBestLevel(two, 2, id, &found) == LICENSE_NONE && !found, "no key in any folder: nothing, not found");
    PutKey(b, kBot2);
    Check(LicenseBestLevel(two, 2, id, &found) == LICENSE_COAUTHOR && found, "the key in the second folder only: taken");
    Check(LicenseBestLevel(two, 1, id, &found) == LICENSE_NONE && !found, "only the folders given are looked in");
    PutKey(a, kBot1);
    Check(LicenseBestLevel(two, 2, id, NULL) == LICENSE_COAUTHOR, "a subscriber's and a co-author's: the higher");
    Check(LicenseBestLevel(two, 1, id, &found) == LICENSE_SUPPORTER && found, "the subscriber's alone");
    Check(LicenseBestLevel(two, 2, L"VH-ABCDE-FGH13", &found) == LICENSE_NONE && found, "another unit's: found, not valid");
    DeleteFileW(a);
    DeleteFileW(b);
}

static void TestUnitLevel()   // this unit's level: the keys in VestaHome's folder and beside the program
{
    wchar_t id[LICENSE_ID_LEN], same[LICENSE_ID_LEN];
    LicenseUnitId(same);
    Check(LicenseUnitLevel(id) == LICENSE_NONE, "no key beside the test program: nothing");
    bool found = true;
    Check(LicenseUnitLevel(id, &found) == LICENSE_NONE && !found, "no key: told not found");
    Check(!wcscmp(id, same), "the unit's ID given back with the level");
    wchar_t path[MAX_PATH];
    LicenseKeyBeside(L"\\ResidentFlash\\VHContent\\VHPlugins\\VestaAuto\\VestaAuto.exe", path);
    Check(!wcscmp(path, L"\\ResidentFlash\\VHContent\\VHPlugins\\VestaAuto\\VestaLicense.key"),
          "the key beside a program: its folder");
    LicenseKeyBeside(L"VestaAuto.exe", path);
    Check(!wcscmp(path, L"VestaLicense.key"), "a program with no folder: the key's name alone");
}

static void TestShowAnew()   // an add-on's screen declared again (the user 2026-12-07: the ID came, the screen kept "ещё не известен")
{
    Check(LicenseShowAnew(LICENSE_NONE, LICENSE_COAUTHOR, L"", L"VH-ABCDE-FGH12"), "unlocked: anew");
    Check(LicenseShowAnew(LICENSE_COAUTHOR, LICENSE_NONE, L"VH-ABCDE-FGH12", L"VH-ABCDE-FGH12"), "locked: anew");
    Check(LicenseShowAnew(LICENSE_NONE, LICENSE_NONE, L"", L"VH-ABCDE-FGH12"), "no key, the ID came: anew (shown)");
    Check(LicenseShowAnew(LICENSE_SUPPORTER, LICENSE_SUPPORTER, L"", L"VH-ABCDE-FGH12"),
          "a lower key, the ID came: anew");
    Check(!LicenseShowAnew(LICENSE_NONE, LICENSE_NONE, L"VH-ABCDE-FGH12", L"VH-ABCDE-FGH12"), "nothing changed: not");
    Check(!LicenseShowAnew(LICENSE_NONE, LICENSE_NONE, L"", L""), "no ID still: not");
}

static void TestWhy()   // the reason shown: each case its own words
{
    const LicenseWhy none = LicenseWhyNot(LICENSE_NONE, LICENSE_COAUTHOR, true, false);
    const LicenseWhy id = LicenseWhyNot(LICENSE_NONE, LICENSE_COAUTHOR, false, false);
    const LicenseWhy low = LicenseWhyNot(LICENSE_SUPPORTER, LICENSE_COAUTHOR, true, true);
    const LicenseWhy other = LicenseWhyNot(LICENSE_NONE, LICENSE_COAUTHOR, true, true);
    Check(!LicenseWhyNot(LICENSE_COAUTHOR, LICENSE_COAUTHOR, true, true).what[0], "why: the key does - nothing said");
    Check(!LicenseWhyNot(LICENSE_SUPPORTER, LICENSE_SUPPORTER, true, true).what[0], "why: a subscriber's is enough");
    Check(wcsstr(none.todo, L"\\ResidentFlash\\VestaHome") != NULL, "why: no file - where to put it");
    Check(LicenseWhyNot(LICENSE_NONE, LICENSE_COAUTHOR, false, true).what == id.what, "why: no ID yet - said first");
    Check(wcscmp(none.what, id.what) && wcscmp(low.what, other.what) && wcscmp(none.what, other.what),
          "why: a missing file, a lower key, another unit's - told apart");
}

int main()
{
    LicenseMachineRing(L"VestaMCUtest0");   // (never the running VestaHomePC's demo ring)
    TestShowAnew();
    TestWhy();
    TestMachine();
    TestId();
    TestFile();
    TestLevels();
    TestUnit();
    TestPath();
    TestBotKey();
    TestBestLevel();
    TestUnitLevel();
    printf("test_vlicense: %d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

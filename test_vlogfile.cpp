// test_vlogfile.cpp - a log per boot (vlogfile.cpp) on the PC: the names, the boot's number, the date's rename, the
// last 30 kept (test_vlogfile.bat).
#include <stdio.h>
#include <string.h>
#include "vlogfile.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

static SYSTEMTIME Day(int y, int m, int d)
{
    SYSTEMTIME t;
    memset(&t, 0, sizeof(t));
    t.wYear = (WORD)y;
    t.wMonth = (WORD)m;
    t.wDay = (WORD)d;
    return t;
}

// ---- the boot's step over a made-up registry and boot.txt
struct Fake {
    bool     regHas;
    DWORD    reg;
    unsigned file, scan, put;
    int      puts;
};
static bool FakeRegGet(void* c, DWORD* v)
{
    Fake* f = (Fake*)c;
    *v = f->reg;
    return f->regHas;
}
static void FakeRegSet(void* c, DWORD v)
{
    Fake* f = (Fake*)c;
    f->regHas = true;
    f->reg = v;
}
static unsigned FakeFileGet(void* c)
{
    return ((Fake*)c)->file;
}
static void FakeFilePut(void* c, unsigned v)
{
    Fake* f = (Fake*)c;
    f->put = v;
    f->puts++;
}
static unsigned FakeScan(void* c)
{
    return ((Fake*)c)->scan;
}

static unsigned Step(Fake* f)
{
    VLogBootIo io = { f, FakeRegGet, FakeRegSet, FakeFileGet, FakeFilePut, FakeScan };
    return VLogBootStep(&io);
}

static void TestPure()
{
    SYSTEMTIME a = Day(2005, 1, 1), b = Day(2024, 12, 31), c = Day(2025, 1, 1);
    Check(!VLogDayKnown(&a) && !VLogDayKnown(&b) && VLogDayKnown(&c), "day: known from 2025 (the unit boots at 2005)");

    wchar_t s[MAX_PATH];
    VLogStem(s, L"VestaHome", 42, NULL);
    Check(!wcscmp(s, L"VestaHome_0042"), "stem: 4 digits");
    SYSTEMTIME d = Day(2026, 3, 7);
    VLogStem(s, L"VestaHome", 12345, &d);
    Check(!wcscmp(s, L"VestaHome_12345_2026-03-07"), "stem: more digits, the date");

    VLogName n;
    Check(VLogParse(L"VestaHome_0042.log", L"VestaHome", &n) && n.boot == 42 && n.stem == 14 && !n.dated,
          "parse: undated");
    Check(VLogParse(L"VestaHome_0042_2026-12-02.old.log", L"VestaHome", &n) && n.boot == 42 && n.stem == 25 && n.dated,
          "parse: dated, old");
    Check(VLogParse(L"vestahome_10001.OLD.LOG", L"VestaHome", &n) && n.boot == 10001 && n.stem == 15,
          "parse: case does not matter (CE's files)");
    Check(VLogParse(L"BTProxy_0007_2026-12-02.log", NULL, &n) && n.boot == 7, "parse: any program");
    Check(!VLogParse(L"VestaHome.log", L"VestaHome", &n), "parse: the old-style name - not one");
    Check(!VLogParse(L"VestaHome.old.log", NULL, &n), "parse: the old-style name, any - not one");
    Check(!VLogParse(L"VestaHomeInstall_0042.log", L"VestaHome", &n), "parse: another program with the same start");
    Check(!VLogParse(L"VestaHome_042.log", L"VestaHome", &n), "parse: under 4 digits");
    Check(!VLogParse(L"VestaHome_0042.txt", L"VestaHome", &n), "parse: not .log");
    Check(!VLogParse(L"VestaHome_0042.log.bak", L"VestaHome", &n), "parse: more after .log");
    Check(!VLogParse(L"VestaHome_0042_2026-12.log", L"VestaHome", &n), "parse: a short date");
    Check(!VLogParse(L"VestaHome_0042_2026x12-02.log", L"VestaHome", &n), "parse: a wrong date");
    Check(!VLogParse(L"VestaHome_0042x.log", L"VestaHome", &n), "parse: something after the number");
    Check(!VLogParse(L"_0042.log", NULL, &n), "parse: no program's name");
    Check(!VLogParse(L"a01234.log", NULL, &n), "parse: no '_' at all");
    Check(!VLogParse(L"VestaHomX_0042.log", L"VestaHome", &n), "parse: another program of the same length");
    Check(!VLogParse(L"VestaHome_0042x2026-12-02.log", L"VestaHome", &n), "parse: the date without its '_'");
    Check(VLogParse(L"VestaHome_0042_2029-09-19.log", L"VestaHome", &n) && n.dated, "parse: a date with nines");
    Check(!VLogParse(L"VestaHome_0042_2026-1a-02.log", L"VestaHome", &n), "parse: a letter in the date");
    Check(!VLogParse(L"can.log", NULL, &n) && !VLogParse(L"boot.txt", NULL, &n), "parse: the records, the counter");

    unsigned none[1] = { 0 };
    Check(VLogKeepFrom(none, 0, 30) == 0, "keep: nothing - nothing goes");
    unsigned few[3] = { 5, 3, 9 };
    Check(VLogKeepFrom(few, 3, 30) == 0, "keep: under 30 - all kept");
    unsigned many[8] = { 1, 7, 3, 3, 9, 7, 2, 8 };   // distinct 1 2 3 7 8 9
    Check(VLogKeepFrom(many, 8, 3) == 7, "keep: 3 boots - from 7 (repeats are one boot: the log and its .old)");
    Check(VLogKeepFrom(many, 8, 6) == 0, "keep: exactly as many - all kept");
    Check(VLogKeepFrom(many, 8, 5) == 2, "keep: one too many - the lowest goes");
}

static void TestStep()
{
    Fake f;
    memset(&f, 0, sizeof(f));
    f.file = 41;
    f.scan = 35;
    Check(Step(&f) == 42 && f.put == 42 && f.puts == 1 && f.regHas && f.reg == 42,
          "boot: the first program - boot.txt + 1, written back, into the registry");
    f.file = 42;
    f.scan = 42;
    Check(Step(&f) == 42 && f.puts == 1, "boot: the others - the registry's, boot.txt not touched");
    f.file = 56;
    f.scan = 57;
    Check(Step(&f) == 58 && f.put == 58 && f.puts == 2 && f.reg == 58,
          "boot: the registry's behind this folder (counted on other media, the card put in later; vhcan21 17.12: 0050 "
          "after 0057, an old log appended to) - past the folder's, into both");
    f.file = 58;
    f.scan = 58;
    Check(Step(&f) == 58 && f.puts == 2, "boot: then the same folder - the new one kept");
    f.file = 3;
    f.scan = 0;
    Check(Step(&f) == 58 && f.puts == 2, "boot: a folder behind the registry - the registry's");
    memset(&f, 0, sizeof(f));
    f.scan = 60;
    f.file = 12;
    Check(Step(&f) == 61 && f.put == 61, "boot: boot.txt behind the logs (lost, the card cleaned) - past the logs");
    memset(&f, 0, sizeof(f));
    Check(Step(&f) == 1 && f.put == 1, "boot: nothing anywhere - 1");
    memset(&f, 0, sizeof(f));
    f.regHas = true;
    f.file = 5;
    Check(Step(&f) == 6 && f.put == 6, "boot: the registry's value 0 - not one, stepped");
    memset(&f, 0, sizeof(f));
    f.reg = 7;
    f.file = 5;
    Check(Step(&f) == 6 && f.reg == 6, "boot: no registry value (whatever its buffer has) - stepped");
}

// ---- the files (a folder in %TEMP%)

static wchar_t s_dir[MAX_PATH];

static void Put(const wchar_t* name, const char* text)
{
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s%s", s_dir, name);
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD w;
    WriteFile(h, text, (DWORD)strlen(text), &w, NULL);
    CloseHandle(h);
}

static const wchar_t* In(const wchar_t* name)   // the test folder's file (one at a time)
{
    static wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s%s", s_dir, name);
    return p;
}

static bool Has(const wchar_t* name)
{
    return GetFileAttributesW(In(name)) != 0xFFFFFFFF;
}

static bool Is(const wchar_t* path, const wchar_t* name)
{
    return !wcscmp(path, In(name));
}

static void Clean()
{
    wchar_t pat[MAX_PATH], p[MAX_PATH];
    _snwprintf(pat, MAX_PATH, L"%s*", s_dir);
    WIN32_FIND_DATAW fd;
    HANDLE ff = FindFirstFileW(pat, &fd);
    if (ff != INVALID_HANDLE_VALUE) {
        do {
            _snwprintf(p, MAX_PATH, L"%s%s", s_dir, fd.cFileName);
            SetFileAttributesW(p, FILE_ATTRIBUTE_NORMAL);   // (a read-only one too)
            DeleteFileW(p);
        } while (FindNextFileW(ff, &fd));
        FindClose(ff);
    }
}

static long FileSize(const wchar_t* name)
{
    wchar_t p[MAX_PATH];
    _snwprintf(p, MAX_PATH, L"%s%s", s_dir, name);
    WIN32_FILE_ATTRIBUTE_DATA a;
    return GetFileAttributesExW(p, GetFileExInfoStandard, &a) ? (long)a.nFileSizeLow : -1;
}

static void TestLine()
{
    SYSTEMTIME t = Day(2026, 12, 8);
    t.wHour = 9;
    t.wMinute = 5;
    t.wSecond = 7;
    char out[64];
    int n = VLogLineText(out, sizeof(out), &t, L"obd: \x0442\x0435\x0441\x0442");
    Check(n == (int)strlen(out) && !strcmp(out, "08.12 09:05:07 obd: \xd1\x82\xd0\xb5\xd1\x81\xd1\x82\r\n"),
          "line: the day, the time, the text in UTF-8, CR LF");
    n = VLogLineText(out, 24, &t, L"abcdefghijklmnop");
    Check(n == 23 && !strcmp(out, "08.12 09:05:07 abcdef\r\n"), "line: cut to its room (the NUL too), still ended by CR LF");
    n = VLogLineText(out, 24, &t, L"abcde\x0442");
    Check(n == 22 && !strcmp(out, "08.12 09:05:07 abcde\r\n"), "line: never a letter cut in half");
    Check(VLogLineText(out, 17, &t, L"x") == 0 && !out[0], "line: no room for the time - nothing");
    Check(VLogLineText(out, 18, &t, L"x") == 17 && !strcmp(out, "08.12 09:05:07 \r\n"), "line: room for the time only - no text");
    n = VLogLineText(out, sizeof(out), &t, L"\x007f\x0080\x07ff\x0800\x2192\xffff");
    Check(n == 15 + 1 + 2 + 2 + 3 + 3 + 3 + 2 &&
          !memcmp(out + 15, "\x7f\xc2\x80\xdf\xbf\xe0\xa0\x80\xe2\x86\x92\xef\xbf\xbf\r\n", 16),
          "line: UTF-8 at the edges of its 1, 2, 3 bytes");
}

static void TestAppend()
{
    Clean();
    wchar_t path[MAX_PATH];
    Check(VLogAppend(s_dir, L"App", L"one", 1000) && VLogAppend(s_dir, L"App", L"two", 1000) &&
          VLogPath(s_dir, L"App", path) && wcsstr(path, L"App_") != NULL,
          "append: lines into the program's log of this boot");
    const wchar_t* name = wcsrchr(path, L'\\') + 1;
    Check(FileSize(name) == 2 * (15 + 3 + 2), "append: both lines there");
    wchar_t old[MAX_PATH];
    wcscpy(old, name);
    wcscpy(old + wcslen(old) - 4, L".old.log");
    Check(VLogAppend(s_dir, L"App", L"three", 43) && FileSize(name) == 15 + 5 + 2 && FileSize(old) == 40,
          "append: past its cap - the file to .old.log, begun again");
    Check(VLogAppend(s_dir, L"App", L"four", 43) && FileSize(name) == 15 + 5 + 2 + 15 + 4 + 2 && FileSize(old) == 40,
          "append: exactly at the cap - appended");
    Check(!VLogAppend(L"", L"App", L"x", 1000), "append: no folder - no log");
}

static void TestFiles()
{
    wchar_t tmp[MAX_PATH], path[MAX_PATH], nodir[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    _snwprintf(s_dir, MAX_PATH, L"%svlogfile_test\\", tmp);
    CreateDirectoryW(s_dir, NULL);
    Clean();
    Put(L"boot.txt", "309");   // (the digits' edges: 0 and 9)
    for (int i = 1; i <= 35; i++) {
        wchar_t nm[32];
        _snwprintf(nm, 32, L"Prog_%04d.log", i);
        Put(nm, "x");
    }
    Put(L"Prog_0006.old.log", "x");
    Put(L"Prog_0010.old.log", "x");
    Put(L"Other_0001.log", "x");
    Put(L"Prog.log", "x");
    Put(L"ProgX_0001.log", "x");

    SYSTEMTIME y2005 = Day(2005, 1, 1), dec2 = Day(2026, 12, 2), dec3 = Day(2026, 12, 3);
    _snwprintf(nodir, MAX_PATH, L"%snone\\", s_dir);
    Check(!VLogPathAt(nodir, L"Prog", path, &y2005), "files: no folder - no log");

    Check(VLogPathAt(s_dir, L"Prog", path, &y2005) && Is(path, L"Prog_0310.log"), "files: the boot's file, undated");
    wchar_t bp[MAX_PATH];
    _snwprintf(bp, MAX_PATH, L"%sboot.txt", s_dir);
    FILE* bt = _wfopen(bp, L"r");
    unsigned saved = 0;
    if (bt) {
        fscanf(bt, "%u", &saved);
        fclose(bt);
    }
    Check(saved == 310 && !(GetFileAttributesW(bp) & FILE_ATTRIBUTE_READONLY), "files: boot.txt stepped, writable");
    Check(!Has(L"Prog_0006.log") && !Has(L"Prog_0006.old.log") && !Has(L"Prog_0001.log") && Has(L"Prog_0007.log") &&
          Has(L"Prog_0035.log") && Has(L"Prog_0010.old.log"),
          "files: beyond the last 30 boots deleted (this one counted), its .old with it");
    Check(Has(L"Other_0001.log") && Has(L"Prog.log") && Has(L"ProgX_0001.log"),
          "files: other programs, the old-style log untouched");

    Put(L"Prog_0310.log", "a");
    Put(L"Prog_0310.old.log", "o");
    Check(VLogPathAt(s_dir, L"Prog", path, &y2005) && Is(path, L"Prog_0310.log"), "files: again - the same file");
    Check(VLogPathAt(s_dir, L"Prog", path, &dec2) && Is(path, L"Prog_0310_2026-12-02.log") &&
          Has(L"Prog_0310_2026-12-02.log") && !Has(L"Prog_0310.log") && Has(L"Prog_0310_2026-12-02.old.log") &&
          !Has(L"Prog_0310.old.log"),
          "files: the clock real - renamed with the date, its .old too");
    Check(VLogPathAt(s_dir, L"Prog", path, &dec3) && Is(path, L"Prog_0310_2026-12-02.log"),
          "files: the next day - the date it became known");
    Check(VLogLatest(s_dir, L"Prog", path) && Is(path, L"Prog_0310_2026-12-02.log"), "latest: the highest boot's");
    Check(!VLogLatest(s_dir, L"Nobody", path), "latest: none");

    // the folder given without the '\'; another program of this process - the same boot; one more process of a
    // program that has dated its log already: its name
    wchar_t bare[MAX_PATH];
    wcscpy(bare, s_dir);
    bare[wcslen(bare) - 1] = 0;
    Check(VLogPathAt(bare, L"Second", path, &dec2) && Is(path, L"Second_0310_2026-12-02.log"),
          "files: another program - the same boot, dated at once; the folder without '\\'");
    Put(L"Third_0310_2026-11-30.log", "t");
    Check(VLogPathAt(s_dir, L"Third", path, &dec2) && Is(path, L"Third_0310_2026-11-30.log"),
          "files: dated by another process - its name taken");
    Put(L"Fourth_0310.log", "f");
    wchar_t fp[MAX_PATH];
    _snwprintf(fp, MAX_PATH, L"%sFourth_0310.log", s_dir);
    HANDLE busy = CreateFileW(fp, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);   // (no sharing: cannot be moved)
    Check(VLogPathAt(s_dir, L"Fourth", path, &dec2) && Is(path, L"Fourth_0310.log"),
          "files: not movable now - the undated one meanwhile");
    CloseHandle(busy);
    Check(VLogPathAt(s_dir, L"Fourth", path, &dec2) && Is(path, L"Fourth_0310_2026-12-02.log") &&
          Has(L"Fourth_0310_2026-12-02.log"),
          "files: movable again - renamed then");
    Check(VLogPathAt(s_dir, L"Sixth", path, &dec2) && Is(path, L"Sixth_0310_2026-12-02.log") &&
          VLogPathAt(s_dir, L"Sixth", path, &dec3) && Is(path, L"Sixth_0310_2026-12-02.log"),
          "files: dated before its first line - the day kept for the next lines too");
    wchar_t longDir[400];
    for (int i = 0; i < 399; i++)
        longDir[i] = L'a';
    longDir[399] = 0;
    Check(!VLogPathAt(L"", L"Prog", path, &dec2) && !VLogPathAt(longDir, L"Prog", path, &dec2),
          "files: no folder's name, a name too long - no log");
    Check(VLogPath(s_dir, L"Fifth", path) && wcsstr(path, L"Fifth_0310_") != NULL,
          "files: VLogPath - the PC's clock (real)");
    TestAppend();
    Clean();
    RemoveDirectoryW(s_dir);
}

int main()
{
    TestPure();
    TestLine();
    TestStep();
    TestFiles();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

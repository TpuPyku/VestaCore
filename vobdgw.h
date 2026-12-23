// vobdgw.h - VestaCore: the OBD2 adapter (ELM327 over Bluetooth) VestaHome holds, lent to another program of ours
// (the user 2026-12-06, VestaTrip: "почему только КАН, должен быть и OBD2"). The adapter has one link, VestaHome's;
// the other program asks its questions through the shared memory VestaOBDGw as the CAN module's frames (vobd.h) and
// gets the answers so: VestaHome, between its own polls, turns the headers on (ATH1), points the adapter at the unit
// (ATSH, ATCRA; the flow control ATFCSH when the unit's answer is not its ID + 8), sends the question's bytes in hex
// and gives each answer line ("7E8 10 14 49 02 ...") back as a module frame. The adapter does the flow control
// itself. One question at a time, one asking program.
#ifndef VOBDGW_H
#define VOBDGW_H

#include <windows.h>

#define VOBDGW_SHM L"VestaOBDGw"

enum { kVObdGwFrames = 40,      // an answer's frames at most (a long code list: 6 + 7 x 39 bytes)
       kVObdGwCmdMax = 5,       // the setup's commands at most
       kVObdGwUpMs = 5000,      // the adapter's beat older than that: not up (VestaHome's poll gone)
       kVObdGwWantMs = 3000 };  // no question and nobody waiting for its answer that long: VestaHome's own poll back

// ---- pure
// One answer line with the headers on: "7E8 03 41 0D 32 AA AA AA AA" (3 hex digits, then 1..8 bytes of 2 digits,
// spaces between) -> the module frame of that ID (the bytes not given 0); false - text ("NO DATA", "SEARCHING...")
bool VObdGwLine(const char* line, unsigned char* f16);
// An answer's lines ('\n' or '\r' between) -> their frames in order (at most maxN); the text lines skipped
int VObdGwAnswer(const char* text, unsigned char (*f)[16], int maxN);
// A question's module frame (an ISO-TP single frame, vobd.h VObdRequest) -> its unit's ID and its bytes in hex
// ("0902"); false - not a single frame
bool VObdGwHex(const unsigned char* q16, int* reqId, char* hex);
// The adapter's commands before a question to reqId answered by ansId: the header, the receive filter, the flow
// control (the adapter's own when ansId is reqId + 8, else sent to reqId); their count. ansId kVObdGwAny: an answer
// from any 0x700..0x7FF (VestaTrip's «Поиск блоков на шине», the user 2026-12-20): the filter 700 with the mask 700
// (ATCF, ATCM: they replace ATCRA's), the adapter's own flow control; the poll's ATAR at the lend's end drops them
enum { kVObdGwAny = 0x700 };
int VObdGwSetup(int reqId, int ansId, char (*cmd)[16]);

// ---- the shared memory (made at the first call of any)
// The asking program: the adapter up (VestaHome connected and polling)
bool VObdGwUp();
// A question (a module frame) and the ID its answer comes from: its number (> 0; 0 - no shared memory)
LONG VObdGwAsk(const unsigned char* q16, int ansId);
// The answer to question n: -1 not yet (or another's; asked for = still wanted), else its frames (at most maxN; 0 - none came: NO DATA)
int VObdGwGot(LONG n, unsigned char (*f)[16], int maxN);
// VestaHome: alive (each turn while connected)
void VObdGwBeat();
// VestaHome: someone asked, or waited for the answer, within kVObdGwWantMs
bool VObdGwWanted();
// VestaHome: the question waiting (its number; 0 none) - its frame and its answer's ID
LONG VObdGwTake(unsigned char* q16, int* ansId);
// VestaHome: the answer to question n (n frames, cut to kVObdGwFrames)
void VObdGwPut(LONG n, const unsigned char (*f)[16], int count);

#endif

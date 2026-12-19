// vobd.h - VestaCore: OBD2 and UDS through the CAN module's COM3 (the user 2026-12-01, VestaTrip: "не забывай про
// данные с OBD2, делай сразу показ ошибок"). The module 1.39 passes a frame of type 0 from the unit to the bus and
// the diagnostics' answers (0x700..0x7FF; 1.37: 0x7E8..0x7EF only) back as 16-byte frames (vcan3.h: the CAN ID in
// bytes 2..5, the data 6..13, the sum 14..15). The requests and answers are ISO-TP (ISO 15765-2): a single frame
// (0N data), or a first frame (1L LL, 6 bytes) answered by a flow control (30 00 00) and consecutive frames
// (2N, 7 bytes). Pure: no ports.
#ifndef VOBD_H
#define VOBD_H

enum { kVObdEngine = 0x7E0, kVObdEngineAns = 0x7E8,   // the engine's ECU (OBD2 and UDS)
       kVObdBody = 0x745, kVObdBodyAns = 0x765,       // the body's unit (UCH/BCM: UDS; seen as 0x765 on the bus)
       // the AMT gearbox's unit (UDS): from a third-party diagnostics project, NOT confirmed by AVTOVAZ's
       // instructions; a car without AMT does not answer
       kVObdAmt = 0x7E1, kVObdAmtAns = 0x7E9,
       kVObdRxMax = 512 };   // (an answer's room: ESP's DID 4BA3 answers 263 bytes, 2026-12-19)

// A frame for the module: 00 00 | ID (32 bits BE) | data[8] | (0x10000 - the first 14 bytes' sum) BE
void VObdFrame(unsigned char* f, int canId, const unsigned char* d8);
// An ISO-TP single frame request (1..7 bytes; the rest padded with 0xAA, as the testers' tools); false - too long
bool VObdRequest(unsigned char* f, int canId, const unsigned char* data, int n);
// The flow control after a first frame: all the rest at once (30 00 00)
void VObdFlow(unsigned char* f, int canId);

// An answer being put together from the frames of one ID
struct VObdRx {
    int           id;                  // the answer's CAN ID awaited
    unsigned char buf[kVObdRxMax];
    int           len, have, next;     // its length, the bytes got, the next consecutive frame's number
};
enum { VOBD_MORE, VOBD_DONE, VOBD_FLOW, VOBD_BROKEN, VOBD_OTHER };   // VObdRxFeed's answers
void VObdRxStart(VObdRx* rx, int answerId);
// One frame from the module: VOBD_DONE - the answer complete (rx->buf, rx->len), VOBD_FLOW - a first frame: send the
// flow control, VOBD_MORE - more to come, VOBD_OTHER - another ID's, VOBD_BROKEN - out of order (start again)
int VObdRxFeed(VObdRx* rx, const unsigned char* f16);

enum { kVObdDtcMax = 32 };
// The trouble codes of a complete answer: OBD mode 03 / 07 / 0A (43 / 47 / 4A, the count, then two bytes a code -
// "P0133") or UDS ReadDTCInformation 19 02 (59 02, the mask, then three bytes and the status a code - "B1234-56");
// the codes written (at most maxN), -1 - not such an answer (a refusal 7F ..., another service)
int VObdDtcs(const unsigned char* p, int len, char (*out)[10], int maxN);
// Two bytes of a code as text: P / C / B / U by the top two bits, then 4 hex digits
void VObdCode(int hi, int lo, char* out);

// A mode 01 answer (41 pid A B ...): the PID and its value in whole units - 0x42 the module's voltage in mV, 0x04
// the load %, 0x11 the throttle %, 0x2F the fuel %, 0x0F the intake °C, 0x05 the coolant °C, 0x46 outside °C, 0x0C the revs,
// 0x0D the speed km/h, 0x10 the air flow g/s x 100, 0x01 its byte A (the lamp 0x80, the codes' count 0x7F), 0x06..0x09
// the fuel trims % (short/long, bank 1/2; + leaner, the ECU adds fuel), 0x14..0x1B the oxygen sensors' voltage in mV
// (A / 200 V; bank 1 sensor 1 = 0x14, sensor 2 behind the catalyst = 0x15); false - not such an answer or a PID not
// known here
bool VObdPid(const unsigned char* p, int len, int* pid, int* val);

#endif

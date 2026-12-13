// vring.h - VestaCore: smooth rings for the gauges (the user 2026-12-13: "a vector doughnut, the band filled by
// turning a mask" - not GDI's jagged polygons). Pure: how much of a pixel (0..255) a ring's part, a disc covers -
// the caller blends its colour by it into its own pixels. Integers only (the unit's ARM has no FPU): the ring from the
// distance to its centre, the part's ends from cross products with their directions, about a pixel smoothed at every
// edge; no memory kept. Lengths in 1/16 px (kVRingSub), angles in tenths of a degree: 0 to the right, on clockwise
// (y goes down).
#ifndef VRING_H
#define VRING_H

enum { kVRingSub = 16 };   // 1/16 px: a pixel's centre x + 0.5 is x * 16 + 8

enum { VRING_CAP0 = 1, VRING_CAP1 = 2 };   // round ends: at a0, at a1

struct VRing {
    int ro, ri;                  // outer, inner radius
    int u0x, u0y, u1x, u1y;      // the ends' directions (Q14)
    int span;                    // a1 - a0: 0 none, 3600 the whole ring
    int caps;                    // VRING_CAP0 | VRING_CAP1
    int k0x, k0y, k1x, k1y, kr;  // the round ends' centres and radius
    int oi, ii, ki;              // (the edges' scales: no division for a pixel)
};

int  VRingSin(int a);   // sin of a (tenths of a degree, any), Q14 (16384 = 1)
int  VRingCos(int a);

// The ring ro..ri (1/16 px) from a0 to a1 on clockwise (a1 > a0; 3600 apart or more: the whole ring), ends round
// as caps says.
void VRingSet(VRing* r, int ro, int ri, int a0, int a1, int caps);
int  VRingCov(const VRing* r, int dx, int dy);   // a point (from the centre, 1/16 px): covered 0..255
int  VDiscCov(int dx, int dy, int rad);          // the same for a disc of radius rad round the centre

#endif

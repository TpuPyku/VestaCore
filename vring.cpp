// vring.cpp - VestaCore: smooth rings for the gauges (vring.h).
#include "vring.h"

enum { P = kVRingSub, kHalf = kVRingSub / 2 };

static const short kSin[91] = {   // sin of whole degrees 0..90, Q14
    0, 286, 572, 857, 1143, 1428, 1713, 1997, 2280, 2563, 2845, 3126, 3406,
    3686, 3964, 4240, 4516, 4790, 5063, 5334, 5604, 5872, 6138, 6402, 6664, 6924,
    7182, 7438, 7692, 7943, 8192, 8438, 8682, 8923, 9162, 9397, 9630, 9860, 10087,
    10311, 10531, 10749, 10963, 11174, 11381, 11585, 11786, 11982, 12176, 12365, 12551, 12733,
    12911, 13085, 13255, 13421, 13583, 13741, 13894, 14044, 14189, 14330, 14466, 14598, 14726,
    14849, 14968, 15082, 15191, 15296, 15396, 15491, 15582, 15668, 15749, 15826, 15897, 15964,
    16026, 16083, 16135, 16182, 16225, 16262, 16294, 16322, 16344, 16362, 16374, 16382, 16384 };

int VRingSin(int a)
{
    a %= 3600;
    if (a < 0)
        a += 3600;
    bool neg = a >= 1800;
    if (neg)
        a -= 1800;
    if (a > 900)
        a = 1800 - a;
    int d = a / 10, s = kSin[d] + ((kSin[d + (d < 90)] - kSin[d]) * (a % 10) + 5) / 10;
    return neg ? -s : s;
}

int VRingCos(int a) { return VRingSin(a + 900); }

static int Scale(int rad) { return rad > 0 ? (255 << 16) / (2 * rad * P) : 0; }   // (Edge's, for rad)

// Inside the circle rad round the centre, the point d2 (its distance squared) away: 255 deeper than half a pixel,
// 0 out past half a pixel, between - linear in the distance (its first order from d2: no root).
static int Edge(int d2, int rad, int scale)
{
    int out = rad + kHalf, in = rad - kHalf;
    if (rad <= 0 || d2 >= out * out)
        return 0;
    if (d2 <= in * in)
        return 255;
    int c = ((rad * P + rad * rad - d2) * scale) >> 16;   // (below 255 here; a touch below 0 just inside out)
    return c < 0 ? 0 : c;
}

static int Mul255(int a, int b)
{
    int t = a * b + 128;
    return (t + (t >> 8)) >> 8;
}

// The clockwise side of the ray u's line: 255 past half a pixel, 0 on the other side past half a pixel.
static int Side(int ux, int uy, int dx, int dy)
{
    int c = (((ux * dy - uy * dx + 8192) >> 14) + kHalf) * (256 / P);
    return c < 0 ? 0 : c > 255 ? 255 : c;
}

void VRingSet(VRing* r, int ro, int ri, int a0, int a1, int caps)
{
    r->ro = ro;
    r->ri = ri;
    r->span = a1 <= a0 ? 0 : a1 - a0 >= 3600 ? 3600 : a1 - a0;
    r->caps = caps;
    r->u0x = VRingCos(a0);
    r->u0y = VRingSin(a0);
    r->u1x = VRingCos(a1);
    r->u1y = VRingSin(a1);
    int m = (ro + ri) / 2;
    r->kr = (ro - ri) / 2;
    r->k0x = (m * r->u0x + 8192) >> 14;
    r->k0y = (m * r->u0y + 8192) >> 14;
    r->k1x = (m * r->u1x + 8192) >> 14;
    r->k1y = (m * r->u1y + 8192) >> 14;
    r->oi = Scale(ro);
    r->ii = Scale(ri);
    r->ki = Scale(r->kr);
}

static int Max(int a, int b) { return a > b ? a : b; }

// The part's angle: between its ends' rays - both sides of them, or either for more than half a turn.
static int Angle(const VRing* r, int dx, int dy)
{
    if (r->span >= 3600)
        return 255;
    int s0 = Side(r->u0x, r->u0y, dx, dy), s1 = 255 - Side(r->u1x, r->u1y, dx, dy);
    return r->span > 1800 ? Max(s0, s1) : (s0 < s1 ? s0 : s1);
}

static int Cap(const VRing* r, int which, int kx, int ky, int dx, int dy)
{
    return (r->caps & which) ? Edge((dx - kx) * (dx - kx) + (dy - ky) * (dy - ky), r->kr, r->ki) : 0;
}

int VRingCov(const VRing* r, int dx, int dy)
{
    int d2 = dx * dx + dy * dy, in = r->ri - kHalf;
    if (!r->span || d2 >= (r->ro + kHalf) * (r->ro + kHalf) || (in > 0 && d2 <= in * in))
        return 0;   // (outside, in the hole: the caps neither)
    int c = Mul255(Mul255(Edge(d2, r->ro, r->oi), 255 - Edge(d2, r->ri, r->ii)), Angle(r, dx, dy));
    if (c < 255)
        c = Max(c, Max(Cap(r, VRING_CAP0, r->k0x, r->k0y, dx, dy), Cap(r, VRING_CAP1, r->k1x, r->k1y, dx, dy)));
    return c;
}

int VDiscCov(int dx, int dy, int rad) { return Edge(dx * dx + dy * dy, rad, Scale(rad)); }

// test_vpic.cpp - vpic.cpp on the PC (test_vpic.bat): pictures made here (BMP), VestaHome's test photos when there
// (TJpgDec's baseline JPEG, stb's progressive one).
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vpic.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#include "stb_image.h"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAIL: %s\n", what);
    }
}

// Tiny 16 x 8 JPEGs made by Pillow (quality 95, 4:4:4, optimized; the stripes quality 100): the left 8 columns one
// colour, the right 8 another.
// red | blue (292 bytes)
static const unsigned char kRedBlue[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x01, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x04, 0x03, 0x02, 0x02, 0x02, 0x02, 0x05, 0x04, 0x04, 0x03, 0x04, 0x06, 0x05, 0x06,
    0x06, 0x06, 0x05, 0x06, 0x06, 0x06, 0x07, 0x09, 0x08, 0x06, 0x07, 0x09, 0x07, 0x06, 0x06, 0x08, 0x0B, 0x08,
    0x09, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x06, 0x08, 0x0B, 0x0C, 0x0B, 0x0A, 0x0C, 0x09, 0x0A, 0x0A, 0x0A, 0xFF,
    0xDB, 0x00, 0x43, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x05, 0x03, 0x03, 0x05, 0x0A, 0x07, 0x06, 0x07,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0xFF, 0xC0, 0x00, 0x11,
    0x08, 0x00, 0x08, 0x00, 0x10, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xFF, 0xC4, 0x00,
    0x14, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x08, 0xFF, 0xC4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xC4, 0x00, 0x16, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0A, 0x08, 0x09, 0xFF, 0xC4, 0x00, 0x14, 0x11, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xDA, 0x00,
    0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0x17, 0xA5, 0x36, 0xFE, 0x08, 0x65, 0x50,
    0x35, 0xEF, 0xFF, 0xD9,
};
// green | yellow (293 bytes)
static const unsigned char kGreenYellow[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x01, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x04, 0x03, 0x02, 0x02, 0x02, 0x02, 0x05, 0x04, 0x04, 0x03, 0x04, 0x06, 0x05, 0x06,
    0x06, 0x06, 0x05, 0x06, 0x06, 0x06, 0x07, 0x09, 0x08, 0x06, 0x07, 0x09, 0x07, 0x06, 0x06, 0x08, 0x0B, 0x08,
    0x09, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x06, 0x08, 0x0B, 0x0C, 0x0B, 0x0A, 0x0C, 0x09, 0x0A, 0x0A, 0x0A, 0xFF,
    0xDB, 0x00, 0x43, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x05, 0x03, 0x03, 0x05, 0x0A, 0x07, 0x06, 0x07,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0xFF, 0xC0, 0x00, 0x11,
    0x08, 0x00, 0x08, 0x00, 0x10, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xFF, 0xC4, 0x00,
    0x15, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x07, 0x09, 0xFF, 0xC4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xC4, 0x00, 0x16, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x09, 0x08, 0x0A, 0xFF, 0xC4, 0x00, 0x14, 0x11, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xDA,
    0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0x58, 0x15, 0xE1, 0x4D, 0x4C, 0x12,
    0x7B, 0x40, 0x0F, 0xFF, 0xD9,
};
// stripes | blue (300 bytes)
static const unsigned char kStripes[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xFF,
    0xDB, 0x00, 0x43, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0xFF, 0xC0, 0x00, 0x11,
    0x08, 0x00, 0x08, 0x00, 0x10, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xFF, 0xC4, 0x00,
    0x15, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x03, 0x0A, 0xFF, 0xC4, 0x00, 0x18, 0x10, 0x00, 0x02, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x48, 0x89, 0xCA, 0xFF, 0xC4, 0x00, 0x16, 0x01, 0x01, 0x01, 0x01,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08, 0x0A, 0xFF, 0xC4,
    0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0x36, 0xE2,
    0x6C, 0xDA, 0x2E, 0xE7, 0x00, 0x8E, 0xB3, 0x7F, 0x09, 0x5D, 0xFF, 0xD9,
};
// red | blue progressive (525 bytes)
static const unsigned char kRedBlueProg[] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01, 0x00, 0x01,
    0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x02, 0x01, 0x01, 0x01, 0x01, 0x01, 0x02, 0x01, 0x01, 0x01, 0x02,
    0x02, 0x02, 0x02, 0x02, 0x04, 0x03, 0x02, 0x02, 0x02, 0x02, 0x05, 0x04, 0x04, 0x03, 0x04, 0x06, 0x05, 0x06,
    0x06, 0x06, 0x05, 0x06, 0x06, 0x06, 0x07, 0x09, 0x08, 0x06, 0x07, 0x09, 0x07, 0x06, 0x06, 0x08, 0x0B, 0x08,
    0x09, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x06, 0x08, 0x0B, 0x0C, 0x0B, 0x0A, 0x0C, 0x09, 0x0A, 0x0A, 0x0A, 0xFF,
    0xDB, 0x00, 0x43, 0x01, 0x02, 0x02, 0x02, 0x02, 0x02, 0x02, 0x05, 0x03, 0x03, 0x05, 0x0A, 0x07, 0x06, 0x07,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A,
    0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0x0A, 0xFF, 0xC2, 0x00, 0x11,
    0x08, 0x00, 0x08, 0x00, 0x10, 0x03, 0x01, 0x11, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11, 0x01, 0xFF, 0xC4, 0x00,
    0x14, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x07, 0xFF, 0xC4, 0x00, 0x16, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x09, 0x07, 0x08, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x10, 0x03, 0x10,
    0x00, 0x00, 0x01, 0x17, 0x94, 0xEF, 0xE2, 0x15, 0x50, 0xD7, 0xFF, 0xC4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08,
    0x01, 0x01, 0x00, 0x01, 0x05, 0x02, 0x3F, 0xFF, 0xC4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x03, 0x01,
    0x01, 0x3F, 0x01, 0x3F, 0xFF, 0xC4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x02, 0x01, 0x01, 0x3F, 0x01,
    0x3F, 0xFF, 0xC4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x06, 0x3F, 0x02, 0x3F, 0xFF, 0xC4,
    0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x01, 0x3F, 0x21, 0x3F, 0xFF, 0xDA, 0x00, 0x0C, 0x03,
    0x01, 0x00, 0x02, 0x00, 0x03, 0x00, 0x00, 0x00, 0x10, 0x03, 0xFF, 0xC4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08,
    0x01, 0x03, 0x01, 0x01, 0x3F, 0x10, 0x3F, 0xFF, 0xC4, 0x00, 0x14, 0x11, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x02, 0x01,
    0x01, 0x3F, 0x10, 0x3F, 0xFF, 0xC4, 0x00, 0x14, 0x10, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0xFF, 0xDA, 0x00, 0x08, 0x01, 0x01, 0x00, 0x01, 0x3F, 0x10,
    0x3F, 0xFF, 0xD9,
};

// A pixel's colour: r(ed) g(reen) b(lue) y(ellow) w(hite) k (black), ? otherwise.
static char Col(DWORD v)
{
    static const struct { char c; int r, g, b; } k[6] = {
        { 'r', 255, 0, 0 }, { 'g', 0, 255, 0 }, { 'b', 0, 0, 255 }, { 'y', 255, 255, 0 }, { 'w', 255, 255, 255 },
        { 'k', 0, 0, 0 } };
    int r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255;
    for (int i = 0; i < 6; i++)
        if (abs(r - k[i].r) < 64 && abs(g - k[i].g) < 64 && abs(b - k[i].b) < 64)
            return k[i].c;
    return '?';
}

static char At(const Pic& p, int x, int y)
{
    if (p.px32)
        return Col(p.px32[y * p.w + x]);
    unsigned v = p.px[y * p.w + x];
    return Col((v >> 11) << 19 | (v >> 5 & 63) << 10 | (v & 31) << 3);
}

// The corners' colours: top left, top right, bottom left, bottom right ("rbrb": red | blue as it is).
static const char* Corners(const Pic& p)
{
    static char c[5];
    c[0] = At(p, 0, 0);
    c[1] = At(p, p.w - 1, 0);
    c[2] = At(p, 0, p.h - 1);
    c[3] = At(p, p.w - 1, p.h - 1);
    c[4] = 0;
    return c;
}

// A JPEG file being made.
struct Buf { unsigned char b[4096]; int n; };

static void Add(Buf* o, const void* p, int n)
{
    memcpy(o->b + o->n, p, n);
    o->n += n;
}

static void Save(const wchar_t* path, const Buf* o)
{
    FILE* f = _wfopen(path, L"wb");
    fwrite(o->b, 1, o->n, f);
    fclose(f);
}

static void Put16(unsigned char* p, unsigned v, bool le)
{
    p[le ? 0 : 1] = (unsigned char)v;
    p[le ? 1 : 0] = (unsigned char)(v >> 8);
}

static void Put32(unsigned char* p, unsigned v, bool le)
{
    Put16(p + (le ? 0 : 2), v & 0xFFFF, le);
    Put16(p + (le ? 2 : 0), v >> 16, le);
}

// A TIFF block as cameras write it: IFD0 at 8 (the orientation, XResolution), IFD1 at 38 (Compression, the
// thumbnail's offset and length), the thumbnail at 80.
enum { kIfd0At = 4, kIfd0Cnt = 8, kOrient = 18, kNext0 = 34, kThumbOfs = 60, kThumbLen = 72, kThumbAt = 80 };

static void Entry(unsigned char* e, unsigned tag, unsigned type, unsigned v, bool le)
{
    Put16(e, tag, le);
    Put16(e + 2, type, le);
    Put32(e + 4, 1, le);
    if (type == 3)
        Put16(e + 8, v, le);
    else
        Put32(e + 8, v, le);
}

static int Tiff(unsigned char* t, bool le, int orient, const unsigned char* thumb, int thumbLen)
{
    memset(t, 0, kThumbAt);
    t[0] = t[1] = le ? 'I' : 'M';
    Put16(t + 2, 42, le);
    Put32(t + 4, 8, le);
    Put16(t + 8, 2, le);
    Entry(t + 10, 0x0112, 3, orient, le);
    Entry(t + 22, 0x011A, 5, 3, le);
    Put32(t + 34, 38, le);
    Put16(t + 38, 3, le);
    Entry(t + 40, 0x0103, 3, 6, le);
    Entry(t + 52, 0x0201, 4, kThumbAt, le);
    Entry(t + 64, 0x0202, 4, thumbLen, le);
    memcpy(t + kThumbAt, thumb, thumbLen);
    return kThumbAt + thumbLen;
}

// APP1 "Exif\0\0" with the TIFF block t (its length tn; seg: the segment's length told, 0 - the right one).
static void AddExif(Buf* o, const unsigned char* t, int tn, int seg)
{
    unsigned char h[10] = { 0xFF, 0xE1, 0, 0, 'E', 'x', 'i', 'f', 0, 0 };
    int len = seg ? seg : tn + 8;
    h[2] = (unsigned char)(len >> 8);
    h[3] = (unsigned char)len;
    Add(o, h, 10);
    Add(o, t, tn);
}

// The picture red | blue with the EXIF of t right after its SOI (as phones write it), saved as path.
static void SaveExif(const wchar_t* path, const unsigned char* t, int tn)
{
    Buf o;
    o.n = 0;
    Add(&o, kRedBlue, 2);
    AddExif(&o, t, tn, 0);
    Add(&o, kRedBlue + 2, sizeof(kRedBlue) - 2);
    Save(path, &o);
}

// The picture red | blue with the EXIF orientation orient and the thumbnail green | yellow, saved as path.
static void SavePhone(const wchar_t* path, int orient, bool le)
{
    unsigned char t[512];
    SaveExif(path, t, Tiff(t, le, orient, kGreenYellow, sizeof(kGreenYellow)));
}

// The picture as PicLoad gave it into 16 x 16 (32-bit): w(ide) or t(all), then its corners; "-" not loaded.
// Red | blue turned 0..3 quarters clockwise: kTurned[turn].
static const char* kTurned[4] = { "wrbrb", "trrbb", "wbrbr", "tbbrr" };

static const char* Loaded(const wchar_t* path, int rot, bool exifRot)
{
    static char s[6];
    Pic p;
    if (PicLoad(path, 16, 16, false, rot, exifRot, &p, NULL, NULL, true) != PIC_OK)
        return "-";
    s[0] = p.h > p.w ? 't' : 'w';
    strcpy(s + 1, Corners(p));
    PicFree(&p);
    return s;
}

// The corners of PicThumb's tall 8 x 16 tile (RGB565): "gygy" the EXIF thumbnail as it is, "ggyy" it turned a
// quarter; "rbrb" / "rrbb" the picture itself; "-" failed.
static const char* Thumbed(const wchar_t* path, bool exifRot)
{
    Pic p;
    if (PicThumb(path, 8, 16, exifRot, &p) != PIC_OK || p.w != 8 || p.h != 16 || !p.px)
        return "-";
    const char* c = Corners(p);
    PicFree(&p);
    return c;
}

// The JPEG's SOF0 made to say w x h.
static void SetSize(unsigned char* j, int n, int w, int h)
{
    for (int i = 2; i + 9 < n; i++)
        if (j[i] == 0xFF && j[i + 1] == 0xC0) {
            Put16(j + i + 5, h, false);
            Put16(j + i + 7, w, false);
            return;
        }
}

// A w x h 24-bit BMP's header (54 bytes, the file size told).
static void BmpHead(unsigned char* b, int w, int h, int size)
{
    b[0] = 'B';
    b[1] = 'M';
    *(int*)(b + 2) = size;
    *(int*)(b + 10) = 54;
    *(int*)(b + 14) = 40;
    *(int*)(b + 18) = w;
    *(int*)(b + 22) = h;
    *(short*)(b + 26) = 1;
    *(short*)(b + 28) = 24;
}

// A w x h 24-bit BMP: the left half red, the right half blue.
static void MakeBmp(const wchar_t* path, int w, int h)
{
    int row = (w * 3 + 3) & ~3, size = 54 + row * h;
    unsigned char* b = (unsigned char*)calloc(size, 1);
    BmpHead(b, w, h, size);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            unsigned char* p = b + 54 + y * row + x * 3;   // B G R
            p[x < w / 2 ? 2 : 0] = 255;
        }
    FILE* f = _wfopen(path, L"wb");
    fwrite(b, 1, size, f);
    fclose(f);
    free(b);
}

static void TestNames()
{
    Check(PicIsName(L"a.jpg") && PicIsName(L"b.JPEG") && PicIsName(L"c.png") && PicIsName(L"d.bmp"), "name: pictures");
    Check(!PicIsName(L"a.gif") && !PicIsName(L"jpg") && !PicIsName(L"a.jpg.txt"), "name: not pictures");
}

static void TestBmp(const wchar_t* dir)
{
    wchar_t bmp[MAX_PATH], junk[MAX_PATH], none[MAX_PATH];
    _snwprintf(bmp, MAX_PATH, L"%s\\wide.bmp", dir);
    _snwprintf(junk, MAX_PATH, L"%s\\junk.jpg", dir);
    _snwprintf(none, MAX_PATH, L"%s\\none.jpg", dir);
    MakeBmp(bmp, 200, 100);
    FILE* f = _wfopen(junk, L"wb");
    fputs("not a picture at all, only text", f);
    fclose(f);

    Pic p;
    int sw = 0, sh = 0;
    Check(PicLoad(bmp, 100, 100, false, 0, false, &p, &sw, &sh, false) == PIC_OK && p.w == 100 && p.h == 50 && p.px &&
          sw == 200 && sh == 100, "bmp fit: the picture's proportions inside the box, its own size told");
    if (p.px) {
        unsigned short l = p.px[25 * 100 + 5], r = p.px[25 * 100 + 95];
        Check(l >> 11 == 31 && (l & 31) == 0 && r >> 11 == 0 && (r & 31) == 31, "bmp fit: RGB565, red left, blue right");
        PicFree(&p);
    }
    Check(PicLoad(bmp, 60, 60, true, 0, false, &p, NULL, NULL, true) == PIC_OK && p.w == 60 && p.h == 60 && p.px32,
          "bmp fill: the box covered, 32-bit");
    PicFree(&p);
    Check(PicLoad(bmp, 100, 100, false, 1, false, &p, NULL, NULL, false) == PIC_OK && p.w == 50 && p.h == 100,
          "bmp turned a quarter: taller than wide");
    PicFree(&p);
    Check(PicThumb(bmp, 112, 60, false, &p) == PIC_OK && p.w == 112 && p.h == 60 && p.px, "thumb: the tile's box");
    PicFree(&p);
    Check(PicThumb(junk, 112, 60, false, &p) != PIC_OK && !p.px, "thumb: not a picture - an error, nothing kept");
    Check(PicThumb(none, 112, 60, false, &p) == PIC_READ, "thumb: no file - a read error");
    // a big file named .jpg that is no picture (zeros: a broken copy): refused at once, not after seconds (the
    // previews' one worker stood 4.7 s on the PC on one - VestaFiles 2026-11-27)
    FILE* z = _wfopen(junk, L"wb");
    char zeros[4096] = { 0 };
    for (int i = 0; i < 600; i++)
        fwrite(zeros, 1, sizeof(zeros), z);
    fclose(z);
    DWORD t0 = GetTickCount();
    Check(PicThumb(junk, 112, 60, true, &p) != PIC_OK && GetTickCount() - t0 < 300, "thumb: 2.4 MB of zeros - refused fast");
    // a file of 16 MB that is a BMP by its first bytes: read; over 16 MB - refused before reading
    for (int extra = 0; extra < 2; extra++) {
        FILE* g = _wfopen(bmp, L"wb");
        fputs("BM", g);
        fseek(g, 16 * 1024 * 1024 - 1 + extra, SEEK_SET);
        fputc(0, g);
        fclose(g);
        int r = PicLoad(bmp, 16, 16, false, 0, false, &p, NULL, NULL, true);
        PicFree(&p);
        Check(extra ? r == PIC_BIG : r != PIC_BIG, extra ? "file over 16 MB: too big" : "file of 16 MB: not too big");
    }
    DeleteFile(bmp);
    DeleteFile(junk);
}

static void TestJpeg(const wchar_t* photos)   // VestaHome's test photos (make_testmedia.py): there or skipped
{
    wchar_t base[MAX_PATH], prog[MAX_PATH];
    _snwprintf(base, MAX_PATH, L"%s\\IMG_0002.jpg", photos);
    _snwprintf(prog, MAX_PATH, L"%s\\IMG_0003_progressive.jpg", photos);
    if (GetFileAttributes(base) == 0xFFFFFFFF || GetFileAttributes(prog) == 0xFFFFFFFF) {
        printf("(no test photos in %ls - JPEG checks skipped)\n", photos);
        return;
    }
    Pic p;
    Check(PicThumb(base, 112, 60, true, &p) == PIC_OK && p.w == 112 && p.h == 60, "jpeg thumb: baseline (TJpgDec)");
    PicFree(&p);
    Check(PicThumb(prog, 112, 60, true, &p) == PIC_OK && p.w == 112 && p.h == 60, "jpeg thumb: progressive (stb)");
    PicFree(&p);
    wchar_t phone[MAX_PATH];
    _snwprintf(phone, MAX_PATH, L"%s\\IMG_0001_phone.jpg", photos);
    int sw = 0, sh = 0;
    Check(PicLoad(phone, 4000, 3000, false, 0, false, &p, &sw, &sh, false) == PIC_OK && p.w == 4000 && p.h == 3000 &&
          sw == 4000 && sh == 3000, "jpeg of 12 MP into its own size: decoded at 1/2 (the memory limit)");
    PicFree(&p);
}

static void TestMem()
{
    Pic p;
    Check(PicLoadMem(kRedBlue, sizeof(kRedBlue), 16, 8, false, &p, true) == PIC_OK && p.w == 16 && p.h == 8 && p.px32 &&
          !p.px && !strcmp(Corners(p), "rbrb"), "mem jpeg: its own size, 32-bit, red | blue");
    PicFree(&p);
    Check(PicLoadMem(kRedBlue, sizeof(kRedBlue), 4, 4, false, &p, false) == PIC_OK && p.w == 4 && p.h == 2 && p.px &&
          !strcmp(Corners(p), "rbrb"), "mem jpeg fit: a quarter, RGB565");
    PicFree(&p);
    Check(PicLoadMem(kRedBlue, sizeof(kRedBlue), 4, 4, true, &p, false) == PIC_OK && p.w == 4 && p.h == 4,
          "mem jpeg fill: the box");
    PicFree(&p);
    Check(PicLoadMem(kStripes, sizeof(kStripes), 16, 8, false, &p, true) == PIC_OK && At(p, 0, 4) == 'w' &&
          At(p, 1, 4) == 'k' && At(p, 15, 4) == 'b', "mem jpeg: a box its size - decoded at full size (stripes kept)");
    PicFree(&p);
    Check(PicLoadMem(kRedBlueProg, sizeof(kRedBlueProg), 16, 8, false, &p, true) == PIC_OK && p.w == 16 && p.h == 8 &&
          !strcmp(Corners(p), "rbrb"), "mem progressive jpeg: through stb");
    PicFree(&p);
    static const unsigned char junk[] = "not a picture at all";
    p.w = p.h = 5;
    Check(PicLoadMem(junk, sizeof(junk), 16, 8, false, &p, true) == PIC_FORMAT && !p.px && !p.px32 && !p.w && !p.h,
          "mem: not a picture - an error, nothing kept");
    Check(PicLoadMem(kRedBlue, 1, 16, 8, false, &p, true) == PIC_FORMAT, "mem: one byte");
    Check(PicLoadMem(kRedBlue, 120, 16, 8, false, &p, true) == PIC_FORMAT, "mem: a JPEG cut in its tables");
    unsigned char big[sizeof(kRedBlue)];
    memcpy(big, kRedBlue, sizeof(big));
    SetSize(big, sizeof(big), 16000, 16000);
    Check(PicLoadMem(big, sizeof(big), 16, 8, false, &p, true) == PIC_BIG, "mem jpeg of 256 MP: too big even at 1/8");
    unsigned char bmp[54] = { 0 };
    BmpHead(bmp, 2000, 1301, 54);
    Check(PicLoadMem(bmp, 54, 16, 8, false, &p, true) == PIC_BIG, "mem bmp over 2.6 MP: too big for stb");
    BmpHead(bmp, 2000, 1300, 54);
    Check(PicLoadMem(bmp, 54, 16, 8, false, &p, true) != PIC_BIG, "mem bmp of 2.6 MP: not too big");
    PicFree(&p);
}

static void TestFit()
{
    Pic src, p;
    PicLoadMem(kRedBlue, sizeof(kRedBlue), 16, 8, false, &src, true);
    Check(PicFit(&src, 8, 8, false, &p, false) == PIC_OK && p.w == 8 && p.h == 4 && p.px && !strcmp(Corners(p), "rbrb"),
          "fit: a smaller copy, RGB565");
    PicFree(&p);
    Check(PicFit(&src, 8, 8, true, &p, true) == PIC_OK && p.w == 8 && p.h == 8 && p.px32 && !strcmp(Corners(p), "rbrb"),
          "fit fill: the box covered, the middle kept");
    PicFree(&p);
    p.w = 5;
    Check(PicFit(&src, 30000, 30000, true, &p, true) == PIC_MEMORY && !p.px32 && !p.px && !p.w,
          "fit: no memory for the box - an error, nothing kept");
    Pic s565;
    PicLoadMem(kRedBlue, sizeof(kRedBlue), 16, 8, false, &s565, false);
    p.w = 5;
    Check(PicFit(&s565, 8, 8, false, &p, true) == PIC_FORMAT && !p.px && !p.px32 && !p.w, "fit: only a 32-bit picture");
    PicFree(&s565);
    DWORD line[200 * 2];
    for (int i = 0; i < 400; i++)
        line[i] = 0xFF0000;
    Pic thin = { 200, 2, NULL, line };
    Check(PicFit(&thin, 10, 10, false, &p, true) == PIC_OK && p.w == 10 && p.h == 1 && At(p, 0, 0) == 'r',
          "fit: a thin picture - at least a pixel high");
    PicFree(&p);
    PicFree(&src);
    PicLoadMem(kStripes, sizeof(kStripes), 16, 8, false, &src, true);
    Check(PicFit(&src, 16, 8, false, &p, true) == PIC_OK && At(p, 0, 0) == 'w' && At(p, 1, 0) == 'k' &&
          At(p, 15, 7) == 'b', "fit: its own size - each pixel kept");
    PicFree(&p);
    bool gray = PicFit(&src, 8, 4, false, &p, true) == PIC_OK;
    for (int x = 0; gray && x < 4; x++)
        gray = abs((int)(p.px32[x] & 255) - 128) < 32 && abs((int)(p.px32[x] >> 16 & 255) - 128) < 32;
    Check(gray, "fit: a half - each pixel the average of its four (white and black: gray)");
    PicFree(&p);
    PicFree(&src);
    DWORD board[16 * 8];
    for (int i = 0; i < 16 * 8; i++)
        board[i] = (i % 16 + i / 16) & 1 ? 0 : 0xFFFFFF;
    Pic check = { 16, 8, NULL, board };
    bool same = PicFit(&check, 16, 8, false, &p, true) == PIC_OK && p.w == 16 && p.h == 8;
    for (int i = 0; same && i < 16 * 8; i++)
        same = p.px32[i] == board[i];
    Check(same, "fit: a checkerboard at its own size - every pixel kept");
    PicFree(&p);
    gray = PicFit(&check, 8, 4, false, &p, true) == PIC_OK;
    for (int i = 0; gray && i < 8 * 4; i++)
        gray = abs((int)(p.px32[i] & 255) - 128) < 32;
    Check(gray, "fit: a checkerboard at a half - gray (four samples, two of each)");
    PicFree(&p);
    DWORD tall[2 * 200];   // red | the odd rows green, the even ones blue
    for (int i = 0; i < 2 * 200; i++)
        tall[i] = !(i & 1) ? 0xFF0000 : i / 2 & 1 ? 0x00FF00 : 0x0000FF;
    Pic narrow = { 2, 200, NULL, tall };
    Check(PicFit(&narrow, 10, 10, false, &p, true) == PIC_OK && p.w == 1 && p.h == 10 &&
          (p.px32[9] >> 8 & 255) > 96, "fit: a narrow picture - its edge column the last one read");
    PicFree(&p);
}

static void TestExif(const wchar_t* dir)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s\\exif.jpg", dir);
    static const int turns[10] = { 0, 0, 0, 2, 2, 1, 1, 3, 3, 0 };
    char what[64];
    for (int o = 0; o < 10; o++) {
        SavePhone(path, o, true);
        sprintf(what, "exif: orientation %d - %d quarter turns", o, turns[o]);
        Check(!strcmp(Loaded(path, 0, true), kTurned[turns[o]]), what);
    }
    SavePhone(path, 6, true);
    Check(!strcmp(Loaded(path, 0, false), kTurned[0]), "exif: not asked - not turned");
    Check(!strcmp(Loaded(path, 1, true), kTurned[2]), "exif: added to the turn asked");
    Pic p;
    int sw = 0, sh = 0;
    Check(PicLoad(path, 16, 16, false, 0, true, &p, &sw, &sh, true) == PIC_OK && sw == 16 && sh == 8,
          "jpeg: its own size told (not turned)");
    PicFree(&p);
    SavePhone(path, 6, false);
    Check(!strcmp(Loaded(path, 0, true), kTurned[1]), "exif: big-endian (MM)");

    unsigned char t[512], xmp[290] = { 0xFF, 0xE1, 0x01, 0x20 };   // over 255 bytes
    memcpy(xmp + 4, "http://ns.adobe.com/xap/1.0/", 29);
    int tn = Tiff(t, true, 6, NULL, 0);
    Buf o;
    o.n = 0;
    Add(&o, kRedBlue, 20);   // SOI, JFIF
    Add(&o, xmp, sizeof(xmp));
    AddExif(&o, t, tn, 0);
    Add(&o, kRedBlue + 20, sizeof(kRedBlue) - 20);
    Save(path, &o);
    Check(!strcmp(Loaded(path, 0, true), kTurned[1]), "exif: after JFIF and XMP");
    SaveExif(path, t, 22);
    Check(!strcmp(Loaded(path, 0, true), kTurned[1]), "exif: the orientation ending the block - read");
    SaveExif(path, t, 21);
    Check(!strcmp(Loaded(path, 0, true), kTurned[0]), "exif: the orientation cut by the block's end - not read");
    SaveExif(path, t, 7);
    Check(!strcmp(Loaded(path, 0, true), kTurned[0]), "exif: a TIFF block too short");
    Put16(t + kIfd0Cnt, 40, true);
    SaveExif(path, t, tn);
    Check(!strcmp(Loaded(path, 0, true), kTurned[1]), "exif: more entries told than there are - the ones there read");
    Tiff(t, true, 6, NULL, 0);
    Entry(t + 22, 0x0112, 3, 3, true);
    Put16(t + kIfd0Cnt, 1, true);
    SaveExif(path, t, tn);
    Check(!strcmp(Loaded(path, 0, true), kTurned[1]), "exif: an entry past the count told - not read");
    Tiff(t, true, 6, NULL, 0);
    Put32(t + kIfd0At, 0, true);
    SaveExif(path, t, tn);
    Check(!strcmp(Loaded(path, 0, true), kTurned[0]), "exif: no IFD0");
    Put32(t + kIfd0At, tn - 1, true);
    SaveExif(path, t, tn);
    Check(!strcmp(Loaded(path, 0, true), kTurned[0]), "exif: IFD0 past the block's end");
    DeleteFile(path);
}

static void TestExifThumb(const wchar_t* dir)
{
    wchar_t path[MAX_PATH];
    _snwprintf(path, MAX_PATH, L"%s\\thumb.jpg", dir);
    SavePhone(path, 6, true);
    Check(!strcmp(Thumbed(path, false), "gygy"), "exif thumb: the camera's own, as it is");
    Check(!strcmp(Thumbed(path, true), "ggyy"), "exif thumb: turned");
    SavePhone(path, 6, false);
    Check(!strcmp(Thumbed(path, true), "ggyy"), "exif thumb: big-endian");
    unsigned char t[512];
    int tn = Tiff(t, true, 6, NULL, 0);
    SaveExif(path, t, tn);
    Check(!strcmp(Thumbed(path, true), "rrbb"), "thumb: no EXIF thumbnail - the picture, turned");
    Buf o;
    o.n = 0;
    Add(&o, kRedBlue, sizeof(kRedBlue));
    Save(path, &o);
    Check(!strcmp(Thumbed(path, true), "rbrb"), "thumb: no EXIF - the picture");

    // a thumbnail not to take: the picture itself
    static const unsigned g = sizeof(kGreenYellow);
    static const struct { int at; unsigned v; const char* what; } bad[5] = {
        { kThumbLen, g + 1, "exif thumb: past the block's end" }, { kThumbOfs, 0, "exif thumb: no offset" },
        { kThumbLen, 0, "exif thumb: no length" }, { kNext0, 0, "exif thumb: no IFD1" },
        { kNext0, kThumbAt + g - 1, "exif thumb: IFD1 past the block's end" } };
    for (int i = 0; i < 5; i++) {
        tn = Tiff(t, true, 1, kGreenYellow, g);
        Put32(t + bad[i].at, bad[i].v, true);
        SaveExif(path, t, tn);
        Check(!strcmp(Thumbed(path, true), "rbrb"), bad[i].what);
    }
    tn = Tiff(t, true, 1, kGreenYellow, g);   // offset + length wrapping past 32 bits: not inside the block
    Put32(t + kThumbOfs, 0x80000000u, true);
    Put32(t + kThumbLen, 0x80000000u, true);
    SaveExif(path, t, tn);
    Check(!strcmp(Thumbed(path, true), "rbrb"), "exif thumb: offset + length wrapping - the picture");
    SaveExif(path, t, Tiff(t, true, 1, kGreenYellow, g - 8));   // in its data
    Check(!strcmp(Thumbed(path, true), "rbrb"), "exif thumb: cut short - the picture");
    SaveExif(path, t, Tiff(t, true, 1, (const unsigned char*)"no jpeg at all", 14));
    Check(!strcmp(Thumbed(path, true), "rbrb"), "exif thumb: not a JPEG - the picture");

    // the EXIF segment longer than the file (no picture after it): what is there read
    tn = Tiff(t, true, 1, kGreenYellow, g);
    o.n = 0;
    Add(&o, kRedBlue, 2);
    AddExif(&o, t, tn, 60000);
    Save(path, &o);
    Check(!strcmp(Thumbed(path, true), "gygy"), "exif: its segment cut by the file's end - what is there read");
    Put32(t + kThumbLen, g + 1, true);
    o.n = 0;
    Add(&o, kRedBlue, 2);
    AddExif(&o, t, tn, 60000);
    Save(path, &o);
    Check(!strcmp(Thumbed(path, true), "-"), "exif: a thumbnail past the file's end - not read");

    // no EXIF taken after the image's start, past a broken marker, nor from what is not a JPEG; the EXIF segment
    // right after these or a TIFF block at the 11th byte
    static const unsigned char head[5][6] = { { 0xFF, 0xD8, 0xFF, 0xD9, 0, 2 }, { 0xFF, 0xD8, 0xFF, 0xDA, 0, 2 },
                                              { 0xFF, 0xD8, 0, 0, 0, 2 }, { 0xFF, 0x00 }, { 0x00, 0xD8 } };
    static const int headLen[5] = { 6, 6, 6, 2, 2 };
    static const char* headWhat[5] = { "exif: none after the image's end", "exif: none after the scan's start",
                                       "exif: none past a broken marker", "exif: only in a JPEG (FF 00)",
                                       "exif: only in a JPEG (00 D8)" };
    static const unsigned char pad[11] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    tn = Tiff(t, true, 1, kGreenYellow, g);
    for (int i = 0; i < 10; i++) {
        o.n = 0;
        Add(&o, head[i / 2], headLen[i / 2]);
        if (i & 1) {
            Add(&o, pad, 11 - headLen[i / 2]);
            Add(&o, t, tn);
        } else
            AddExif(&o, t, tn, 0);
        Save(path, &o);
        Check(!strcmp(Thumbed(path, false), "-"), headWhat[i / 2]);
    }
    DeleteFile(path);
}

int wmain(int argc, wchar_t** argv)
{
    wchar_t dir[MAX_PATH];
    GetTempPath(MAX_PATH, dir);
    wcscat(dir, L"test_vpic");
    CreateDirectory(dir, NULL);
    TestNames();
    TestBmp(dir);
    TestMem();
    TestFit();
    TestExif(dir);
    TestExifThumb(dir);
    TestJpeg(argc > 1 ? argv[1] : L".");
    RemoveDirectory(dir);
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

// vpic.cpp - VestaCore: see vpic.h.
#include "vpic.h"
#include <stdlib.h>
#include <string.h>
#include "tjpgd.h"

// stb_image is compiled in the program's own source (PNG, JPEG, BMP from memory); only its declarations here.
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#include "stb_image.h"

enum {
    kStbMaxPx = 2600000,         // stb decodes the whole picture (3 bytes a pixel, then 4): ~2.6 MP at most
    kDecMaxBytes = 12 * 1024 * 1024,  // the scaled JPEG in memory before fitting (4 bytes a pixel)
    kPoolBytes = 16 * 1024,      // TJpgDec's working memory (JD_SZBUF 4096 + tables)
    kExifRead = 128 * 1024       // the head of the file looked at for EXIF
};

bool PicIsName(const wchar_t* n)
{
    static const wchar_t* ext[4] = { L".jpg", L".jpeg", L".png", L".bmp" };
    const wchar_t* dot = wcsrchr(n, L'.');
    if (!dot)
        return false;
    for (int i = 0; i < 4; i++)
        if (!_wcsicmp(dot, ext[i]))
            return true;
    return false;
}

void PicFree(Pic* p)
{
    if (p->px)
        free(p->px);
    if (p->px32)
        free(p->px32);
    p->px = NULL;
    p->px32 = NULL;
    p->w = p->h = 0;
}

static bool PicAlloc(Pic* p, int w, int h, bool deep)
{
    p->px = NULL;
    p->px32 = NULL;
    if (deep)
        p->px32 = (DWORD*)malloc((size_t)w * h * 4);
    else
        p->px = (unsigned short*)malloc((size_t)w * h * 2);
    bool ok = p->px || p->px32;
    p->w = ok ? w : 0;
    p->h = ok ? h : 0;
    return ok;
}

// ---- EXIF: the orientation (1 normal, 3 upside down, 6 a quarter clockwise, 8 counter-clockwise; the mirrored
// ones as the nearest turn) and the thumbnail (IFD1: JPEGInterchangeFormat / its length).

struct Exif { int orient; const unsigned char* thumb; int thumbLen; };

static unsigned Rd16(const unsigned char* p, bool le) { return le ? p[0] | p[1] << 8 : p[0] << 8 | p[1]; }
static unsigned Rd32(const unsigned char* p, bool le)
{
    return le ? p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24 : (unsigned)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static bool IsExif(const unsigned char* b, int n, int i)   // the marker at i: APP1 "Exif\0\0"
{
    return b[i + 1] == 0xE1 && i + 10 <= n && !memcmp(b + i + 4, "Exif\0\0", 6);
}

// Where the JPEG's EXIF segment starts among the markers before the image; 0 - none.
static int ExifAt(const unsigned char* b, int n)
{
    if (n < 4 || b[0] != 0xFF || b[1] != 0xD8)
        return 0;
    for (int i = 2; i + 4 <= n && b[i] == 0xFF; i += 2 + (b[i + 2] << 8 | b[i + 3])) {
        if (IsExif(b, n, i))
            return i;
        if (b[i + 1] == 0xDA || b[i + 1] == 0xD9)
            return 0;   // the image itself: no EXIF before it
    }
    return 0;
}

// The EXIF's TIFF header and its length tn (a segment cut by the end: what is there); NULL - none.
static const unsigned char* ExifTiff(const unsigned char* b, int n, int* tn)
{
    int i = ExifAt(b, n);
    if (!i)
        return NULL;
    int len = b[i + 2] << 8 | b[i + 3];
    *tn = (i + 2 + len <= n ? len : n - i - 2) - 8;
    return *tn < 8 ? NULL : b + i + 10;
}

static bool IfdIn(unsigned ifd, int tn) { return ifd && ifd + 2 <= (unsigned)tn; }

// The value of tag in the IFD at ifd (its entries inside the tn bytes; wide: 32-bit), def when not there.
static unsigned ExifTag(const unsigned char* t, int tn, bool le, unsigned ifd, unsigned tag, bool wide, unsigned def)
{
    int cnt = Rd16(t + ifd, le);
    for (int k = 0; k < cnt && ifd + 2 + (k + 1) * 12 <= (unsigned)tn; k++) {
        const unsigned char* en = t + ifd + 2 + k * 12;
        if (Rd16(en, le) == tag)
            def = wide ? Rd32(en + 8, le) : Rd16(en + 8, le);
    }
    return def;
}

static unsigned ExifNext(const unsigned char* t, int tn, bool le, unsigned ifd)   // the next IFD's offset, 0 none
{
    unsigned next = ifd + 2 + Rd16(t + ifd, le) * 12;
    return next + 4 <= (unsigned)tn ? Rd32(t + next, le) : 0;
}

static void ExifParse(const unsigned char* b, int n, Exif* e)
{
    e->orient = 1;
    e->thumb = NULL;
    e->thumbLen = 0;
    int tn = 0;
    const unsigned char* t = ExifTiff(b, n, &tn);
    if (!t)
        return;
    bool le = t[0] == 'I';
    unsigned ifd = Rd32(t + 4, le);
    if (!IfdIn(ifd, tn))
        return;
    e->orient = ExifTag(t, tn, le, ifd, 0x0112, false, 1);   // IFD0
    ifd = ExifNext(t, tn, le, ifd);
    if (!IfdIn(ifd, tn))
        return;
    unsigned ofs = ExifTag(t, tn, le, ifd, 0x0201, true, 0), len = ExifTag(t, tn, le, ifd, 0x0202, true, 0);   // IFD1
    if (ofs && len && ofs <= (unsigned)tn && len <= (unsigned)tn - ofs) {   // no 32-bit wrap: a crafted file
        e->thumb = t + ofs;
        e->thumbLen = (int)len;
    }
}

static int ExifTurn(int orient)   // quarter turns clockwise for an EXIF orientation
{
    switch (orient) {
    case 3: case 4: return 2;
    case 6: case 5: return 1;
    case 8: case 7: return 3;
    default: return 0;
    }
}

// ---- TJpgDec: the stream from a file or from memory into a Pic

struct JpgSrc {
    HANDLE               f;
    const unsigned char* mem;
    size_t               memLen, memPos;
    Pic*                 dst;
};

static size_t JpgIn(JDEC* jd, uint8_t* buf, size_t n)
{
    JpgSrc* s = (JpgSrc*)jd->device;
    if (s->mem) {
        size_t k = s->memLen - s->memPos < n ? s->memLen - s->memPos : n;
        if (buf)
            memcpy(buf, s->mem + s->memPos, k);
        s->memPos += k;
        return k;
    }
    if (!buf)
        return SetFilePointer(s->f, (LONG)n, NULL, FILE_CURRENT) != 0xFFFFFFFF ? n : 0;
    DWORD got = 0;
    if (!ReadFile(s->f, buf, (DWORD)n, &got, NULL))
        return 0;
    return got;
}

static int JpgOut(JDEC* jd, void* bitmap, JRECT* r)
{
    JpgSrc* s = (JpgSrc*)jd->device;
    Pic* d = s->dst;
    const uint8_t* src = (const uint8_t*)bitmap;   // RGB888 (JD_FORMAT 0)
    int rw = r->right - r->left + 1;
    for (int y = r->top; y <= r->bottom; y++, src += rw * 3) {
        if (y >= d->h)
            continue;
        int n = r->left + rw > d->w ? d->w - r->left : rw;
        DWORD* dst = d->px32 + y * d->w + r->left;
        for (int i = 0; i < n; i++)
            dst[i] = (DWORD)src[i * 3] << 16 | src[i * 3 + 1] << 8 | src[i * 3 + 2];
    }
    return 1;
}

// The scale a picture w x h takes into a box bw x bh: fill - the box covered, else the picture inside it.
static double Scale(int w, int h, int bw, int bh, bool fill)
{
    double fx = (double)bw / w, fy = (double)bh / h;
    return fill ? (fx > fy ? fx : fy) : (fx < fy ? fx : fy);
}

static void Tell(int* p, int v)
{
    if (p)
        *p = v;
}

static int Scaled(int v, int sc) { return (v + (1 << sc) - 1) >> sc; }   // a size at 1 / 2^sc

// The largest scale (1/1..1/8: sc 0..3) that keeps needW x needH of w x h, then smaller while over kDecMaxBytes.
static int JpgScale(int w, int h, int needW, int needH)
{
    int sc = 3;
    while (sc > 0 && ((w >> sc) < needW || (h >> sc) < needH))
        sc--;
    while (sc < 3 && (size_t)Scaled(w, sc) * Scaled(h, sc) * 4 > (size_t)kDecMaxBytes)
        sc++;
    return sc;
}

// The prepared JPEG decoded at the largest scale that keeps what the box bw x bh needs (its size scaled so).
static int JpgDecomp(JDEC* jd, JpgSrc* s, int bw, int bh, bool fill, Pic* out)
{
    double f = Scale(jd->width, jd->height, bw, bh, fill);
    int sc = JpgScale(jd->width, jd->height, (int)(jd->width * f), (int)(jd->height * f));
    int w = Scaled(jd->width, sc), h = Scaled(jd->height, sc);
    if ((size_t)w * h * 4 > (size_t)kDecMaxBytes)
        return PIC_BIG;
    if (!PicAlloc(out, w, h, true))
        return PIC_MEMORY;
    memset(out->px32, 0, (size_t)w * h * 4);
    s->dst = out;
    JRESULT r = jd_decomp(jd, JpgOut, (uint8_t)sc);
    if (r != JDR_OK && r != JDR_INTR) {
        PicFree(out);
        return PIC_FORMAT;
    }
    return PIC_OK;
}

// Decodes at the largest scale (1/1..1/8) that keeps what the box bw x bh needs (the size known from the header,
// before any decoding).
static int JpgDecode(JpgSrc* s, int bw, int bh, bool fill, Pic* out, int* srcW, int* srcH)
{
    void* pool = malloc(kPoolBytes);
    if (!pool)
        return PIC_MEMORY;
    JDEC jd;
    int r = PIC_FORMAT;   // progressive, CMYK, damaged: the caller may try stb
    if (jd_prepare(&jd, JpgIn, pool, kPoolBytes, s) == JDR_OK) {
        Tell(srcW, jd.width);
        Tell(srcH, jd.height);
        r = JpgDecomp(&jd, s, bw, bh, fill, out);
    }
    free(pool);
    return r;
}

// stb from memory (PNG, BMP, progressive JPEG): the picture, up to kStbMaxPx.
static int StbDecodeMem(const unsigned char* data, int size, Pic* out, int* srcW, int* srcH)
{
    int w, h, comp;
    if (!stbi_info_from_memory(data, size, &w, &h, &comp))
        return PIC_FORMAT;
    Tell(srcW, w);
    Tell(srcH, h);
    if ((size_t)w * h > (size_t)kStbMaxPx)
        return PIC_BIG;
    unsigned char* rgb = stbi_load_from_memory(data, size, &w, &h, &comp, 3);
    if (!rgb)
        return PIC_FORMAT;
    if (!PicAlloc(out, w, h, true)) {
        stbi_image_free(rgb);
        return PIC_MEMORY;
    }
    for (int i = 0; i < w * h; i++) {
        const unsigned char* p = rgb + i * 3;
        out->px32[i] = (DWORD)p[0] << 16 | p[1] << 8 | p[2];
    }
    stbi_image_free(rgb);
    return PIC_OK;
}

// stb (PNG, BMP, progressive JPEG): the whole file in memory, then the picture.
static int StbDecode(const wchar_t* path, Pic* out, int* srcW, int* srcH)
{
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return PIC_READ;
    DWORD size = GetFileSize(f, NULL), got = 0;
    if (size == 0xFFFFFFFF || size > 16 * 1024 * 1024) {
        CloseHandle(f);
        return PIC_BIG;
    }
    unsigned char* data = (unsigned char*)malloc(size ? size : 1);
    if (!data) {
        CloseHandle(f);
        return PIC_MEMORY;
    }
    BOOL ok = ReadFile(f, data, size, &got, NULL);
    CloseHandle(f);
    int r = ok && got == size ? StbDecodeMem(data, (int)size, out, srcW, srcH) : PIC_FORMAT;
    free(data);
    return r;
}

// ---- fitting: each output pixel the average of 4 samples of the 32-bit source (a quarter turn rot applied), into a
// 32-bit or an RGB565 picture

static DWORD Avg4(DWORD a, DWORD b, DWORD c, DWORD d)
{
    DWORD r = ((a >> 16 & 255) + (b >> 16 & 255) + (c >> 16 & 255) + (d >> 16 & 255) + 2) >> 2;
    DWORD g = ((a >> 8 & 255) + (b >> 8 & 255) + (c >> 8 & 255) + (d >> 8 & 255) + 2) >> 2;
    DWORD bl = ((a & 255) + (b & 255) + (c & 255) + (d & 255) + 2) >> 2;
    return r << 16 | g << 8 | bl;
}

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The source's pixel at the turned picture's point tx, ty (rot quarter turns clockwise).
static DWORD SrcPx(const Pic* src, int rot, int tx, int ty)
{
    int sx, sy;
    switch (rot) {
    case 1:  sx = ty;              sy = src->h - 1 - tx; break;
    case 2:  sx = src->w - 1 - tx; sy = src->h - 1 - ty; break;
    case 3:  sx = src->w - 1 - ty; sy = tx;              break;
    default: sx = tx;              sy = ty;              break;
    }
    return src->px32[sy * src->w + sx];
}

// The average of 4 samples a quarter step q around the turned picture's (rw x rh) point vx, vy (16.16).
static DWORD Sample(const Pic* src, int rot, int rw, int rh, int vx, int vy, int q)
{
    DWORD smp[4];
    for (int k = 0; k < 4; k++) {
        int tx = (vx + (k & 1 ? 3 * q : q)) >> 16, ty = (vy + (k & 2 ? 3 * q : q)) >> 16;
        smp[k] = SrcPx(src, rot, Clamp(tx, 0, rw - 1), Clamp(ty, 0, rh - 1));
    }
    return Avg4(smp[0], smp[1], smp[2], smp[3]);
}

static unsigned short To565(DWORD v)
{
    return (unsigned short)((v >> 8 & 0xF800) | (v >> 5 & 0x07E0) | (v >> 3 & 0x001F));
}

// The result's size, at least a pixel, at most the box: fill - the box; fit - the turned picture rw x rh scaled by f.
static void FitSize(int rw, int rh, double f, int boxW, int boxH, bool fill, int* ow, int* oh)
{
    *ow = Clamp(fill ? boxW : (int)(rw * f + 0.5), 1, boxW);
    *oh = Clamp(fill ? boxH : (int)(rh * f + 0.5), 1, boxH);
}

static int Fit(const Pic* src, int rot, int boxW, int boxH, bool fill, Pic* out, bool deep)
{
    rot &= 3;
    int rw = rot & 1 ? src->h : src->w, rh = rot & 1 ? src->w : src->h;   // the turned picture's size
    double f = Scale(rw, rh, boxW, boxH, fill);
    int ow, oh;
    FitSize(rw, rh, f, boxW, boxH, fill, &ow, &oh);
    if (!PicAlloc(out, ow, oh, deep))
        return PIC_MEMORY;
    double ox = (rw - ow / f) / 2, oy = (rh - oh / f) / 2;   // fill: the cut, centred
    int step = (int)(65536 / f), q = step / 4;   // the scale (16.16)
    int x0 = (int)(ox * 65536), y0 = (int)(oy * 65536);
    for (int y = 0; y < oh; y++)
        for (int x = 0; x < ow; x++) {
            DWORD v = Sample(src, rot, rw, rh, x0 + x * step, y0 + y * step, q);
            if (deep)
                out->px32[y * ow + x] = v;
            else
                out->px[y * ow + x] = To565(v);
        }
    return PIC_OK;
}

// ---- the two entry points

static int ReadHead(const wchar_t* path, unsigned char** head, int* n)
{
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return PIC_READ;
    *head = (unsigned char*)malloc(kExifRead);
    DWORD got = 0;
    if (!*head) {
        CloseHandle(f);
        return PIC_MEMORY;
    }
    if (!ReadFile(f, *head, kExifRead, &got, NULL)) {
        CloseHandle(f);
        free(*head);
        *head = NULL;
        return PIC_READ;
    }
    CloseHandle(f);
    *n = (int)got;
    return PIC_OK;
}

static bool IsJpegName(const wchar_t* path)
{
    const wchar_t* dot = wcsrchr(path, L'.');
    return dot && (!_wcsicmp(dot, L".jpg") || !_wcsicmp(dot, L".jpeg"));
}

// The picture decoded at a scale that keeps what the box bw x bh needs (in the source's own orientation).
// The file's first bytes are a picture's that these read (JPEG FF D8, PNG 89 'PNG', BMP 'BM'): anything else refused
// before the decoders (a broken copy of zeros kept TJpgDec looking for a marker through all of it: 4.7 s on the PC).
static int Sniff(const wchar_t* path)
{
    HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return PIC_READ;
    unsigned char b[4] = { 0, 0, 0, 0 };
    DWORD got = 0;
    ReadFile(f, b, 4, &got, NULL);
    CloseHandle(f);
    bool pic = !memcmp(b, "\xFF\xD8", 2) || !memcmp(b, "\x89PNG", 4) || !memcmp(b, "BM", 2);
    return pic ? PIC_OK : PIC_FORMAT;
}

static int Decode(const wchar_t* path, int bw, int bh, bool fill, Pic* dec, int* srcW, int* srcH)
{
    int r = Sniff(path);
    if (r != PIC_OK)
        return r;
    r = PIC_FORMAT;
    if (IsJpegName(path)) {
        HANDLE f = CreateFile(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f == INVALID_HANDLE_VALUE)
            return PIC_READ;
        JpgSrc s = { f, NULL, 0, 0, NULL };
        r = JpgDecode(&s, bw, bh, fill, dec, srcW, srcH);
        CloseHandle(f);
        if (r != PIC_FORMAT)
            return r;
    }
    return StbDecode(path, dec, srcW, srcH);   // PNG, BMP, a JPEG TJpgDec can't read
}

static void PicClear(Pic* p)
{
    p->px = NULL;
    p->px32 = NULL;
    p->w = p->h = 0;
}

// The decoded picture (r its decoding's result) fitted, turned turn quarters, into the box, then freed.
static int FitFree(int r, Pic* dec, int turn, int boxW, int boxH, bool fill, Pic* out, bool deep)
{
    if (r != PIC_OK)
        return r;
    r = Fit(dec, turn, boxW, boxH, fill, out, deep);
    PicFree(dec);
    return r;
}

// The JPEG head's EXIF (the head malloc'ed, for the caller to free); NULL - not read.
static unsigned char* ExifRead(const wchar_t* path, Exif* e)
{
    unsigned char* head = NULL;
    int n = 0;
    if (ReadHead(path, &head, &n) != PIC_OK)
        return NULL;
    ExifParse(head, n, e);
    return head;
}

int PicLoad(const wchar_t* path, int boxW, int boxH, bool fill, int rot, bool exifRot, Pic* out, int* srcW,
            int* srcH, bool deep)
{
    PicClear(out);
    int turn = rot;
    Exif e;
    unsigned char* head = exifRot && IsJpegName(path) ? ExifRead(path, &e) : NULL;
    if (head) {
        turn += ExifTurn(e.orient);
        free(head);
    }
    // needed in the source's orientation: the box turned back; fill needs the box covered, fit inside it
    int bw = turn & 1 ? boxH : boxW, bh = turn & 1 ? boxW : boxH;
    Pic dec = { 0, 0, NULL, NULL };
    int r = Decode(path, bw, bh, fill, &dec, srcW, srcH);
    return FitFree(r, &dec, turn, boxW, boxH, fill, out, deep);
}

int PicLoadMem(const unsigned char* data, int len, int boxW, int boxH, bool fill, Pic* out, bool deep)
{
    PicClear(out);
    Pic dec = { 0, 0, NULL, NULL };
    int r = PIC_FORMAT;
    if (len >= 2 && data[0] == 0xFF && data[1] == 0xD8) {
        JpgSrc s = { INVALID_HANDLE_VALUE, data, (size_t)len, 0, NULL };
        r = JpgDecode(&s, boxW, boxH, fill, &dec, NULL, NULL);
    }
    if (r == PIC_FORMAT)
        r = StbDecodeMem(data, len, &dec, NULL, NULL);
    return FitFree(r, &dec, 0, boxW, boxH, fill, out, deep);
}

int PicFit(const Pic* src, int boxW, int boxH, bool fill, Pic* out, bool deep)
{
    PicClear(out);
    return src->px32 ? Fit(src, 0, boxW, boxH, fill, out, deep) : PIC_FORMAT;
}

// The EXIF thumbnail (the camera's own small JPEG) filling w x h, turned turn quarters.
static int ExifThumb(const Exif* e, int turn, int w, int h, Pic* out)
{
    if (!e->thumb)
        return PIC_FORMAT;
    JpgSrc s = { INVALID_HANDLE_VALUE, e->thumb, (size_t)e->thumbLen, 0, NULL };
    Pic dec = { 0, 0, NULL, NULL };
    int r = JpgDecode(&s, turn & 1 ? h : w, turn & 1 ? w : h, true, &dec, NULL, NULL);
    return FitFree(r, &dec, turn, w, h, true, out, false);
}

int PicThumb(const wchar_t* path, int w, int h, bool exifRot, Pic* out)
{
    PicClear(out);
    int turn = 0;
    Exif e;
    unsigned char* head = IsJpegName(path) ? ExifRead(path, &e) : NULL;
    if (head) {
        turn = exifRot ? ExifTurn(e.orient) : 0;
        int r = ExifThumb(&e, turn, w, h, out);
        free(head);
        if (r == PIC_OK)
            return r;
    }
    Pic dec = { 0, 0, NULL, NULL };
    int r = Decode(path, turn & 1 ? h : w, turn & 1 ? w : h, true, &dec, NULL, NULL);
    return FitFree(r, &dec, turn, w, h, true, out, false);
}

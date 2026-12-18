// vder.h - VestaCore: a few readings of DER (an X.509 certificate), header only, no dependencies: the next element,
// whether a certificate's subjectAltName has an IP address (vhttp: a server by its address - BearSSL checks DNS names
// only). Lengths up to 3 bytes (16 MB), no indefinite ones (DER has none).
#ifndef VDER_H
#define VDER_H

#include <string.h>

struct VDer {   // the bytes left to read
    const unsigned char* p;
    int len;
};

// The next element: its tag and its value; false - none left, or broken (its length past the end).
static inline bool VDerNext(VDer* d, int* tag, VDer* val)
{
    if (d->len < 2)
        return false;
    int n = d->p[1], head = 2;
    if (n & 0x80) {
        int k = n & 0x7F;
        if (k < 1 || k > 3 || d->len < 2 + k)
            return false;
        for (n = 0; head < 2 + k; head++)
            n = n << 8 | d->p[head];
    }
    if (n > d->len - head)
        return false;
    *tag = d->p[0];
    val->p = d->p + head;
    val->len = n;
    d->p += head + n;
    d->len -= head + n;
    return true;
}

// d becomes the value of its next element, when that has the tag `want`.
static inline bool VDerInto(VDer* d, int want)
{
    int tag;
    VDer v;
    if (!VDerNext(d, &tag, &v) || tag != want)
        return false;
    *d = v;
    return true;
}

// The certificate's extensions (their SEQUENCE's contents); false - none.
static inline bool VDerExtensions(const unsigned char* cert, int len, VDer* exts)
{
    VDer d = { cert, len };
    int tag = 0;
    if (!VDerInto(&d, 0x30) || !VDerInto(&d, 0x30))   // Certificate, tbsCertificate
        return false;
    while (tag != 0xA3)                                // its [3] extensions
        if (!VDerNext(&d, &tag, exts))
            return false;
    return VDerInto(exts, 0x30);
}

// The certificate's subjectAltName (the GeneralNames' SEQUENCE's contents); false - none.
static inline bool VDerSan(const unsigned char* cert, int len, VDer* names)
{
    static const unsigned char kSan[] = { 0x55, 0x1D, 0x11 };   // 2.5.29.17
    VDer v, ext, oid;
    int tag;
    if (!VDerExtensions(cert, len, &v))
        return false;
    do {
        if (!VDerNext(&v, &tag, &ext) || !VDerNext(&ext, &tag, &oid))
            return false;
    } while (oid.len != 3 || memcmp(oid.p, kSan, 3));
    do {                                               // (critical: a BOOLEAN first)
        if (!VDerNext(&ext, &tag, names))
            return false;
    } while (tag == 0x01);
    return tag == 0x04 && VDerInto(names, 0x30);
}

// Has the certificate's subjectAltName this IP address (4 bytes IPv4, 16 IPv6; network order)?
static inline bool VDerSanHasIp(const unsigned char* cert, int len, const unsigned char* ip, int ipLen)
{
    VDer names, name;
    int tag;
    if (!VDerSan(cert, len, &names))
        return false;
    while (VDerNext(&names, &tag, &name))
        if (tag == 0x87 && name.len == ipLen && !memcmp(name.p, ip, ipLen))   // [7] iPAddress
            return true;
    return false;
}

#endif

// test_vder.cpp - vder.h on the PC: the next element, the subjectAltName's IP addresses of real certificates
// (test_vder.inc), broken ones refused. Exit code: the failed checks.
#include <stdio.h>
#include <string.h>
#include "vder.h"
#include "test_vder.inc"

static int s_failed, s_checks;

static void Check(bool ok, const char* what)
{
    s_checks++;
    if (!ok) {
        s_failed++;
        printf("FAILED: %s\n", what);
    }
}

static void TestNext()
{
    static const unsigned char b[] = { 0x04, 0x02, 'a', 'b', 0x30, 0x81, 0x01, 0x05, 0x02, 0x82, 0x00, 0x01, 0x07 };
    VDer d = { b, sizeof(b) }, v;
    int tag;
    Check(VDerNext(&d, &tag, &v) && tag == 0x04 && v.len == 2 && v.p == b + 2 && d.len == 9, "next: a short length");
    Check(VDerNext(&d, &tag, &v) && tag == 0x30 && v.len == 1 && v.p[0] == 0x05 && d.len == 5, "next: 0x81 length");
    Check(VDerNext(&d, &tag, &v) && tag == 0x02 && v.len == 1 && v.p[0] == 0x07 && d.len == 0, "next: 0x82 length");
    Check(!VDerNext(&d, &tag, &v), "next: none left");
    static const unsigned char past[] = { 0x04, 0x03, 'a', 'b' };
    VDer p = { past, sizeof(past) };
    Check(!VDerNext(&p, &tag, &v), "next: a length past the end - refused");
    static const unsigned char longer[] = { 0x04, 0x84, 0, 0, 0, 1, 'a' };
    VDer l = { longer, sizeof(longer) };
    Check(!VDerNext(&l, &tag, &v), "next: a length of 4 bytes - refused");
    static const unsigned char indef[] = { 0x30, 0x80, 0, 0 };
    VDer i = { indef, sizeof(indef) };
    Check(!VDerNext(&i, &tag, &v), "next: an indefinite length - refused");
    static const unsigned char cut[] = { 0x04, 0x82, 0x00 };
    VDer c = { cut, sizeof(cut) };
    Check(!VDerNext(&c, &tag, &v), "next: its length cut - refused");
    VDer one = { b, 1 };
    Check(!VDerNext(&one, &tag, &v), "next: a single byte - refused");
    static const unsigned char three[] = { 0x04, 0x83, 0x00, 0x00, 0x01, 'a' };
    VDer t = { three, sizeof(three) };
    Check(VDerNext(&t, &tag, &v) && v.len == 1 && v.p[0] == 'a' && t.len == 0, "next: a length of 3 bytes");
    static const unsigned char zero81[] = { 0x04, 0x81, 0x00 };
    VDer z = { zero81, sizeof(zero81) };
    Check(VDerNext(&z, &tag, &v) && v.len == 0 && z.len == 0, "next: 0x81 0x00 - an empty value, just in");
    static const unsigned char empty[] = { 0x05, 0x00 };
    VDer e = { empty, sizeof(empty) };
    Check(VDerNext(&e, &tag, &v) && tag == 0x05 && v.len == 0 && e.len == 0, "next: an empty value");
}

static void TestSanIp()
{
    static const unsigned char ip[] = { 50, 114, 160, 182 }, other[] = { 50, 114, 160, 183 }, ten[] = { 10, 0, 0, 1 };
    static const unsigned char v6[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
    Check(VDerSanHasIp(kIpCert, sizeof(kIpCert), ip, 4), "san: its IP address");
    Check(!VDerSanHasIp(kIpCert, sizeof(kIpCert), other, 4), "san: another IP address - no");
    Check(!VDerSanHasIp(kDnsCert, sizeof(kDnsCert), ip, 4), "san: DNS names only - no");
    Check(!VDerSanHasIp(kNoSanCert, sizeof(kNoSanCert), ip, 4), "san: no subjectAltName - no");
    Check(VDerSanHasIp(kV6Cert, sizeof(kV6Cert), ten, 4), "san: the IPv4 address after an IPv6 one");
    Check(VDerSanHasIp(kV6Cert, sizeof(kV6Cert), v6, 16), "san: the IPv6 address");
    Check(!VDerSanHasIp(kV6Cert, sizeof(kV6Cert), v6, 4), "san: the first 4 bytes of an IPv6 address - no");
    static const unsigned char crit[] = { 1, 2, 3, 4 };
    Check(VDerSanHasIp(kCritCert, sizeof(kCritCert), crit, 4), "san: a critical subjectAltName");
    Check(!VDerSanHasIp(kIpCert, sizeof(kIpCert) - 1, ip, 4), "san: a certificate cut short - no");
    Check(!VDerSanHasIp(kIpCert, 0, ip, 4), "san: nothing - no");
    unsigned char bad[sizeof(kIpCert)];
    memcpy(bad, kIpCert, sizeof(bad));
    bad[0] = 0x31;
    Check(!VDerSanHasIp(bad, sizeof(bad), ip, 4), "san: not a SEQUENCE - no");
    static const unsigned char noExt[] = { 0x30, 0x05, 0x30, 0x03, 0x02, 0x01, 0x00 };
    Check(!VDerSanHasIp(noExt, sizeof(noExt), ip, 4), "san: no extensions at all - no");
    static const unsigned char tbsNot[] = { 0x30, 0x05, 0x31, 0x03, 0x02, 0x01, 0x00 };
    Check(!VDerSanHasIp(tbsNot, sizeof(tbsNot), ip, 4), "san: its tbsCertificate not a SEQUENCE - no");
    static const unsigned char extNot[] = { 0x30, 0x07, 0x30, 0x05, 0xA3, 0x03, 0x02, 0x01, 0x00 };
    Check(!VDerSanHasIp(extNot, sizeof(extNot), ip, 4), "san: [3] without a SEQUENCE - no");
    static const unsigned char extEmpty[] = { 0x30, 0x06, 0x30, 0x04, 0xA3, 0x02, 0x30, 0x00 };
    Check(!VDerSanHasIp(extEmpty, sizeof(extEmpty), ip, 4), "san: no extension in [3] - no");
    static const unsigned char sanNotOctets[] = { 0x30, 0x0F, 0x30, 0x0D, 0xA3, 0x0B, 0x30, 0x09, 0x30, 0x07,
                                                  0x06, 0x03, 0x55, 0x1D, 0x11, 0x02, 0x00 };
    Check(!VDerSanHasIp(sanNotOctets, sizeof(sanNotOctets), ip, 4), "san: its value not an OCTET STRING - no");
    static const unsigned char sanNoValue[] = { 0x30, 0x0D, 0x30, 0x0B, 0xA3, 0x09, 0x30, 0x07, 0x30, 0x05,
                                                0x06, 0x03, 0x55, 0x1D, 0x11 };
    Check(!VDerSanHasIp(sanNoValue, sizeof(sanNoValue), ip, 4), "san: no value - no");
    static const unsigned char sanIp[] = { 0x30, 0x15, 0x30, 0x13, 0xA3, 0x11, 0x30, 0x0F, 0x30, 0x0D, 0x06, 0x03,
                                           0x55, 0x1D, 0x11, 0x04, 0x06, 0x30, 0x04, 0x87, 0x02, 50, 114 };
    Check(!VDerSanHasIp(sanIp, sizeof(sanIp), ip, 4), "san: a shorter address - no");
}

int main()
{
    TestNext();
    TestSanIp();
    printf("%d checks, %d failed\n", s_checks, s_failed);
    return s_failed;
}

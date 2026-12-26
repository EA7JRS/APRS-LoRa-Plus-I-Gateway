/* Copyright (C) 2026 Manuel - EA7JRS
 * This file is part of APRS LoRa+ iGate. Licensed under the GNU General Public License, version 3 or later.
 *
 * Pruebas en PC de los informes para PSK Reporter, contra el ejemplo de https://pskreporter.info/pskdev.html:
 *   g++ -std=c++17 -Wall -Wextra -I lib/aprs_gate tools/tests/test_psk.cpp lib/aprs_gate/psk_report.cpp -o /tmp/test_psk && /tmp/test_psk
 */
#include "psk_report.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
using namespace PskReport;

static int fails = 0, total = 0;
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }
static uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t be32(const uint8_t* p) { return ((uint32_t)be16(p) << 16) | be16(p + 2); }

int main() {
    ok("locator Madrid", locator(40.4168, -3.7038) == "IN80dk");
    ok("locator Cadiz", locator(36.5298, -6.2927) == "IM66um");
    ok("locator Newington CT", locator(41.7147, -72.7272) == "FN31pr");
    ok("locator none", locator(95, 0) == "" && locator(NAN, 0) == "");
    ok("locator 0 0 (the caller decides it is no position)", locator(0, 0) == "JJ00aa");
    ok("locator wraps at 180", locator(-16.8, 180.1) == "AH03be" && locator(0, 180) == "AJ00aa");
    ok("call ok", validCall("EA7JRS") && validCall("EA8/EA7JRS") && validCall("N1DQ"));
    ok("call bad", !validCall("EA") && !validCall("TEST") && !validCall("12345") && !validCall("EA7 JRS") && !validCall("/EA7JRS"));

    // datagrama con los datos del ejemplo de la especificacion
    Receiver rx; rx.call = "N1DQ"; rx.locator = "FN42hn"; rx.software = "Homebrew v5.6";
    Spot sp[2];
    sp[0].call = "N1DQ";   sp[0].freqHz = 14070567; sp[0].mode = "PSK"; sp[0].time = 1200960084; sp[0].snr = -7;
    sp[1].call = "KB1MBX"; sp[1].freqHz = 14070987; sp[1].mode = "PSK"; sp[1].time = 1200960104; sp[1].snr = 12;
    uint8_t b[512];
    const size_t n = build(b, sizeof(b), rx, sp, 2, false, 1200960114, 1, 0);
    ok("built", n > 0 && n % 4 == 0);
    static const uint8_t hdr[16] = { 0x00,0x0A, 0,0, 0x47,0x95,0x32,0x72, 0,0,0,1, 0,0,0,0 };
    ok("header", memcmp(b, hdr, 2) == 0 && memcmp(b + 4, hdr + 4, 12) == 0 && be16(b + 2) == n);
    // descriptor del receptor: identico byte a byte al de la especificacion (variante sin antena)
    static const uint8_t rxTpl[] = { 0x00,0x03,0x00,0x24,0x99,0x92,0x00,0x03,0x00,0x01, 0x80,0x02,0xFF,0xFF,0x00,0x00,0x76,0x8F,
                                     0x80,0x04,0xFF,0xFF,0x00,0x00,0x76,0x8F, 0x80,0x08,0xFF,0xFF,0x00,0x00,0x76,0x8F, 0x00,0x00 };
    ok("receiver descriptor = spec", memcmp(b + 16, rxTpl, sizeof(rxTpl)) == 0);
    size_t p = 16 + sizeof(rxTpl);
    ok("sender descriptor set", be16(b + p) == 2 && be16(b + p + 4) == 0x9993 && be16(b + p + 6) == 6 && be16(b + p + 2) == 8 + 5 * 8 + 4);
    static const uint8_t f1[] = { 0x80,0x01,0xFF,0xFF,0x00,0x00,0x76,0x8F, 0x80,0x05,0x00,0x04,0x00,0x00,0x76,0x8F };
    ok("sender fields call+freq = spec", memcmp(b + p + 8, f1, sizeof(f1)) == 0);
    p += be16(b + p + 2);
    // registro del receptor: identico al del ejemplo
    static const uint8_t rxRec[] = { 0x99,0x92,0x00,0x20, 0x04,'N','1','D','Q', 0x06,'F','N','4','2','h','n',
                                     0x0D,'H','o','m','e','b','r','e','w',' ','v','5','.','6', 0x00,0x00 };
    ok("receiver record = spec", memcmp(b + p, rxRec, sizeof(rxRec)) == 0);
    p += sizeof(rxRec);
    ok("sender block id", be16(b + p) == 0x9993 && p + be16(b + p + 2) == n);
    const uint8_t* q = b + p + 4;
    ok("spot 1 call", q[0] == 4 && memcmp(q + 1, "N1DQ", 4) == 0);
    ok("spot 1 freq", be32(q + 5) == 14070567 && q[5] == 0x00 && q[6] == 0xD6 && q[7] == 0xB3 && q[8] == 0x27);   // 00 D6 B3 27 como en el ejemplo
    ok("spot 1 snr/mode/source", (int8_t)q[9] == -7 && q[10] == 3 && memcmp(q + 11, "PSK", 3) == 0 && q[14] == 1);
    ok("spot 1 time", be32(q + 15) == 1200960084);
    q += 19;
    ok("spot 2", q[0] == 6 && memcmp(q + 1, "KB1MBX", 6) == 0 && be32(q + 7) == 14070987 && (int8_t)q[11] == 12);

    // con locator y con antena
    Receiver rx2 = rx; rx2.antenna = "Collinear 70 cm";
    sp[0].locator = "IM66um"; sp[1].locator = "IN80dk";
    const size_t n2 = build(b, sizeof(b), rx2, sp, 2, true, 1200960114, 3, 0xDEADBEEF);
    ok("built with locator", n2 > n && n2 % 4 == 0 && be16(b + 2) == n2 && be32(b + 12) == 0xDEADBEEF && be16(b + 16 + 6) == 4);
    ok("too small buffer", build(b, 60, rx, sp, 2, false, 1, 1, 0) == 0);
    Receiver bad = rx; bad.locator = "";
    ok("needs receiver locator", build(b, sizeof(b), bad, sp, 2, false, 1, 1, 0) == 0);

    // cola
    Queue qu(4, 8);
    Spot s; s.call = "ea7abc"; s.freqHz = 432050000; s.mode = "CW"; s.snr = 5; s.locator = "IM76";
    const uint32_t t0 = 1800000000;
    ok("queue add", qu.add(s, t0) && qu.pending() == 1);
    s.snr = 9;
    ok("queue same call merges", !qu.add(s, t0 + 10) && qu.pending() == 1);
    Spot junk = s; junk.call = "TTTT";
    ok("queue rejects junk", !qu.add(junk, t0));
    ok("queue due first time", qu.due(t0 + 11));
    size_t m = qu.take(b, sizeof(b), rx, t0 + 11, 7, 17);
    ok("queue take", m > 0 && qu.pending() == 0 && qu.sequence() == 1);
    ok("queue upper + best snr", memmem(b, m, "EA7ABC", 6) != nullptr && memmem(b, m, "IM76", 4) != nullptr);
    ok("queue hourly dedupe", !qu.add(s, t0 + 600));
    Spot other = s; other.call = "EA7XYZ";
    ok("queue other call", qu.add(other, t0 + 100));
    ok("queue not due before 5 min", !qu.due(t0 + 11 + 316));
    ok("queue due after 5 min + jitter", qu.due(t0 + 11 + 317));
    ok("queue after an hour", qu.add(s, t0 + 11 + 3600));
    Spot band = s; band.freqHz = 144050000;
    ok("queue other band", qu.add(band, t0 + 700));
    ok("queue full", qu.pending() == 3 && qu.add(Spot{"EA1AAA", "", "CW", 432050000, 0, 0}, t0) && !qu.add(Spot{"EA2BBB", "", "CW", 432050000, 0, 0}, t0));
    m = qu.take(b, sizeof(b), rx, t0 + 4000, 7, 0);
    ok("queue mixed locators -> none sent with locator", m > 0 && be16(b + 16 + 36 + 6) == 6 && qu.sequence() == 5);

    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

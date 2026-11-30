/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * Reglas del receptor GNSS (include/gnss_config.h, GNSS_Rules), las mismas que en el tracker APRS LoRa+.
 *   g++ -std=c++17 -Wall -Wextra -Werror -Iinclude tools/tests/test_gnss.cpp -o /tmp/tgn && /tmp/tgn
 */
#include <cstdio>
#include "gnss_config.h"

using namespace GNSS_Rules;

static int total = 0, fails = 0;
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }

int main() {
    ok("default mask valid", m10MaskValid(M10_DEFAULT_MASK));
    ok("default mask is GPS + Galileo + SBAS", M10_DEFAULT_MASK == 35);
    ok("mask builder", mask(true, true, false, false, false, true) == 35 && mask(false, false, true, false, false, false) == 4);
    ok("all on is not valid (BeiDou + GLONASS)", !m10MaskValid(63));
    ok("GPS + Galileo + BeiDou + QZSS + SBAS", m10MaskValid(1 | 2 | 4 | 16 | 32));
    ok("GPS + Galileo + GLONASS", m10MaskValid(1 | 2 | 8));
    ok("BeiDou + GLONASS", !m10MaskValid(4 | 8));
    ok("SBAS without GPS", !m10MaskValid(2 | 32));
    ok("QZSS without GPS", !m10MaskValid(2 | 16));
    ok("only SBAS + QZSS + GPS off", !m10MaskValid(16 | 32));
    ok("Galileo alone", m10MaskValid(2));
    ok("none", !m10MaskValid(0));
    ok("out of range", !m10MaskValid(64));
    ok("pps 100 ms at 1 Hz", ppsLengthUs(100, 1) == 100000);
    ok("pps capped to half the period at 10 Hz", ppsLengthUs(100, 10) == 50000);
    ok("pps 500 ms at 1 Hz", ppsLengthUs(500, 1) == 500000);
    ok("pps bad values", ppsLengthUs(0, 0) == 1000);
    ok("rate floor", m10RateMs(200) == 1000 && m10RateMs(500) == 1000);
    ok("rate kept", m10RateMs(2000) == 2000 && m10RateMs(10000) == 10000);
    ok("rate ceiling", m10RateMs(60000) == 10000);
    ok("key sizes", keySize(0x1031001F) == 1 && keySize(0x20110021) == 1 && keySize(0x30210001) == 2 && keySize(0x40050024) == 4);
    // UBX-CFG-VALSET de CFG-UART1-BAUDRATE = 115200 (RAM + BBR): clase 06, id 8A, longitud 12
    const unsigned char msg[] = {0x06, 0x8A, 0x0C, 0x00, 0x00, 0x03, 0x00, 0x00, 0x01, 0x00, 0x52, 0x40, 0x00, 0xC2, 0x01, 0x00};
    unsigned char a, b;
    ubxChecksum(msg, sizeof(msg), a, b);
    unsigned char ra = 0, rb = 0;
    for (unsigned char c : msg) { ra = (unsigned char)(ra + c); rb = (unsigned char)(rb + ra); }
    ok("ubx checksum", a == ra && b == rb && a == 0xF5 && b == 0xBB);     // F5 BB: calculado aparte (Python)
    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

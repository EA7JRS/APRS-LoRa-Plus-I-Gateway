/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * APRS FSK: anchos del SX126x y velocidades del ecosistema.
 *   g++ -std=c++17 -O2 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_fsk_params.cpp -o /tmp/test_fsk_params && /tmp/test_fsk_params
 */
#include <stdio.h>
#include "fsk_params.h"

static int fails = 0, checks = 0;
static void eq(long got, long want, const char* what) {
    checks++;
    if (got != want) { fails++; printf("FALLO %s: %ld (esperado %ld)\n", what, got, want); }
}

int main() {
    for (long b : FskParams::RX_BWS) eq(FskParams::snapRxBw(b), b, "ancho admitido sin cambio");
    eq(FskParams::snapRxBw(39000), 39000, "39 kHz de serie");
    eq(FskParams::snapRxBw(20000), 19500, "20 kHz -> 19,5");
    eq(FskParams::snapRxBw(25000), 23400, "25 kHz -> 23,4");
    eq(FskParams::snapRxBw(40000), 39000, "40 kHz -> 39");
    eq(FskParams::snapRxBw(1000), 4800, "por debajo -> 4,8");
    eq(FskParams::snapRxBw(900000), 467000, "por encima -> 467");
    eq(FskParams::snapRxBw(21450), 23400, "a igual distancia, el mas ancho");
    const FskParams::Rate* r = FskParams::rate(4800);
    eq(r != nullptr, 1, "4800 existe");
    if (r) { eq(r->deviationHz, 1200, "4800 desviacion"); eq(r->rxBwHz, 14600, "4800 ancho"); eq(FskParams::snapRxBw(r->rxBwHz), r->rxBwHz, "4800 ancho admitido"); }
    r = FskParams::rate(9600);
    eq(r != nullptr, 1, "9600 existe");
    if (r) { eq(r->deviationHz, 3000, "9600 desviacion"); eq(r->rxBwHz, 39000, "9600 ancho"); }
    eq(FskParams::rate(1200) == nullptr, 1, "1200 no es del ecosistema");
    printf("test_fsk_params: %d comprobaciones, %d fallos\n", checks, fails);
    return fails ? 1 : 0;
}

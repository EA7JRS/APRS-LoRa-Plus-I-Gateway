/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * Correccion de frecuencia en ppm (include/freq_corr.h).
 *   g++ -std=c++17 -Wall -Wextra -Werror -Iinclude tools/tests/test_freq.cpp -o /tmp/tfq && /tmp/tfq
 */
#include <cstdio>
#include <cmath>
#include "freq_corr.h"

using namespace FreqCorr;

static int total = 0, fails = 0;
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }

int main() {
    ok("no correction", correctedHz(433775000L, 0.0) == 433775000u);
    ok("+1 ppm at 433.775 MHz is +434 Hz", correctedHz(433775000L, 1.0) == 433775434u);
    ok("-1 ppm at 433.775 MHz is -434 Hz", correctedHz(433775000L, -1.0) == 433774566u);
    ok("+1.234 ppm", correctedHz(433775000L, 1.234) == 433775535u);
    ok("0.001 ppm steps are under half a hertz at 70 cm", correctedHz(433775000L, 0.001) == 433775000u && correctedHz(433775000L, 0.002) == 433775001u);
    ok("+50 ppm at 915 MHz", correctedHz(915000000L, 50.0) == 915045750u);
    ok("calculator: carrier 520 Hz high at 433.775 MHz", fabs(ppmFromError(520.0, 433.775) + 1.19878) < 1e-4);
    ok("calculator: carrier low gives positive ppm", ppmFromError(-300.0, 432.5) > 0);
    ok("calculator: no frequency", ppmFromError(100.0, 0.0) == 0.0);
    // medir, aplicar y volver a medir: un oscilador 1,2 ppm alto queda corregido a menos de un hercio
    const double trueErrPpm = 1.2, nominal = 433775000.0;
    const double measured = nominal * (1.0 + trueErrPpm / 1e6);
    const double ppm = round(ppmFromError(measured - nominal, nominal / 1e6) * 1000.0) / 1000.0;
    const double after = (double)correctedHz((long)nominal, ppm) * (1.0 + trueErrPpm / 1e6);
    ok("measure, apply, measure again: under 1 Hz left", fabs(after - nominal) < 1.0);
    // ajuste fino del SX126x: lo que queda en el sintetizador esta a menos de un paso (0,954 Hz) de lo pedido
    bool fine = true;
    for (uint32_t hz = 433775000u; hz < 433775600u; hz += 7) { const double d = (double)hz - sx126xActualHz(hz); if (d < 0 || d >= 0.954) fine = false; }
    ok("SX126x register within one PLL step (0.954 Hz)", fine);
    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

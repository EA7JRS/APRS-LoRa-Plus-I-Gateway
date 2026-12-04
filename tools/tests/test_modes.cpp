/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Modos de recepcion: plan, orden de escaneo y perfiles LoRa.
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_modes.cpp lib/aprs_gate/rx_modes.cpp -o test_modes && ./test_modes
 */
#include <stdio.h>
#include <string>
#include "rx_modes.h"

using namespace RxModes;
static int ok = 0, bad = 0;
#define CHECK(name, cond) do { if (cond) ok++; else { bad++; printf("FALLO %s\n", name); } } while (0)

static std::string run(Scheduler& s, int steps) {
    std::string r = name(s.current());
    for (int i = 0; i < steps; i++) { r += ","; r += name(s.advance()); }
    return r;
}

int main() {
    const uint32_t ALL = (1u << LORA1) | (1u << LORA2) | (1u << FSK) | (1u << AIS);

    CHECK("nombres", std::string(name(FSK)) == "fsk" && idOf("ais") == AIS && idOf("x") == -1 && idOf(nullptr) == -1 && std::string(name(99)) == "");
    CHECK("formatos", std::string(format(LORA2)) == "lora" && std::string(format(AIS)) == "ais" && std::string(format(FSK)) == "fsk");
    CHECK("aprs", isAprs(LORA1) && isAprs(FSK) && isAprs(AIS) && !isAprs(CW) && !isAprs(SSDV));

    Plan p = defaults();
    CHECK("de serie fijo", activeCount(p) == 1 && p.on[LORA1] && p.mainId == LORA1);
    Scheduler s; s.start(p);
    CHECK("fijo no cambia", s.dwellMs() == 0 && s.advance() == LORA1 && s.current() == LORA1);

    // modos que el equipo no admite
    p = defaults(); p.on[FSK] = true; p.on[CW] = true; p.on[SSDV] = true; p.mainId = FSK;
    normalize(p, (1u << LORA1) | (1u << LORA2) | (1u << AIS));
    CHECK("sin FSK ni CW ni SSDV", !p.on[FSK] && !p.on[CW] && !p.on[SSDV] && p.mainId == LORA1 && activeCount(p) == 1);

    // ninguno activo
    p = defaults(); p.on[LORA1] = false; normalize(p, ALL);
    CHECK("al menos uno", p.on[LORA1] && p.mainId == LORA1);

    // solo FSK
    p = defaults(); p.on[LORA1] = false; p.on[FSK] = true; p.mainId = LORA1; normalize(p, ALL);
    CHECK("solo FSK", activeCount(p) == 1 && p.mainId == FSK);
    s.start(p);
    CHECK("solo FSK fijo", s.current() == FSK && s.dwellMs() == 0);

    // tiempos
    p = defaults(); p.dwellSec[LORA1] = 0; p.dwellSec[FSK] = 99999; normalize(p, ALL);
    CHECK("tiempos acotados", p.dwellSec[LORA1] == MIN_DWELL && p.dwellSec[FSK] == MAX_DWELL);

    // escaneo en orden
    p = defaults(); p.on[FSK] = true; p.on[AIS] = true; p.returnMain = false; normalize(p, ALL);
    s.start(p);
    CHECK("orden", run(s, 6) == "lora1,fsk,ais,lora1,fsk,ais,lora1");
    CHECK("tiempo del modo", s.dwellMs() == 20000u);

    // volviendo al principal
    p.returnMain = true; s.start(p);
    CHECK("vuelve al principal", run(s, 8) == "lora1,fsk,lora1,ais,lora1,fsk,lora1,ais,lora1");

    // principal distinto del primero
    p.mainId = AIS; s.start(p);
    CHECK("principal AIS", run(s, 6) == "ais,lora1,ais,fsk,ais,lora1,ais");
    p.returnMain = false; s.start(p);
    CHECK("principal AIS en orden", run(s, 4) == "ais,lora1,fsk,ais,lora1");

    // dos modos
    p = defaults(); p.on[LORA2] = true; p.returnMain = true; normalize(p, ALL); s.start(p);
    CHECK("dos modos", run(s, 4) == "lora1,lora2,lora1,lora2,lora1");
    s.advance();
    CHECK("tiempo del secundario", s.dwellMs() == 8000u);

    // el principal no puede ser CW si hay un modo APRS
    p = defaults(); p.on[CW] = true; p.mainId = CW; normalize(p, ALL | (1u << CW));
    CHECK("principal APRS", p.mainId == LORA1 && p.on[CW]);
    s.start(p);
    CHECK("escaneo con CW", run(s, 4) == "lora1,cw,lora1,cw,lora1");
    p = defaults(); p.on[LORA1] = false; p.on[CW] = true; normalize(p, ALL | (1u << CW));
    CHECK("solo CW", p.mainId == CW && activeCount(p) == 1);

    // perfiles LoRa
    const Lora m = { 433775000L, 12, 5, 125000L };
    Lora l = loraOf(LORA1, m);
    CHECK("lora1", l.freqHz == 433775000L && l.sf == 12 && l.cr4 == 5 && l.bwHz == 125000L);
    l = loraOf(LORA2, m);
    CHECK("lora2", l.freqHz == 434855000L && l.sf == 9 && l.cr4 == 7 && l.bwHz == 125000L);
    l = loraOf(AIS, m);
    CHECK("ais", l.freqHz == 433775000L && l.sf == 9 && l.cr4 == 5 && l.bwHz == 125000L);
    const Lora us = { 915000000L, 12, 5, 125000L };
    CHECK("ais sigue al principal", loraOf(AIS, us).freqHz == 915000000L);

    printf(bad ? "%d FALLOS\n" : "%d comprobaciones correctas\n", bad ? bad : ok);
    return bad ? 1 : 0;
}

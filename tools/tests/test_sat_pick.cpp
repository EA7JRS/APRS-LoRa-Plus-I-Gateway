/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Eleccion de los satelites que el iGate puede escuchar, con bloques reales del archivo de datos del tracker.
 *   g++ -O2 -std=c++17 -Ilib/sat_core tools/tests/test_sat_pick.cpp lib/sat_core/sat_core.cpp lib/sat_core/SGP4.cpp -o t && ./t
 */
#include <stdio.h>
#include <string>
#include "sat_pick.h"

static int ok = 0, bad = 0;
#define CHECK(name, cond) do { if (cond) ok++; else { bad++; printf("FALLO %s\n", name); } } while (0)

static const char* CROCUBE =
    "S|62394|CROCUBE|U\n"
    "1 62394U 24247T   26337.16674165  .00068004  00000+0  68389-3 0  9994\n"
    "2 62394  44.9682  17.2751 0010244  10.4188 349.6919 15.64550880109659\n"
    "T|436775000|436775000|436775000|436775000|GFSK|9600|0|Mode U/U - GFSK9k6 - Digi\n"
    "T|0|0|436775000|436775000|GFSK|9600|0|Mode U - GFSK9k6 - AX.25 \n";
static const char* KOSTKA =
    "S|69935|KOSTKA|U\n"
    "1 69935U 26156BU  26337.95778897  .00002079  00000+0  20488-3 0  9995\n"
    "2 69935  97.7378 235.9623 0010656  24.9300 335.2432 14.93068617 22327\n"
    "T|0|0|436870000|436870000|GFSK|9600|0|KOSTKA UHF AX.25\n"
    "T|0|0|436870000|436870000|CW|0|0|KOSTKA UHF CW\n";
static const char* ISS =
    "S|25544|ISS (ZARYA)|V\n"
    "1 25544U 98067A   26337.50000000  .00010000  00000+0  18000-3 0  9990\n"
    "2 25544  51.6400 100.0000 0005000  50.0000 310.0000 15.50000000100000\n"
    "T|145825000|145825000|145825000|145825000|AFSK|1200|0|APRS digipeater\n";

int main() {
    SatCore::Block b;
    CHECK("lee CROCUBE", SatCore::parseBlock(CROCUBE, strlen(CROCUBE), b) > 0 && b.txCount == 2);
    int i = SatPick::pick(b, "");
    CHECK("CROCUBE entra por digipeater", i == 0 && b.tx[i].dnLo == 436775000LL);
    char out[400];
    const int n = SatPick::formatBlock(b, i, out, sizeof(out));
    SatCore::Block again;
    CHECK("bloque reducido se relee", n > 0 && n < (int)sizeof(out) && SatCore::parseBlock(out, (size_t)n, again) > 0 && again.noradId == 62394 &&
          again.txCount == 1 && again.tx[0].dnLo == 436775000LL && again.tx[0].baud == 9600 && std::string(again.name) == "CROCUBE" && std::string(again.line2) == std::string(b.line2));
    SatCore::Sat s;
    CHECK("TLE valido tras releer", SatCore::parseTle(again.name, again.line1, again.line2, s) && s.valid);

    CHECK("CROCUBE fuera si se ignora", SatPick::pick(b, "", "FORESAIL, crocube") == -1 && SatPick::pick(b, "", "FORESAIL") == 0);
    CHECK("lee KOSTKA", SatCore::parseBlock(KOSTKA, strlen(KOSTKA), b) > 0);
    CHECK("KOSTKA no entra sola", SatPick::pick(b, "") == -1);
    CHECK("KOSTKA entra si se nombra", SatPick::pick(b, "lasarsat, kostka") == 0);
    CHECK("otra lista no", SatPick::pick(b, "MARINA") == -1);
    CHECK("palabra corta no cuenta", SatPick::pick(b, "KO") == -1);

    CHECK("lee ISS", SatCore::parseBlock(ISS, strlen(ISS), b) > 0);
    CHECK("ISS fuera (AFSK 1200 en 2 m)", SatPick::pick(b, "ISS") == -1);

    SatCore::Transmitter t = {};
    t.dnLo = t.dnHi = 436500000LL; t.baud = 9600; snprintf(t.mode, sizeof(t.mode), "GMSK");
    CHECK("GMSK vale", SatPick::receivable(t));
    t.baud = 4800;      CHECK("4800 no", !SatPick::receivable(t));
    t.baud = 9600; t.dnHi = 436530000LL; CHECK("transpondedor lineal no", !SatPick::receivable(t));
    t.dnLo = t.dnHi = 401500000LL; CHECK("fuera de 70 cm no", !SatPick::receivable(t));
    t.dnLo = t.dnHi = 436500000LL; snprintf(t.mode, sizeof(t.mode), "BPSK"); CHECK("BPSK no", !SatPick::receivable(t));

    printf(bad ? "%d FALLOS\n" : "%d comprobaciones correctas\n", bad ? bad : ok);
    return bad ? 1 : 0;
}

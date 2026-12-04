/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Balizas CW con locator: del texto al aviso y al objeto APRS, y la cadena entera con el decodificador Morse.
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_cw_spot.cpp lib/aprs_gate/cw_spot.cpp lib/aprs_gate/cw_morse.cpp -o t && ./t
 */
#include <stdio.h>
#include <math.h>
#include <string>
#include "cw_spot.h"
#include "cw_morse.h"

static int ok = 0, bad = 0;
#define CHECK(name, cond) do { if (cond) ok++; else { bad++; printf("FALLO %s\n", name); } } while (0)

// Texto -> manipulacion -> niveles de senal -> envolvente -> decodificador, muestreando cada stepMs
struct Sim { uint32_t now = 0; bool on = false; };
static std::string roundTrip(const char* text, uint8_t wpm, uint32_t stepMs, float sigDbm, float noiseDbm) {
    struct Ev { uint32_t t; bool on; };
    static Ev ev[4096]; static int n; n = 0;
    Sim sim;
    CWMorse::Hooks h;
    h.ctx = &sim;
    h.key = [](void* c, bool on) { Sim* s = (Sim*)c; if (n < 4096) ev[n++] = { s->now, on }; s->on = on; };
    h.wait = [](void* c, uint32_t ms) { ((Sim*)c)->now += ms; return true; };
    h.progress = nullptr;
    CWMorse::send(text, wpm, h);
    const uint32_t end = sim.now + 3000;
    CWMorse::Envelope env; env.begin();
    CWMorse::Decoder dec; dec.begin(wpm, true);
    std::string out;
    bool keyed = false, carrier = false; int idx = 0; uint32_t seed = 12345;
    for (uint32_t t = 0; t < end; t += stepMs) {
        while (idx < n && ev[idx].t <= t) carrier = ev[idx++].on;
        seed = seed * 1664525u + 1013904223u;
        const float jitter = ((seed >> 16) & 0xFF) / 255.0f * 3.0f - 1.5f;         // +-1,5 dB de ruido en la medida
        const bool k = env.update((carrier ? sigDbm : noiseDbm) + jitter);
        if (k != keyed) { keyed = k; if (k) dec.keyDown(t); else dec.keyUp(t); }
        const char c = dec.tick(t);
        if (c) out += c;
    }
    return out;
}

int main() {
    CwSpot::Spot s;
    CHECK("baliza con DE", CwSpot::find("VVV DE ED7YAA IM76HR", s) && s.call == "ED7YAA" && s.locator == "IM76HR");
    CHECK("centro del cuadro", fabs(s.lat - 36.7292) < 0.001 && fabs(s.lon - (-5.375)) < 0.001);
    CHECK("locator de 4", CwSpot::find("CQ DE EA7ABC IM76 K", s) && s.call == "EA7ABC" && s.locator == "IM76" && fabs(s.lat - 36.5) < 1e-9 && fabs(s.lon + 5.0) < 1e-9);
    CHECK("sin DE", CwSpot::find("EA7ABC IM76HR", s) && s.call == "EA7ABC");
    CHECK("la ultima", CwSpot::find("DE EA1AAA IN70AA DE EA7BBB IM76HR", s) && s.call == "EA7BBB");
    CHECK("sin locator", !CwSpot::find("VVV DE ED7YAA TEST", s));
    CHECK("sin indicativo", !CwSpot::find("IM76HR", s));
    CHECK("vacio", !CwSpot::find("", s));

    CwSpot::Dedupe d(600000);
    CHECK("primera vez", d.accept("ED7YAA", 1000));
    CHECK("repetida", !d.accept("ED7YAA", 5000));
    CHECK("otra estacion", d.accept("EA7ABC", 6000));
    CHECK("pasado el tiempo", d.accept("ED7YAA", 601001));
    CHECK("otra vez repetida", !d.accept("ED7YAA", 700000));
    CwSpot::Dedupe d2(1000);
    for (int i = 0; i < 20; i++) { char c[8]; snprintf(c, sizeof(c), "EA%dAA", i); d2.accept(c, 10); }
    CHECK("tabla llena no falla", d2.accept("EA99ZZ", 20));

    CHECK("latitud", CwSpot::aprsLat(36.53) == "3631.80N" && CwSpot::aprsLat(-33.45) == "3327.00S" && CwSpot::aprsLat(0) == "0000.00N");
    CHECK("longitud", CwSpot::aprsLon(-6.2825) == "00616.95W" && CwSpot::aprsLon(151.2) == "15112.00E");
    CHECK("redondeo de minutos", CwSpot::aprsLat(36.99999) == "3700.00N" && CwSpot::aprsLon(-5.99999) == "00600.00W");

    CwSpot::find("VVV DE ED7YAA IM76HR", s);
    const std::string o = CwSpot::object(s, 10, 15, 30, 432050000L, -118, 18);
    CHECK("objeto", o == ";CW-ED7YAA*101530h3643.75N/00522.50Wm CW 432.050 IM76HR -118dBm 18wpm");
    CwSpot::Spot longCall = { "EA7/DL1ABC", "IM76", 36.5, -5.0 };
    CHECK("nombre de 9", CwSpot::object(longCall, 0, 0, 0, 144400000L, -100, 12).substr(0, 11) == ";CW-EA7/DL*");
    CwSpot::Spot shortCall = { "G1A", "IO91", 51.5, -1.0 };
    CHECK("nombre relleno", CwSpot::object(shortCall, 1, 2, 3, 432400000L, -90, 20).substr(0, 11) == ";CW-G1A   *");

    // la cadena entera: una baliza a 18 ppm, muestreada cada 4 ms, 20 dB sobre el ruido
    std::string rx = roundTrip("VVV DE ED7YAA IM76HR", 18, 4, -100.0f, -120.0f);
    CHECK("decodifica a 18 ppm", CwSpot::find(rx, s) && s.call == "ED7YAA" && s.locator == "IM76HR");
    rx = roundTrip("VVV DE ED7YAA IM76HR", 12, 4, -108.0f, -120.0f);
    CHECK("decodifica a 12 ppm con 12 dB", CwSpot::find(rx, s) && s.call == "ED7YAA" && s.locator == "IM76HR");
    rx = roundTrip("VVV DE ED7YAA IM76HR", 25, 4, -100.0f, -120.0f);
    CHECK("decodifica a 25 ppm", CwSpot::find(rx, s) && s.call == "ED7YAA" && s.locator == "IM76HR");
    rx = roundTrip("VVV DE ED7YAA IM76HR", 18, 10, -100.0f, -120.0f);
    CHECK("muestreo cada 10 ms a 18 ppm", CwSpot::find(rx, s) && s.call == "ED7YAA" && s.locator == "IM76HR");
    if (bad) printf("ultimo texto: [%s]\n", rx.c_str());

    printf(bad ? "%d FALLOS\n" : "%d comprobaciones correctas\n", bad ? bad : ok);
    return bad ? 1 : 0;
}

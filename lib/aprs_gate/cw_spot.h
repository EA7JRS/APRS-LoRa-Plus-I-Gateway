/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Balizas CW con locator: del texto decodificado ("VVV DE ED7YAA IM76HR") a un aviso con indicativo y locator, sin
 * repetir la misma estacion antes de tiempo, y su objeto APRS para el mapa y APRS-IS. C++ puro, sin Arduino.
 */
#ifndef CW_SPOT_H_
#define CW_SPOT_H_

#include <stdint.h>
#include <string>

namespace CwSpot {

    struct Spot { std::string call, locator; double lat, lon; };

    // Ultima pareja indicativo + locator del texto. false si no hay locator o no hay indicativo
    bool find(const std::string& text, Spot& out);

    // La misma estacion no se vuelve a anunciar hasta pasado un tiempo
    class Dedupe {
    public:
        explicit Dedupe(uint32_t holdMs = 10UL * 60UL * 1000UL) : hold(holdMs) {}
        bool accept(const std::string& call, uint32_t nowMs);
    private:
        static const int N = 8;
        struct Entry { std::string call; uint32_t at; bool used; };
        Entry    e[N] = {};
        uint32_t hold;
        int      next = 0;
    };

    // "DDMM.mmN" / "DDDMM.mmW"
    std::string aprsLat(double lat);
    std::string aprsLon(double lon);

    // Objeto APRS de la baliza, con hora HHMMSS en UTC: ";CW-ED7YAA*101530h3640.00N/00550.00Wm CW 432.050 IM76HR -118dBm 18wpm"
    // El nombre del objeto son 9 caracteres ("CW-" + indicativo, recortado o rellenado con espacios).
    std::string object(const Spot& s, int hour, int minute, int second, long freqHz, int rssiDbm, int wpm);

}

#endif

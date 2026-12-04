/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Lector de los datagramas UDP de WSJT-X (NetworkMessage, esquemas 2 y 3): Status (frecuencia y modo), Decode (FT8,
 * FT4, FST4W...) y WSPRDecode. De cada decodificacion sale, si lo lleva, la estacion que emite y su locator.
 * Solo lee: no contesta a WSJT-X. C++ puro, sin Arduino.
 */
#ifndef WSJTX_UDP_H_
#define WSJTX_UDP_H_

#include <stddef.h>
#include <stdint.h>
#include <string>

namespace WsjtxUdp {

    constexpr uint16_t DEFAULT_PORT = 2237;

    struct Spot {
        std::string call, locator, mode;    // mode: "FT8", "FT4", "WSPR", "FST4W"...
        int      snr      = 0;
        uint64_t freqHz   = 0;              // frecuencia de la senal (dial + desplazamiento); 0 si aun no se sabe el dial
        int      powerDbm = -1;             // WSPR / FST4W; -1 = no lo dice
        uint32_t msOfDay  = 0;              // hora UTC de la decodificacion
    };

    // Mensaje de FT8 / FT4 / FST4W -> estacion que emite y su locator. false si el mensaje no lleva locator
    // ("CQ EA7JRS IM67", "CQ DX EA7JRS IM67", "EA1ABC EA7JRS IM67", "EA7JRS IM67 20" de FST4W; no "... RR73" ni informes)
    bool parseMessage(const std::string& message, std::string& call, std::string& locator, int& powerDbm);

    bool isLocator4(const std::string& s);      // "IM67"; "RR73" no cuenta
    bool looksLikeCall(const std::string& s);

    // Lista de indicativos separados por comas o espacios; compara el indicativo base (sin /P ni sufijos de SSID)
    bool inList(const std::string& call, const std::string& list);

    // Estado por emisor: recuerda la frecuencia y el modo del ultimo Status para ponerlos en las decodificaciones
    class Reader {
    public:
        // true si el datagrama es una decodificacion nueva con estacion y locator (queda en out)
        bool feed(const uint8_t* data, size_t len, Spot& out);
        uint64_t dialHz() const { return dial; }
        const std::string& mode() const { return statusMode; }
        uint32_t datagrams() const { return count; }    // datagramas de WSJT-X validos recibidos
    private:
        uint64_t    dial = 0;
        std::string statusMode;
        uint32_t    count = 0;
    };

}

#endif

/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 *
 * APRS LoRa+ iGate is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
 * later version. See <https://www.gnu.org/licenses/>.
 *
 * Digipeater autonomo (sin WiFi ni Internet) para placas pequenas como la FakeTec (nRF52840 + SX1262 / SX1268):
 * configuracion en texto "clave=valor", consola de ordenes por el puerto serie, baliza propia y las reglas de
 * digipeater de aprs_gate. Sin Arduino: se prueba en el PC (tools/tests/test_node.cpp).
 */
#ifndef DIGI_NODE_H_
#define DIGI_NODE_H_

#include <stdint.h>
#include <string>
#include <vector>
#include "aprs_gate.h"

namespace DigiNode {

    struct Config {
        std::string callsign    = "NOCALL-1";
        std::string validated;                      // indicativo validado con DMR ID / CCS7 (sin SSID) y su identificador
        uint32_t    dmrId       = 0;
        double      lat         = 0.0, lon = 0.0;
        std::string comment     = "APRS LoRa+ Digi";
        std::string beaconPath;                     // estacion fija: vacia o WIDE2-1
        int         beaconMin   = 30;               // 0 = sin baliza
        bool        symAuto     = true;
        std::string symbol      = "L#";             // tabla u overlay + simbolo
        long        freqHz      = 433775000L;
        int         sf          = 12, cr = 5;
        long        bwHz        = 125000L;
        int         power       = 20;
        double      ppm         = 0.0;              // correccion del oscilador
        double      tcxoV       = 1.8;              // HT-RA62: 1.8; RA-01S / RA-01SH (cristal): 0
        int         region      = 0;                // region IARU; 0 = automatica por la posicion
        int         mode        = AprsGate::DIGI_WIDE;
        int         maxN        = 2;
        bool        directOnly  = true;
        bool        trapExcess  = true;
        std::string aliases;                        // separados por comas
        int         dupeSec     = 30;
        int         perMinute   = 20;               // repeticiones por minuto; 0 = sin limite
        bool        cad         = true;
        bool        wdt         = true;             // vigilancia: reinicia el equipo si el programa se queda colgado
        int         rxwdMin     = 60;               // minutos sin oir nada tras los que se reinicia la radio; 0 = nunca
        bool        sleep       = true;             // el procesador duerme entre paquetes
    };

    // Texto "clave=valor" (una por linea), para guardar y para la orden "show"
    std::string serialize(const Config& c);
    void        load(Config& c, const std::string& text);                               // claves desconocidas y valores no validos se saltan
    bool        set(Config& c, const std::string& key, const std::string& value, std::string& error);

    int         region(const Config& c);                                                // la elegida o la de la posicion (sin posicion, la 1)
    bool        hasPosition(const Config& c);
    bool        callsignOk(const Config& c);                                            // formato valido y no es NOCALL
    bool        validated(const Config& c);                                             // el indicativo configurado es el validado
    bool        mayTransmit(const Config& c);                                           // indicativo correcto y validado
    std::vector<std::string> problems(const Config& c);                                 // lo que impide emitir o conviene revisar

    std::string autoSymbol(const Config& c);                                            // el que toca por el modo de digipeater
    std::string symbolInUse(const Config& c);
    std::string positionField(double lat, double lon, char table, char symbol);         // "DDMM.mmN/DDDMM.mmW#"
    std::string beacon(const Config& c, const std::string& tocall);                     // "" si no hay posicion o indicativo
    AprsGate::DigiConfig digiConfig(const Config& c);

    struct Stats { uint32_t rx = 0, repeated = 0, dupes = 0, limited = 0, notForMe = 0, invalid = 0, beacons = 0; };

    class Engine {
    public:
        // Trama recibida (TNC2). Devuelve el paquete a emitir o "" con el motivo en why.
        std::string onPacket(const Config& c, const std::string& tnc2, uint32_t nowMs, const char** why = nullptr);
        bool        beaconDue(const Config& c, uint32_t nowMs) const;
        void        beaconSent(uint32_t nowMs) { lastBeaconMs = nowMs; beaconEver = true; stats.beacons++; }
        void        forceBeacon() { beaconEver = false; }
        Stats       stats;
    private:
        AprsGate::DupeCache     dupes{48};
        AprsGate::RateLimiter   limiter{32};
        uint32_t                lastBeaconMs = 0;
        bool                    beaconEver   = false;
    };

    // Consola: una linea de orden. Lo que tiene que hacer el equipo queda en Action.
    struct Action { bool save = false, reboot = false, beaconNow = false, factory = false, radio = false, state = false; int carrierS = 0; };   // state: el equipo anade su estado (reinicios, radio)
    std::string command(Config& c, Engine& e, const std::string& line, Action& action, const char* version);
}

#endif

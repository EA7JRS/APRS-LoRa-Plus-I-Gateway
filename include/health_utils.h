/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Salud del equipo desatendido: vigilancia (watchdog) del bucle principal, causa del ultimo reinicio y memoria.
 */
#ifndef HEALTH_UTILS_H_
#define HEALTH_UTILS_H_

#include <Arduino.h>
#include <ArduinoJson.h>

namespace Health {

    static const uint32_t WDT_TIMEOUT_S = 60;   // cubre la espera del CAD (10 s) y una emision larga en SF12 (unos 9 s)

    void        begin();                        // al arrancar: anota la causa del reinicio
    void        startWatchdog();                // al final de setup(): el bucle principal queda vigilado
    void        feedWatchdog();                 // en esperas largas dentro del bucle (no hace nada fuera de el)
    bool        watchdogActive();
    const char* resetReason();                  // clave corta: "poweron", "sw", "panic", "taskwdt", "brownout"...
    void        toJson(JsonObject obj);         // para status.json

}

#endif

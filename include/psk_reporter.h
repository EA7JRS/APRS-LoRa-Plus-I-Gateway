/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Pasarela a PSK Reporter: las balizas CW decodificadas (indicativo y, si lo dan, locator) se envian como informes
 * de recepcion a report.pskreporter.info por UDP, agrupadas cada cinco minutos (lib/aprs_gate/psk_report.h).
 */
#ifndef PSK_REPORTER_H_
#define PSK_REPORTER_H_

#include <Arduino.h>

namespace PSK_Reporter {

    // Estacion oida. Solo se guarda si la pasarela esta activa y el reloj esta en hora (NTP o GPS).
    bool addSpot(const String& callsign, const String& locator, uint32_t freqHz, int snrDb, const char* mode = "CW");
    void loop();                    // envia cuando toca
    uint32_t reported();            // informes enviados desde el arranque
    uint32_t pending();

}

#endif

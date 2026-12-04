/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Escucha por UDP lo que decodifica un WSJT-X de la red (FT8, FT4, WSPR, FST4W) y muestra en el Panel las balizas de
 * los trackers: las del indicativo de la estacion y las de la lista de indicativos de la WebUI. En WSJT-X:
 * Settings > Reporting > UDP Server = la IP de este equipo (o una direccion multicast) y el puerto. Solo escucha.
 */
#ifndef WSJTX_UTILS_H_
#define WSJTX_UTILS_H_

#include <Arduino.h>

namespace WSJTX_Utils {

    void    loop();
    String  listJson();         // estaciones oidas, la mas reciente primero
    uint32_t datagrams();       // datagramas de WSJT-X recibidos desde el arranque
    uint32_t lastSeenSec();     // segundos desde el ultimo datagrama (0xFFFFFFFF = ninguno)
    uint64_t dialHz();
    String  mode();

}

#endif

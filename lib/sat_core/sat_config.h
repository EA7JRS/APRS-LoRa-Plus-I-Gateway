/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * El nucleo de satelites (sat_core, copia del tracker APRS LoRa+) solo se compila en las placas con recepcion por
 * satelite (HAS_SAT_RX: 8 MB de flash o mas y radio SX1262 / SX1268) y en las pruebas del PC.
 */
#ifndef SAT_CONFIG_H_
#define SAT_CONFIG_H_

#if !defined(ARDUINO) || defined(HAS_SAT_RX)
    #define HAS_SAT
#endif

#endif

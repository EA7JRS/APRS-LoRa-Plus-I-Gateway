/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Digipeaters APRS / AX.25 de satelite con bajada en 70 cm a 9600 bd (placas con HAS_SAT_RX: 8 MB de flash o mas y
 * radio SX1262 / SX1268). El equipo descarga los datos orbitales, calcula los pasos sobre la estacion y, mientras un
 * satelite esta por encima de la elevacion elegida, pone la radio en su bajada corrigiendo el Doppler. Solo recibe.
 */
#ifndef SAT_GATE_H_
#define SAT_GATE_H_

#include <Arduino.h>

namespace SAT_Gate {

    bool    available();        // este firmware lleva la recepcion por satelite
    void    loop();
    String  statusJson();       // satelites seguidos, elevacion, proximo paso y paso en curso

}

#endif

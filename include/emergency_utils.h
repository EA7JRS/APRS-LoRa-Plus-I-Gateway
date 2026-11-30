/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Avisos de emergencia: un paquete Mic-E con el estado "Emergency" queda apuntado para el Panel de la WebUI
 * (/status.json), se muestra en la pantalla y, si esta activado, se publica por MQTT en <tema>/emergency.
 * El paquete sigue su camino normal (digipeater e iGate): aqui solo se avisa.
 */
#ifndef EMERGENCY_UTILS_H_
#define EMERGENCY_UTILS_H_

#include <Arduino.h>
#include <ArduinoJson.h>

namespace EMERGENCY_Utils {

    void process(const String& tnc2Packet, int rssi, float snr);    // un paquete recibido por radio, sin los 3 bytes de cabecera
    void toJson(JsonArray out);                                     // avisos de las ultimas 24 h, el mas reciente primero
    uint32_t count();                                               // avisos distintos desde el arranque

}

#endif

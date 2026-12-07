/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Conexiones TCP fuera del bucle principal. Resolver el nombre del servidor y abrir la conexion puede tardar varios
 * segundos (o el plazo entero si el servidor no contesta); hecho en el bucle, en ese tiempo no se leia la radio y se
 * perdian paquetes. Una tarea aparte hace ese trabajo y el bucle recoge el cliente ya conectado.
 *
 * Reglas de uso: el bucle principal pide (start) y recoge (take). Mientras un intento esta en marcha, el cliente del
 * intento solo lo toca la tarea; el cliente del bucle solo lo toca el bucle.
 */
#ifndef NET_CONNECTOR_H_
#define NET_CONNECTOR_H_

#include <Arduino.h>
#include <WiFiClient.h>

namespace NetConnector {

    enum Slot   { APRS_IS = 0, MQTT = 1, SLOTS = 2 };
    enum Result { IDLE = 0, PENDING, DONE, FAILED };

    void    setup();
    bool    start(Slot slot, const String& host, uint16_t port, uint32_t timeoutMs);   // false si ya hay uno en marcha
    Result  take(Slot slot, WiFiClient& into);      // DONE: "into" queda con el cliente conectado
    bool    busy(Slot slot);

}

#endif

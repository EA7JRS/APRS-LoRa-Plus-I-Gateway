/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Lo que el equipo hace por Internet con su propia conexion (HTTPS con la lista de autoridades de la plataforma):
 *   - validar el indicativo en radioid.net, para cuando el navegador no tiene Internet (movil unido solo al WiFi del
 *     equipo). La validacion queda guardada y no caduca.
 *   - mirar si hay firmware nuevo y, si asi se ha elegido, instalarlo dentro de la franja horaria.
 * Las peticiones tardan segundos: se piden desde la WebUI y se hacen en loop(), no en el hilo del servidor web.
 */
#ifndef ONLINE_TASKS_H_
#define ONLINE_TASKS_H_

#include <Arduino.h>
#include <ArduinoJson.h>

namespace Online {

    bool available();                                   // este firmware puede hacer HTTPS verificado
    void requestValidation(const String& callsign, uint32_t dmrId);
    void requestUpdateCheck();
    void requestInstall();                              // instala la ultima version publicada para esta placa
    void loop();
    void fillStatus(JsonDocument& doc);                 // doc["validation"] y doc["update"]

}

#endif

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
#include <functional>

namespace Online {

    bool available();                                   // este firmware puede hacer HTTPS verificado
    void requestValidation(const String& callsign, uint32_t dmrId);
    void requestUpdateCheck();
    void requestInstall();                              // instala la ultima version publicada para esta placa
    void loop();
    // Descarga por HTTPS (certificado comprobado) entregando los datos por trozos; el receptor devuelve false para cortar.
    // Bloquea hasta acabar: solo desde loop(). Devuelve el codigo HTTP (200 = bien) o negativo si no hubo conexion.
    int  fetchStream(const String& url, const std::function<bool(const uint8_t*, size_t)>& sink, size_t maxBytes);
    void fillStatus(JsonDocument& doc);                 // doc["validation"] y doc["update"]

}

#endif

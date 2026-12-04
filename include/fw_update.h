/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Informacion y actualizacion del firmware, con el mismo criterio que los trackers APRS LoRa+:
 *   - identidad de la placa y del firmware (/api/info y linea de arranque para el instalador web por USB),
 *   - actualizacion con un archivo .bin subido desde la WebUI (/api/update), escrito en la segunda copia de firmware,
 *     que solo se activa si la imagen es valida y dice ser para esta misma placa.
 * Sustituye a ElegantOTA: sin dependencias externas ni paginas de terceros.
 */
#ifndef FW_UPDATE_H_
#define FW_UPDATE_H_

#include <Arduino.h>

#ifndef APRS_BOARD_ID
    #define APRS_BOARD_ID "unknown"
#endif

class AsyncWebServer;

namespace FW_Update {

    String boardId();                               // entorno de PlatformIO del firmware, p. ej. "heltec_wifi_lora_32_V3"
    bool   slotAvailable();                         // hay una segunda copia de firmware donde escribir la nueva
    bool   inProgress();                            // se esta recibiendo una imagen: el iGate deja la radio en paz mientras tanto
    String infoJson();                              // {"name","version","board","chip","flashSize","ota"}
    void   printBanner();                           // "APRS-LoRa-Plus: device=gateway board=... version=..." por el puerto serie
    void   serialPoll();                            // contesta a la linea "APRS-INFO?" (instalador web por USB); llamar desde loop()
    void   registerRoutes(AsyncWebServer& server);  // /api/info y /api/update

    // Imagen que descarga el propio equipo (actualizacion automatica): las mismas comprobaciones que la subida desde la WebUI
    bool   imageBegin(String& error);
    bool   imageWrite(const uint8_t* data, size_t len, String& error);
    bool   imageFinish(String& error);              // valida, comprueba que es para esta placa y la deja activada
    void   imageAbort();
    void   rebootSoon(uint32_t afterMs);

}

#endif

/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Recepcion de imagenes SSDV por LoRa (paquetes sin FEC de 255 bytes, como los emite el tracker APRS LoRa+), con el
 * SSDVClient de RadioLib. Solo recibe: reconstruye el JPEG y guarda la ultima imagen completa para la WebUI.
 */
#ifndef SSDV_RX_H_
#define SSDV_RX_H_

#include <Arduino.h>

class PhysicalLayer;

namespace SSDV_Rx {

    bool        begin(PhysicalLayer* phy);          // reserva la memoria la primera vez; false si no hay
    // La radio tiene un paquete listo: lo lee y lo pasa al decodificador. true si con el se completo una imagen
    bool        onPacket();
    uint32_t    lastPacketMs();                     // millis() del ultimo paquete SSDV valido (0 = ninguno)

    uint16_t    images();                           // imagenes completas desde el arranque
    uint16_t    packets();                          // paquetes de la imagen en curso
    String      callsign();                         // de la ultima imagen completa
    uint8_t     imageId();
    uint16_t    width();
    uint16_t    height();
    size_t      imageLen();                         // bytes del JPEG de la ultima imagen completa (0 = ninguna)
    uint32_t    generation();                       // cambia con cada imagen nueva
    // Copia un trozo de la ultima imagen; 0 si ya no es la de esa generacion o no queda nada
    size_t      read(uint32_t gen, size_t offset, uint8_t* out, size_t max);

}

#endif

/* Copyright (C) 2026 Ricardo Guzman - CA2RXU
 *
 * This file is part of LoRa APRS iGate.
 *
 * LoRa APRS iGate is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * LoRa APRS iGate is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with LoRa APRS iGate. If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef LORA_UTILS_H_
#define LORA_UTILS_H_

#include <Arduino.h>


namespace LoRa_Utils {

    int     validPower(int requested);
    void    setup();
    void    sendNewPacket(const String& newPacket);
    String  receivePacketFromSleep();
    String  receivePacket();
    void    changeFreqTx();
    void    changeFreqRx();
    int     iaruRegion();                   // region IARU en uso: la elegida o, en automatico, la de la posicion (sin posicion, la 1)
    uint32_t correctedHz(long hz);          // frecuencia que se programa: la nominal mas la correccion en ppm
    bool    carrierSupported();             // portadora sin modular: solo la familia SX126x
    int     requestCarrier(int seconds);    // 0 = pedida, 1 = el chip no puede, 2 = sin permiso de emision, 3 = ya hay una
    bool    carrierActive();
    void    carrierLoop();
    uint32_t supportedModes();              // modos de recepcion que admite esta radio (bits por RxModes::Id)
    int     currentMode();                  // modo que se esta escuchando (RxModes::Id)
    int     mainMode();                     // modo principal: en el se emite
    int     scanCount();                    // modos activos (1 = escucha fija)
    uint32_t formatCount(int format);       // aceptados: 0 LoRa, 1 FSK, 2 AIS LoRa, 3 balizas CW, 4 satelite
    bool    lastRxOnMain();                 // el ultimo paquete llego por el modo principal
    bool    lastRxGated();                  // lo recibido en ese modo se sube a APRS-IS
    bool    satAvailable();                 // esta radio puede escuchar la bajada FSK de un satelite
    bool    satActive();
    bool    satBegin(long hz, int baud);    // la radio pasa a la bajada del satelite
    bool    satTune(long hz);               // nueva frecuencia (Doppler)
    void    satEnd();                       // vuelve al modo que tocaba
    void    wakeRadio();
    void    sleepRadio();

}

#endif
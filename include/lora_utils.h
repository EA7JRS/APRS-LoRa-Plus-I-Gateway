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
    void    wakeRadio();
    void    sleepRadio();

}

#endif
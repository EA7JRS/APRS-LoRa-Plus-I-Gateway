/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Lectura de lo que se recibe con el lector comun del ecosistema (aprs_rx, lib/aprs_core de EA7JRS/aprs-core, el mismo
 * que el tracker y WAVE-X+), en la estructura de APRSPacketLib que usa el resto del iGate (include/rx_fields.h).
 * Asi una trama se lee igual en todos los equipos (tools/tests/vectors/aprs.tsv).
 */
#ifndef RECEIVED_APRS_H_
#define RECEIVED_APRS_H_

#include <APRSPacketLib.h>
#include "rx_fields.h"

// text: la trama TNC2 (con o sin la cabecera de 3 bytes del LoRa)
// msgId (si no es nullptr): el numero de un mensaje, para su acuse ("" si no lleva o no es un mensaje)
inline APRSPacket readAprsPacket(const String& text, int rssi, float snr, int freqError, String* msgId = nullptr) {
    const String clean = APRSPacketLib::checkForStartingBytes(text);
    const RxFields f = readRxFields(std::string(clean.c_str(), clean.length()));
    APRSPacket r;
    r.header    = f.header.c_str();
    r.sender    = f.sender.c_str();
    r.tocall    = f.tocall.c_str();
    r.path      = f.path.c_str();
    r.addressee = f.addressee.c_str();
    r.payload   = f.payload.c_str();
    r.type      = f.type;
    r.symbol    = f.symbol.c_str();
    r.overlay   = f.overlay.c_str();
    r.latitude  = (float)f.latitude;
    r.longitude = (float)f.longitude;
    r.course    = f.course;
    r.speed     = f.speed;
    r.altitude  = f.altitude;
    r.miceType  = f.miceType.c_str();
    r.rssi      = rssi;
    r.snr       = snr;
    r.freqError = freqError;
    if (msgId) *msgId = f.msgId.c_str();
    return r;
}

#endif

/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * De lo que lee el lector comun (aprs_rx, lib/aprs_core de EA7JRS/aprs-core) a los campos que usa el iGate, con lo que
 * el iGate espera de ellos. Sin Arduino: se prueba en el PC (tools/tests/test_aprs_rx.cpp).
 *   - header no vacio = trama de terceros (sender, tocall y path son los de dentro);
 *   - mensaje: payload es el texto (sin "{numero"), msgId su numero para el acuse y addressee sin espacios; como en el
 *     tracker, "{12}34" se confirma con "ack12" y unas llaves dentro del texto son texto;
 *   - type 0 / 4 solo con la posicion de quien emite: una baliza meteorologica sin posicion es type 6.
 */
#ifndef RX_FIELDS_H_
#define RX_FIELDS_H_

#include <string>
#include "aprs_rx.h"

struct RxFields {
    std::string header, sender, tocall, path, addressee, payload, msgId, symbol, overlay, miceType;
    int         type = APRS_Rx::T_UNKNOWN;
    double      latitude = 0, longitude = 0;
    int         course = 0, speed = 0, altitude = 0;
};

// tnc2: la trama sin la cabecera de 3 bytes del LoRa
inline RxFields readRxFields(const std::string& tnc2) {
    APRS_Rx::Packet p;
    APRS_Rx::read(tnc2, p);
    const aprs_pkt_t& d = p.data;
    RxFields r;
    r.header    = d.third ? "}" : "";
    r.sender    = p.sender;
    r.tocall    = p.tocall;
    r.path      = p.path;
    r.addressee = p.addressee;
    r.payload   = p.payload;
    r.type      = p.type;
    if (p.type == APRS_Rx::T_MESSAGE && !p.ack && !p.rej) r.msgId = p.id;
    if ((p.type == APRS_Rx::T_GPS || p.type == APRS_Rx::T_MICE) && !p.hasPosition) r.type = APRS_Rx::T_UNKNOWN;
    if (r.type == APRS_Rx::T_GPS || r.type == APRS_Rx::T_MICE) {
        r.symbol  = std::string(1, d.sym_c);
        r.overlay = std::string(1, d.sym_t);
    }
    if (p.hasPosition) {
        r.latitude  = d.lat / 100000.0;
        r.longitude = d.lon / 100000.0;
        r.course    = d.course > 0 ? d.course % 360 : 0;
        r.speed     = d.speed > 0 ? d.speed : 0;
        r.altitude  = d.alt != APRS_NOALT ? d.alt : 0;
    }
    if (p.type == APRS_Rx::T_MICE && d.mice < MICE_N) r.miceType = aprs_mice_names[d.mice];
    return r;
}

#endif

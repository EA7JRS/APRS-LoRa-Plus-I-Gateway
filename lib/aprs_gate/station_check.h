/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Reglas sin Arduino de dos tareas que el equipo hace por Internet: la validacion del indicativo (las mismas que la
 * WebUI y la app Android: forma de indicativo de radioaficionado y DMR ID / CCS7 que radioid.net tenga para ese
 * indicativo exacto) y la actualizacion automatica (comparar versiones y franja horaria).
 */
#ifndef STATION_CHECK_H_
#define STATION_CHECK_H_

#include <stdint.h>
#include <string>
#include <vector>

namespace StationCheck {

    // Indicativo base (sin SSID, en mayusculas) si tiene forma de indicativo de radioaficionado; "" si no (N0CALL incluido)
    std::string amateurBase(const std::string& callsign);

    bool dmrIdValid(uint32_t id);                       // 7 cifras

    struct RadioIdEntry { std::string callsign; uint32_t id; };
    enum Result { VALID = 0, BAD_ANSWER = 1, NOT_LISTED = 2, NOT_THEIRS = 3 };
    // El ID vale si esta entre los que radioid.net devuelve para ese indicativo exacto
    Result checkId(const std::vector<RadioIdEntry>& results, const std::string& base, uint32_t id);

    bool newerVersion(const std::string& candidate, const std::string& current);    // "5.5.10" > "5.5.4"
    // Comentario predefinido de la baliza, "APRS LoRa+ iGate v5.5.5". Si el guardado es uno de los predefinidos
    // (el de otra version, el que no llevaba numero o el "LoRa APRS" de origen) se pone al dia; el del usuario no se toca.
    std::string defaultComment(const std::string& version);
    std::string refreshComment(const std::string& stored, const std::string& version);
    bool inWindow(int hour, int from, int to);          // franja [from, to) en horas; cruza la medianoche; from == to = nunca

}

#endif

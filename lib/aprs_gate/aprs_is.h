/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Trato con los servidores APRS-IS (aprsc / javAPRSSrvr), sin dependencias de Arduino para poder probarlo en un PC.
 * Sigue las notas para autores de iGates de aprsc (github.com/hessu/aprsc, doc/IGATE-HINTS.md):
 *   - los paquetes no se modifican: ni se quitan espacios finales ni bytes que no sean ASCII; solo se corta en el
 *     primer CR o LF, y se tratan como bytes, no como texto;
 *   - una sola conexion, con nombre DNS resuelto de nuevo en cada intento, sin guardar paquetes mientras esta caida;
 *   - no se filtran duplicados de RF hacia el servidor (eso lo hace el servidor);
 *   - de Internet a radio, siempre en formato de terceros y con limite de emision (aprs_gate.h).
 * Ademas: linea de acceso correcta, respuesta "logresp" comprobada, reintentos espaciados y vigilancia del enlace.
 */
#ifndef APRS_IS_H_
#define APRS_IS_H_

#include <stdint.h>
#include <stddef.h>
#include <string>

namespace AprsIs {

    static const size_t MAX_LINE = 510;             // 512 con el CR LF

    std::string firstLine(const std::string& raw);  // hasta el primer CR o LF, sin tocar nada mas
    bool        lineOk(const std::string& line);    // no vacia, sin CR / LF y dentro de la longitud maxima

    bool        validLogin(const std::string& call);                // indicativo aceptable como usuario (regla comun, aprs_rules.h): ni NOCALL ni N0CALL; SSID de 1 o 2 letras o cifras
    int         passcode(const std::string& call);                  // codigo que corresponde al indicativo (sin SSID)
    // "user CALL pass 12345 vers Programa 1.2.3 filter m/10" ("" si el indicativo no vale). Sin codigo valido entra con -1 (solo lectura).
    std::string loginLine(const std::string& call, const std::string& pass, const std::string& software, const std::string& version, const std::string& filter);

    // Validacion del indicativo con DMR ID / CCS7 (radioid.net): la WebUI consulta la base y guarda el indicativo
    // validado y su identificador. El equipo solo transmite y entra en APRS-IS si el indicativo configurado es ese mismo
    // (sin contar el SSID) y hay identificador.
    bool        callsignValidated(const std::string& configured, const std::string& validated, uint32_t dmrId);

    enum LogResp { LOGRESP_NONE = 0, LOGRESP_VERIFIED, LOGRESP_UNVERIFIED };
    // "# logresp EA7JRS-10 verified, server T2SPAIN"; server recibe el nombre del servidor si viene
    LogResp     parseLogresp(const std::string& line, const std::string& call, std::string* server = nullptr);

    // Reintentos de conexion: 5, 10, 20, 40... hasta 300 s; vuelve a 5 s cuando una conexion ha aguantado 2 min
    class Backoff {
    public:
        bool     ready(uint32_t nowMs) const { return !waiting || (int32_t)(nowMs - nextMs) >= 0; }
        void     failed(uint32_t nowMs);                    // intento fallido o conexion caida
        void     connected(uint32_t nowMs) { since = nowMs; up = true; }
        void     tick(uint32_t nowMs) { if (up && (uint32_t)(nowMs - since) >= 120000u) { delaySec = 0; } }
        uint32_t currentDelaySec() const { return delaySec; }
    private:
        uint32_t nextMs = 0, since = 0, delaySec = 0;
        bool     waiting = false, up = false;
    };

    // Vigilancia del enlace: el servidor manda al menos una linea "#" cada 20 s; sin nada en 90 s el enlace se da por caido
    inline bool linkDead(uint32_t nowMs, uint32_t lastRxMs) { return (uint32_t)(nowMs - lastRxMs) > 90000u; }

}

#endif

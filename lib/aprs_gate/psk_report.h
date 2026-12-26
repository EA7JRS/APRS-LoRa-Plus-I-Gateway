/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Informes de recepcion para PSK Reporter (https://pskreporter.info/pskdev.html), sin dependencias de Arduino para
 * poder probarlos en un PC. Los datagramas van en formato IPFIX por UDP a report.pskreporter.info:4739.
 *
 * Reglas de la especificacion que se aplican aqui:
 *   - como mucho un datagrama cada cinco minutos, con algo de azar para no ir a la vez que otros,
 *   - cada indicativo, una vez por hora y banda mientras nada cambie; los duplicados se quitan antes de enviar,
 *   - el registro del receptor va en todos los datagramas; los descriptores de formato tambien (son pocos bytes),
 *   - identificador aleatorio fijo durante la sesion y numero de secuencia que cuenta informes, no datagramas.
 */
#ifndef PSK_REPORT_H_
#define PSK_REPORT_H_

#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace PskReport {

    struct Spot {
        std::string call;           // indicativo oido
        std::string locator;        // su locator, si lo dio ("" si no)
        std::string mode;           // modo ADIF: "CW"
        uint32_t    freqHz  = 0;
        int8_t      snr     = 0;    // dB
        uint32_t    time    = 0;    // segundos Unix de la recepcion
    };

    struct Receiver {
        std::string call, locator, software, antenna;   // antenna puede ir vacia
    };

    std::string locator(double lat, double lon);        // Maidenhead de 6 caracteres ("" si la posicion no vale; 0, 0 da JJ00aa)
    bool        validCall(const std::string& call);     // forma de indicativo: letras y cifras, con al menos una de cada, 3 a 10

    // Monta un datagrama con los descriptores, el registro del receptor y los informes. Todos los informes llevan
    // locator o ninguno (withLocator). Devuelve los bytes escritos, o 0 si no cabe o falta algun dato obligatorio.
    size_t build(uint8_t* buf, size_t cap, const Receiver& rx, const Spot* spots, size_t n, bool withLocator,
                 uint32_t nowUnix, uint32_t sequence, uint32_t sessionId);

    // Cola de informes: quita duplicados y decide cuando toca enviar.
    class Queue {
    public:
        explicit Queue(size_t maxPending = 24, size_t history = 48) : maxPending(maxPending), sent(history) {}
        bool   add(const Spot& s, uint32_t nowUnix);            // false = duplicado reciente, indicativo no valido o cola llena
        bool   due(uint32_t nowUnix) const;                     // hay informes y ya paso el intervalo
        // Datagrama listo para enviar; apunta los informes como enviados y fija el siguiente intervalo (jitter: 0..59 s)
        size_t take(uint8_t* buf, size_t cap, const Receiver& rx, uint32_t nowUnix, uint32_t sessionId, uint32_t jitterSec);
        size_t pending() const { return spots.size(); }
        uint32_t sequence() const { return seq; }
    private:
        struct Sent { uint32_t hash = 0, time = 0; bool used = false; };
        static uint32_t key(const Spot& s);
        size_t              maxPending;
        std::vector<Spot>   spots;
        std::vector<Sent>   sent;
        size_t              nextSent = 0;
        uint32_t            lastSend = 0, interval = 300, seq = 0;
        bool                everSent = false;
    };

}

#endif

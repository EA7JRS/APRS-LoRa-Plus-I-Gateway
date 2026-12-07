/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Cola de emision por radio, sin dependencias de Arduino (pruebas en PC: tools/tests/test_txqueue.cpp).
 *
 *   - Tope de paquetes: la cola no crece sin fin aunque lleguen mas paquetes de los que caben en el aire.
 *   - Caducidad: un paquete que ha esperado demasiado ya no sirve y se tira sin emitirlo. Un repetido del digipeater
 *     caduca enseguida (sale tarde y los demas digipeaters ya han olvidado que lo vieron); una baliza propia aguanta mas.
 *   - Prioridad: primero los mensajes (y sus acuses y las respuestas a consultas), luego el resto y por ultimo las
 *     balizas propias. Dentro de la misma prioridad, por orden de llegada.
 *   - Cola llena: sale el paquete de peor prioridad y, entre esos, el mas antiguo. Si todos los de la cola son mejores
 *     que el nuevo, el que no entra es el nuevo.
 */
#ifndef APRS_TX_QUEUE_H_
#define APRS_TX_QUEUE_H_

#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace AprsGate {

    enum TxKind : uint8_t {
        TX_OTHER    = 0,        // respuestas, acuses, Internet a radio, TNC, MQTT...
        TX_DIGI     = 1,        // repetido por el digipeater
        TX_BEACON   = 2         // baliza o estado propio
    };

    enum TxPrio : uint8_t { PRIO_MESSAGE = 0, PRIO_NORMAL = 1, PRIO_BEACON = 2 };

    // true si el paquete TNC2 es un mensaje APRS (":DESTINATARIO:texto", acuses incluidos), tambien dentro de un
    // paquete de terceros ("}...")
    bool txIsMessage(const std::string& tnc2);

    struct TxItem {
        std::string packet;
        uint32_t    queuedMs    = 0;
        uint8_t     kind        = TX_OTHER;
        uint8_t     prio        = PRIO_NORMAL;
    };

    class TxQueue {
    public:
        struct Limits {
            size_t   maxItems       = 16;
            uint32_t digiTtlMs      = 30000;        // un repetido que no sale en 30 s ya no sirve
            uint32_t otherTtlMs     = 120000;
            uint32_t beaconTtlMs    = 600000;
        };
        TxQueue() {}
        explicit TxQueue(const Limits& l) : lim(l) {}

        bool    push(const std::string& packet, uint8_t kind, uint32_t nowMs);     // false si el nuevo no entra
        bool    pop(uint32_t nowMs, TxItem& out);                                  // siguiente a emitir (tira lo caducado)
        size_t  purge(uint32_t nowMs);                                             // tira lo caducado; devuelve cuantos

        size_t   size() const       { return items.size(); }
        bool     empty() const      { return items.empty(); }
        void     clear()            { items.clear(); }
        size_t   highWater() const  { return maxSeen; }
        uint32_t droppedExpired() const { return expired; }
        uint32_t droppedFull() const    { return full; }
        const Limits& limits() const    { return lim; }

    private:
        uint32_t ttlOf(uint8_t kind) const;
        Limits              lim;
        std::vector<TxItem> items;
        size_t              maxSeen = 0;
        uint32_t            expired = 0, full = 0;
    };

}

#endif

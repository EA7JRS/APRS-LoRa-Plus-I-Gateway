/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 */
#include "tx_queue.h"

namespace AprsGate {

    static bool infoIsMessage(const std::string& info) {
        return info.size() >= 11 && info[0] == ':' && info[10] == ':';
    }

    bool txIsMessage(const std::string& tnc2) {
        const size_t colon = tnc2.find(':');                // la cabecera TNC2 no lleva ":"
        if (colon == std::string::npos) return false;
        std::string info = tnc2.substr(colon + 1);
        if (!info.empty() && info[0] == '}') {               // terceros: se mira el paquete de dentro
            const size_t inner = info.find(':');
            if (inner == std::string::npos) return false;
            info = info.substr(inner + 1);
        }
        return infoIsMessage(info);
    }

    uint32_t TxQueue::ttlOf(uint8_t kind) const {
        switch (kind) {
            case TX_DIGI:   return lim.digiTtlMs;
            case TX_BEACON: return lim.beaconTtlMs;
            default:        return lim.otherTtlMs;
        }
    }

    size_t TxQueue::purge(uint32_t nowMs) {
        size_t n = 0;
        for (size_t i = 0; i < items.size(); ) {
            if ((uint32_t)(nowMs - items[i].queuedMs) > ttlOf(items[i].kind)) {
                items.erase(items.begin() + i);
                n++;
            } else {
                i++;
            }
        }
        expired += (uint32_t)n;
        return n;
    }

    bool TxQueue::push(const std::string& packet, uint8_t kind, uint32_t nowMs) {
        if (packet.empty() || lim.maxItems == 0) return false;
        TxItem it;
        it.packet   = packet;
        it.queuedMs = nowMs;
        it.kind     = kind;
        it.prio     = kind == TX_BEACON ? PRIO_BEACON : (txIsMessage(packet) ? PRIO_MESSAGE : PRIO_NORMAL);

        purge(nowMs);
        if (items.size() >= lim.maxItems) {
            size_t victim = 0;                              // peor prioridad y, entre esos, el mas antiguo (el primero)
            for (size_t i = 1; i < items.size(); i++) {
                if (items[i].prio > items[victim].prio) victim = i;
            }
            if (items[victim].prio < it.prio) {             // todo lo que espera es mejor que el nuevo
                full++;
                return false;
            }
            items.erase(items.begin() + victim);
            full++;
        }
        items.push_back(it);
        if (items.size() > maxSeen) maxSeen = items.size();
        return true;
    }

    bool TxQueue::pop(uint32_t nowMs, TxItem& out) {
        purge(nowMs);
        if (items.empty()) return false;
        size_t best = 0;                                    // mejor prioridad y, entre esos, el primero que llego
        for (size_t i = 1; i < items.size(); i++) {
            if (items[i].prio < items[best].prio) best = i;
        }
        out = items[best];
        items.erase(items.begin() + best);
        return true;
    }

}

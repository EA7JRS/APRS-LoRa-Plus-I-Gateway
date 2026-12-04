/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Modos de recepcion del iGate. Ver rx_modes.h
 */
#include <string.h>
#include "rx_modes.h"

namespace RxModes {

    static const char* const NAMES[COUNT]   = { "lora1", "lora2", "fsk", "ais", "ssdv", "cw" };
    static const char* const FORMATS[COUNT] = { "lora", "lora", "fsk", "ais", "ssdv", "cw" };

    const char* name(int id)   { return (id >= 0 && id < COUNT) ? NAMES[id] : ""; }
    const char* format(int id) { return (id >= 0 && id < COUNT) ? FORMATS[id] : "lora"; }
    bool        isAprs(int id) { return id == LORA1 || id == LORA2 || id == FSK || id == AIS; }

    int idOf(const char* n) {
        if (!n) return -1;
        for (int i = 0; i < COUNT; i++) if (strcmp(n, NAMES[i]) == 0) return i;
        return -1;
    }

    Plan defaults() {
        Plan p;
        static const int dwell[COUNT] = { 20, 8, 6, 6, 6, 6 };
        for (int i = 0; i < COUNT; i++) { p.on[i] = (i == LORA1); p.dwellSec[i] = dwell[i]; }
        p.mainId     = LORA1;
        p.returnMain = true;
        return p;
    }

    int activeCount(const Plan& p) {
        int n = 0;
        for (int i = 0; i < COUNT; i++) if (p.on[i]) n++;
        return n;
    }

    void normalize(Plan& p, uint32_t supportedMask) {
        supportedMask |= 1u << LORA1;                                   // APRS LoRa lo hacen todas las radios
        for (int i = 0; i < COUNT; i++) {
            if (!(supportedMask & (1u << i))) p.on[i] = false;
            if (p.dwellSec[i] < MIN_DWELL) p.dwellSec[i] = MIN_DWELL;
            if (p.dwellSec[i] > MAX_DWELL) p.dwellSec[i] = MAX_DWELL;
        }
        if (activeCount(p) == 0) p.on[LORA1] = true;
        // El principal es el modo en el que se emite: ha de ser uno de paquetes APRS si hay alguno activo
        if (p.mainId < 0 || p.mainId >= COUNT || !p.on[p.mainId] || !isAprs(p.mainId)) {
            int pick = -1;
            for (int i = 0; i < COUNT && pick < 0; i++) if (p.on[i] && isAprs(i)) pick = i;
            for (int i = 0; i < COUNT && pick < 0; i++) if (p.on[i]) pick = i;         // solo CW / SSDV: estacion de solo escucha
            p.mainId = pick;
        }
    }

    void Scheduler::start(const Plan& p) {
        plan     = p;
        cur      = p.mainId;
        lastSide = p.mainId;
    }

    uint32_t Scheduler::dwellMs() const {
        return activeCount(plan) > 1 ? (uint32_t)plan.dwellSec[cur] * 1000u : 0u;
    }

    int Scheduler::advance() {
        if (activeCount(plan) <= 1) return cur;
        if (plan.returnMain && cur != plan.mainId) {                    // de un secundario se vuelve al principal
            cur = plan.mainId;
            return cur;
        }
        const int from = (plan.returnMain) ? lastSide : cur;            // siguiente activo (con returnMain, siguiente secundario)
        for (int step = 1; step <= COUNT; step++) {
            const int i = (from + step) % COUNT;
            if (!plan.on[i]) continue;
            if (plan.returnMain && i == plan.mainId) continue;
            cur = i;
            if (plan.returnMain) lastSide = i;
            return cur;
        }
        return cur;
    }

    Lora loraOf(int id, const Lora& m) {
        switch (id) {
            case LORA2: return { 434855000L, 9, 7, 125000L };           // segundo perfil APRS LoRa habitual: 434.855 SF9 CR 4/7
            case AIS:   return { m.freqHz, 9, 5, 125000L };             // perfil nautico AIS / MAPRS: la frecuencia del principal, SF9 CR 4/5
            default:    return m;
        }
    }

}

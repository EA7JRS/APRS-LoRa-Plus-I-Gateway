/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Avisos de emergencia (ver emergency_utils.h).
 */
#include "configuration.h"
#include "emergency_utils.h"
#include "mqtt_utils.h"
#include "display.h"
#include "aprs_gate.h"

extern Configuration    Config;
extern uint32_t         lastScreenOn;

namespace EMERGENCY_Utils {

    struct Alert {
        bool        used        = false;
        String      station;
        String      packet;
        uint32_t    firstMs     = 0, lastMs = 0, lastMqttMs = 0;
        uint16_t    times       = 0;
        int         rssi        = 0;
        float       snr         = 0;
    };
    static const size_t     SLOTS = 6;
    static Alert            alerts[SLOTS];
    static uint32_t         total = 0;

    static Alert* slotFor(const String& station) {
        Alert* freeSlot = nullptr;
        Alert* oldest   = &alerts[0];
        for (size_t i = 0; i < SLOTS; i++) {
            if (alerts[i].used && alerts[i].station == station) return &alerts[i];
            if (!alerts[i].used && !freeSlot) freeSlot = &alerts[i];
            if (alerts[i].used && (uint32_t)(millis() - alerts[i].lastMs) > (uint32_t)(millis() - oldest->lastMs)) oldest = &alerts[i];
        }
        Alert* a = freeSlot ? freeSlot : oldest;
        *a = Alert();
        return a;
    }

    void process(const String& tnc2Packet, int rssi, float snr) {
        String clean = tnc2Packet;
        clean.trim();
        AprsGate::Packet p = AprsGate::parse(clean.c_str());
        if (!AprsGate::micEEmergency(p)) return;
        if (p.info[0] == '}') p = AprsGate::parse(p.info.substr(1));       // terceros: la estacion es la del paquete interior
        const String station = p.src.c_str();
        const uint32_t now = millis();

        Alert* a = slotFor(station);
        const bool isNew = !a->used;
        if (isNew) { a->used = true; a->station = station; a->firstMs = now; total++; }
        a->lastMs = now; a->times++; a->packet = clean; a->rssi = rssi; a->snr = snr;

        Serial.println("EMERGENCY (Mic-E) from " + station);
        if (Config.digi.ecoMode != 1) {
            displayToggle(true);
            lastScreenOn = millis();
            displayShow("", "  ** EMERGENCY **", "", "  " + station, "", "  Mic-E Emergency", "", 3000);
        }
        // MQTT: al llegar y luego como mucho cada 5 min por estacion, mientras siga emitiendo la emergencia
        if (Config.mqtt.active && Config.mqtt.emergency && (isNew || (uint32_t)(now - a->lastMqttMs) >= 300000UL)) {
            JsonDocument doc;
            doc["type"]     = "mic-e-emergency";
            doc["station"]  = station;
            doc["heardBy"]  = Config.callsign;
            doc["rssi"]     = rssi;
            doc["snr"]      = snr;
            doc["times"]    = a->times;
            doc["packet"]   = clean;
            String out;
            serializeJson(doc, out);
            if (MQTT_Utils::publish("emergency", out)) a->lastMqttMs = now;
        }
    }

    void toJson(JsonArray out) {
        const uint32_t now = millis();
        bool done[SLOTS] = { false };
        for (size_t n = 0; n < SLOTS; n++) {                    // del mas reciente al mas antiguo
            int best = -1;
            for (size_t i = 0; i < SLOTS; i++) {
                if (!alerts[i].used || done[i] || (uint32_t)(now - alerts[i].lastMs) > 86400000UL) continue;
                if (best < 0 || (uint32_t)(now - alerts[i].lastMs) < (uint32_t)(now - alerts[best].lastMs)) best = (int)i;
            }
            if (best < 0) break;
            done[best] = true;
            JsonObject o = out.add<JsonObject>();
            o["station"]    = alerts[best].station;
            o["age"]        = (uint32_t)(now - alerts[best].lastMs) / 1000;         // segundos desde la ultima vez que se oyo
            o["since"]      = (uint32_t)(now - alerts[best].firstMs) / 1000;
            o["times"]      = alerts[best].times;
            o["rssi"]       = alerts[best].rssi;
            o["snr"]        = alerts[best].snr;
            o["packet"]     = alerts[best].packet;
        }
    }

    uint32_t count() { return total; }

}

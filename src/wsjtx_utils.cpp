/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Decodificaciones de WSJT-X por UDP. Ver wsjtx_utils.h
 */
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ArduinoJson.h>
#include "configuration.h"
#include "network_manager.h"
#include "wsjtx_udp.h"
#include "rotor_follow.h"
#include "wsjtx_utils.h"
#include "utils.h"

extern Configuration    Config;
extern NetManager*      networkManager;

namespace WSJTX_Utils {

    static constexpr int MAX_HEARD = 40;

    struct Heard {
        bool        used;
        char        call[12], locator[8], mode[8];
        float       lat, lon;
        int16_t     snr, powerDbm;
        uint32_t    freqKHz;            // kHz: cabe hasta 4 GHz
        uint32_t    lastMs;
        uint16_t    times;
    };

    static Heard*               heard = nullptr;        // se reserva al activar la funcion
    static WiFiUDP              udp;
    static bool                 started = false;
    static uint16_t             startedPort = 0;
    static String               startedGroup;
    static WsjtxUdp::Reader     reader;
    static uint32_t             lastDatagramMs = 0;

    static void stop() { if (started) { udp.stop(); started = false; } }

    static bool start() {
        IPAddress group;
        const bool multicast = Config.wsjtx.group.length() > 0 && group.fromString(Config.wsjtx.group) && (group[0] & 0xF0) == 0xE0;
        const bool good = multicast ? udp.beginMulticast(group, (uint16_t)Config.wsjtx.port) : udp.begin((uint16_t)Config.wsjtx.port);
        if (good) {
            started = true; startedPort = (uint16_t)Config.wsjtx.port; startedGroup = Config.wsjtx.group;
            Utils::println("WSJT-X: listening on UDP " + String(multicast ? Config.wsjtx.group + ":" : "") + String(Config.wsjtx.port));
        }
        return good;
    }

    static void note(const WsjtxUdp::Spot& s) {
        // WSJT-X no dice que equipo emite: se muestran solo las estaciones cuyo indicativo es el de esta estacion
        // (los trackers suelen llevar el mismo) o esta en la lista de trackers de la WebUI
        if (!WsjtxUdp::inList(s.call, (Config.wsjtx.calls + "," + Config.callsign).c_str())) return;
        double lat = 0, lon = 0;
        if (!RotorFollow::locatorToLatLon(s.locator.c_str(), lat, lon)) return;
        if (!heard) { heard = (Heard*)calloc(MAX_HEARD, sizeof(Heard)); if (!heard) return; }
        int slot = -1, oldest = 0;
        const uint32_t now = millis();
        for (int i = 0; i < MAX_HEARD; i++) {
            if (!heard[i].used) { if (slot < 0) slot = i; continue; }
            if (strcmp(heard[i].call, s.call.c_str()) == 0 && strcmp(heard[i].mode, s.mode.c_str()) == 0) { slot = i; break; }
            if (now - heard[i].lastMs > now - heard[oldest].lastMs || !heard[oldest].used) oldest = i;
        }
        if (slot < 0) slot = oldest;                        // tabla llena: sale la que lleva mas tiempo sin oirse
        Heard& h = heard[slot];
        const bool same = h.used && strcmp(h.call, s.call.c_str()) == 0 && strcmp(h.mode, s.mode.c_str()) == 0;
        if (!same) { memset(&h, 0, sizeof(h)); h.used = true; }
        snprintf(h.call, sizeof(h.call), "%s", s.call.c_str());
        snprintf(h.locator, sizeof(h.locator), "%s", s.locator.c_str());
        snprintf(h.mode, sizeof(h.mode), "%s", s.mode.c_str());
        h.lat = (float)lat; h.lon = (float)lon;
        h.snr = (int16_t)s.snr; h.powerDbm = (int16_t)s.powerDbm;
        if (s.freqHz) h.freqKHz = (uint32_t)(s.freqHz / 1000ULL);
        h.lastMs = now ? now : 1;
        if (h.times < 0xFFFF) h.times++;
    }

    void loop() {
        if (!Config.wsjtx.active) { stop(); return; }
        if (networkManager == nullptr || !networkManager->isConnected()) { stop(); return; }
        if (started && (startedPort != (uint16_t)Config.wsjtx.port || startedGroup != Config.wsjtx.group)) stop();
        if (!started && !start()) return;
        static uint8_t buf[600];
        for (int i = 0; i < 12; i++) {                      // como mucho 12 datagramas por pasada: loop() tiene mas que hacer
            const int size = udp.parsePacket();
            if (size <= 0) break;
            const int n = udp.read(buf, sizeof(buf));
            if (n <= 0) continue;
            const uint32_t before = reader.datagrams();
            WsjtxUdp::Spot spot;
            if (reader.feed(buf, (size_t)n, spot)) note(spot);
            if (reader.datagrams() != before) lastDatagramMs = millis() ? millis() : 1;
        }
    }

    String listJson() {
        JsonDocument doc;
        JsonArray arr = doc.to<JsonArray>();
        if (heard) {
            const uint32_t now = millis();
            bool sent[MAX_HEARD] = {};
            for (int k = 0; k < MAX_HEARD; k++) {           // de la mas reciente a la mas antigua
                int best = -1;
                for (int i = 0; i < MAX_HEARD; i++) {
                    if (!heard[i].used || sent[i]) continue;
                    if (best < 0 || now - heard[i].lastMs < now - heard[best].lastMs) best = i;
                }
                if (best < 0) break;
                sent[best] = true;
                const Heard& h = heard[best];
                JsonObject o = arr.add<JsonObject>();
                o["age"]  = (now - h.lastMs) / 1000;
                o["mode"] = h.mode;
                o["call"] = h.call;
                o["loc"]  = h.locator;
                o["lat"]  = h.lat;
                o["lon"]  = h.lon;
                o["snr"]  = h.snr;
                o["kHz"]  = h.freqKHz;
                if (h.powerDbm >= 0) o["dBm"] = h.powerDbm;
                o["n"]    = h.times;
            }
        }
        String out;
        serializeJson(doc, out);
        return out;
    }

    uint32_t datagrams()    { return reader.datagrams(); }
    uint32_t lastSeenSec()  { return lastDatagramMs ? (millis() - lastDatagramMs) / 1000 : 0xFFFFFFFFu; }
    uint64_t dialHz()       { return reader.dialHz(); }
    String   mode()         { return String(reader.mode().c_str()); }

}

/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Pasarela a PSK Reporter (ver psk_reporter.h).
 */
#include <WiFi.h>
#include <WiFiUdp.h>
#include <time.h>
#include <esp_random.h>
#include "configuration.h"
#include "network_manager.h"
#include "psk_reporter.h"
#include "psk_report.h"

extern Configuration    Config;
extern NetManager       *networkManager;
extern String           versionNumber;

namespace PSK_Reporter {

    static const char*      HOST = "report.pskreporter.info";
    static const uint16_t   PORT = 4739;

    static PskReport::Queue queue(24, 48);
    static WiFiUDP          udp;                // un solo socket: el puerto de origen no cambia entre datagramas
    static bool             udpOpen     = false;
    static uint32_t         sessionId   = 0;
    static uint32_t         sentReports = 0;
    static uint32_t         lastTry     = 0;

    static uint32_t unixNow() {
        const time_t t = time(nullptr);
        return t > 1700000000 ? (uint32_t)t : 0;        // 0 = reloj sin poner en hora
    }

    bool addSpot(const String& callsign, const String& locator, uint32_t freqHz, int snrDb, const char* mode) {
        if (!Config.pskReporter.active) return false;
        const uint32_t now = unixNow();
        if (now == 0) return false;                     // sin hora valida el servidor descartaria el informe
        PskReport::Spot s;
        s.call      = callsign.c_str();
        s.locator   = locator.c_str();
        s.mode      = mode;
        s.freqHz    = freqHz;
        s.snr       = (int8_t)constrain(snrDb, -127, 127);
        s.time      = now;
        return queue.add(s, now);
    }

    void loop() {
        if (!Config.pskReporter.active || queue.pending() == 0) return;
        if (millis() - lastTry < 5000) return;          // no se mira mas de una vez cada 5 s
        lastTry = millis();
        const uint32_t now = unixNow();
        if (now == 0 || !queue.due(now) || !networkManager->isConnected()) return;

        PskReport::Receiver rx;
        rx.call     = Config.callsign.c_str();
        const bool havePos = !(Config.beacon.latitude == 0.0 && Config.beacon.longitude == 0.0);   // 0, 0 = sin posicion
        rx.locator  = havePos ? PskReport::locator(Config.beacon.latitude, Config.beacon.longitude) : std::string();
        rx.software = std::string("APRS LoRa+ iGate ") + versionNumber.c_str();
        rx.antenna  = Config.pskReporter.antenna.c_str();
        const int dash = Config.callsign.indexOf('-');  // PSK Reporter identifica al receptor por el indicativo, sin SSID
        if (dash > 0) rx.call = Config.callsign.substring(0, dash).c_str();
        if (rx.locator.empty()) return;                 // sin posicion de la estacion no se informa

        if (!udpOpen) udpOpen = udp.begin(0) == 1;
        if (!udpOpen) return;
        if (sessionId == 0) sessionId = esp_random() | 1;

        static uint8_t buf[1200];                       // un datagrama, por debajo de la MTU
        const size_t n = queue.take(buf, sizeof(buf), rx, now, sessionId, esp_random());
        if (n == 0) return;
        const uint32_t before = sentReports;
        sentReports = queue.sequence();
        if (udp.beginPacket(HOST, PORT) == 1) {
            udp.write(buf, n);
            udp.endPacket();
            Serial.printf("PSK Reporter: %u report(s) sent\n", (unsigned)(sentReports - before));
        }
    }

    uint32_t reported() { return sentReports; }
    uint32_t pending()  { return (uint32_t)queue.pending(); }

}

/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 *
 * APRS LoRa+ iGate is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
 * later version. See <https://www.gnu.org/licenses/>.
 *
 * Configuracion del receptor GNSS, traida del tracker APRS LoRa+ (src/gps_utils.cpp): constelaciones, AssistNow Autonomous,
 * static hold, modelo dinamico, tasa, elevacion minima, SBAS y pulso (PPS) en el u-blox M10; constelaciones, tasa y salida
 * NMEA en el Quectel L76K. Las claves UBX son las del tracker (interfaz del MAX-M10S, UBX-20035208 / UBX-21035062).
 */
#include <Arduino.h>
#include <TinyGPS++.h>
#include "configuration.h"
#include "board_pinout.h"
#include "gnss_config.h"
#include "casic_pcas.h"
#include "gps_utils.h"
#include "utils.h"

#if defined(HAS_GPS) && defined(GPS_CONFIG_CONSTELLATIONS)

extern Configuration    Config;
extern HardwareSerial   gpsSerial;
extern TinyGPSPlus      gps;

#define GPS_FAST_BAUD   115200          // u-blox M10: el puerto se sube de 9600 a 115200

namespace GNSS_Config {

    using namespace GNSS_Rules;

    namespace {
        struct UbxKeyValue { uint32_t key; uint32_t value; };

        uint8_t         moduleType  = 0;
        uint8_t         antennaState = 0;
        uint8_t         maskValue   = M10_DEFAULT_MASK;
        TinyGPSCustom   antennaText;                // GPTXT, campo 4: "ANTENNA OK|OPEN|SHORT" (L76K)
        bool            antennaBegun = false;

        void ubxSend(uint8_t msgClass, uint8_t msgId, const uint8_t* payload, uint16_t len) {
            uint8_t head[4] = {msgClass, msgId, (uint8_t)(len & 0xFF), (uint8_t)(len >> 8)};
            uint8_t ckA = 0, ckB = 0;
            auto update = [&](uint8_t b) { ckA = (uint8_t)(ckA + b); ckB = (uint8_t)(ckB + ckA); };
            for (uint8_t b : head) update(b);
            for (uint16_t i = 0; i < len; i++) update(payload[i]);
            gpsSerial.write((uint8_t)0xB5);
            gpsSerial.write((uint8_t)0x62);
            gpsSerial.write(head, sizeof(head));
            gpsSerial.write(payload, len);
            gpsSerial.write(ckA);
            gpsSerial.write(ckB);
            gpsSerial.flush();
        }

        // 1 = ACK, 0 = NAK, -1 = sin respuesta. Sigue alimentando TinyGPS con las frases NMEA que lleguen.
        int8_t ubxWaitAck(uint8_t msgClass, uint8_t msgId, uint32_t timeoutMs) {
            uint8_t  window[8] = {0};
            uint32_t start     = millis();
            while (millis() - start < timeoutMs) {
                while (gpsSerial.available() > 0) {
                    uint8_t b = gpsSerial.read();
                    gps.encode((char)b);
                    for (uint8_t i = 0; i < 7; i++) window[i] = window[i + 1];
                    window[7] = b;
                    // B5 62 05 (01 ACK | 00 NAK) 02 00 <class> <id>
                    if (window[0] == 0xB5 && window[1] == 0x62 && window[2] == 0x05 &&
                        (window[3] == 0x01 || window[3] == 0x00) &&
                        window[4] == 0x02 && window[5] == 0x00 &&
                        window[6] == msgClass && window[7] == msgId) {
                        return (int8_t)window[3];
                    }
                }
                delay(5);
            }
            return -1;
        }

        // UBX-CFG-VALSET (capas RAM + BBR). 1 = ACK, 0 = NAK, -1 = sin respuesta.
        int8_t ubxValset(const UbxKeyValue* items, uint8_t count) {
            uint8_t payload[4 + 8 * 12];
            uint8_t length = 4;
            payload[0] = 0x00;      // version
            payload[1] = 0x03;      // capas: RAM (bit 0) + BBR (bit 1)
            payload[2] = 0x00;
            payload[3] = 0x00;
            for (uint8_t i = 0; i < count; i++) {
                const uint8_t size = keySize(items[i].key);
                if ((size_t)(length + 4 + size) > sizeof(payload)) return 0;
                for (uint8_t b = 0; b < 4; b++) payload[length++] = (uint8_t)((items[i].key >> (8 * b)) & 0xFF);
                for (uint8_t b = 0; b < size; b++) payload[length++] = (uint8_t)((items[i].value >> (8 * b)) & 0xFF);
            }
            int8_t result = -1;
            for (uint8_t attempt = 0; attempt < 2 && result == -1; attempt++) {
                ubxSend(0x06, 0x8A, payload, length);
                result = ubxWaitAck(0x06, 0x8A, 500);
            }
            return result;
        }

        // El M10 sale de fabrica a 9600 baudios: se sube a 115200 (CFG-UART1-BAUDRATE). Solo se queda si llegan frases NMEA validas.
        void ubloxFastBaud(uint32_t currentBaud) {
            if (currentBaud >= GPS_FAST_BAUD) return;
            const uint32_t b = GPS_FAST_BAUD;
            const uint8_t payload[12] = {0x00, 0x03, 0x00, 0x00,  0x01, 0x00, 0x52, 0x40,
                                         (uint8_t)b, (uint8_t)(b >> 8), (uint8_t)(b >> 16), (uint8_t)(b >> 24)};
            ubxSend(0x06, 0x8A, payload, sizeof(payload));
            delay(100);
            if (GPS_Utils::probeBaudRate(b)) {
                GPS_Utils::saveBaudRate(b);
                Utils::println("GPS: u-blox serial port at " + String(b) + " baud");
            } else {
                GPS_Utils::probeBaudRate(currentBaud);
                Utils::println("GPS: no answer at " + String(b) + " baud, keeping " + String(currentBaud));
            }
        }

        bool configureConstellations() {
            const uint8_t m = maskValue;
            const UbxKeyValue items[] = {
                {0x1031001F, (m & GNSS_GPS) ? 1u : 0u},       // CFG-SIGNAL-GPS_ENA
                {0x10310001, (m & GNSS_GPS) ? 1u : 0u},       // CFG-SIGNAL-GPS_L1CA_ENA
                {0x10310021, (m & GNSS_GALILEO) ? 1u : 0u},   // CFG-SIGNAL-GAL_ENA
                {0x10310007, (m & GNSS_GALILEO) ? 1u : 0u},   // CFG-SIGNAL-GAL_E1_ENA
                {0x10310022, (m & GNSS_BEIDOU) ? 1u : 0u},    // CFG-SIGNAL-BDS_ENA
                {0x10310025, (m & GNSS_GLONASS) ? 1u : 0u},   // CFG-SIGNAL-GLO_ENA
                {0x10310024, (m & GNSS_QZSS) ? 1u : 0u},      // CFG-SIGNAL-QZSS_ENA
                {0x10310012, (m & GNSS_QZSS) ? 1u : 0u},      // CFG-SIGNAL-QZSS_L1CA_ENA
                {0x10310020, (m & GNSS_SBAS) ? 1u : 0u},      // CFG-SIGNAL-SBAS_ENA
                {0x10310005, (m & GNSS_SBAS) ? 1u : 0u}       // CFG-SIGNAL-SBAS_L1CA_ENA
            };
            const int8_t result = ubxValset(items, sizeof(items) / sizeof(items[0]));
            if (result == 1) {
                Utils::println("GPS: constellations set, mask " + String(m));
                delay(100);
                return true;
            }
            Utils::println(result == 0 ? "GPS: constellation config rejected (NAK)" : "GPS: no UBX ACK (not a u-blox M10?)");
            return false;
        }

        void configureM10(uint32_t baud) {
            ubloxFastBaud(baud);
            const UbxKeyValue ana[] = { {0x10230001, Config.gps.assistNow ? 1u : 0u} };                 // CFG-ANA-USE_ANA
            const int8_t rAna = ubxValset(ana, 1);
            int8_t rHold = 1;
            if (Config.gps.staticHoldCms > 0) {                                                         // 0 = valores del receptor
                const UbxKeyValue hold[] = {
                    {0x20250038, (uint32_t)Config.gps.staticHoldCms},                                   // CFG-MOT-GNSSSPEED_THRS (cm/s)
                    {0x3025003B, (uint32_t)Config.gps.staticHoldDistM}                                  // CFG-MOT-GNSSDIST_THRS (m)
                };
                rHold = ubxValset(hold, 2);
            }
            const UbxKeyValue dyn[]  = { {0x20110021, (uint32_t)Config.gps.dynModel} };                 // CFG-NAVSPG-DYNMODEL
            const UbxKeyValue rate[] = { {0x30210001, (uint32_t)m10RateMs(Config.gps.rateMs)}, {0x30210002, 1u} };   // CFG-RATE-MEAS (ms), CFG-RATE-NAV
            const UbxKeyValue elev[] = { {0x201100A4, (uint32_t)Config.gps.minElev} };                  // CFG-NAVSPG-INFIL_MINELEV (grados)
            const int8_t rDyn = ubxValset(dyn, 1), rRate = ubxValset(rate, 2), rElev = ubxValset(elev, 1);
            const UbxKeyValue sbas[] = {
                {0x10360004, Config.gps.sbasDiffCorr ? 1u : 0u},                                        // CFG-SBAS-USE_DIFFCORR
                {0x10360003, Config.gps.sbasRanging ? 1u : 0u},                                         // CFG-SBAS-USE_RANGING
                {0x10360005, Config.gps.sbasIntegrity ? 1u : 0u}                                        // CFG-SBAS-USE_INTEGRITY
            };
            const int8_t rSbas = ubxValset(sbas, 3);
            int8_t rPps;
            if (!Config.gps.ppsEnabled) {
                const UbxKeyValue off[] = { {0x10050007, 0u} };                                         // CFG-TP-TP1_ENA
                rPps = ubxValset(off, 1);
            } else {
                const UbxKeyValue pulse[] = {
                    {0x20050023, 1u},                                                                   // CFG-TP-PULSE_DEF = FREQ
                    {0x20050030, 1u},                                                                   // CFG-TP-PULSE_LENGTH_DEF = LENGTH (us)
                    {0x40050024, (uint32_t)Config.gps.ppsFreqHz},                                       // CFG-TP-FREQ_TP1
                    {0x40050025, (uint32_t)Config.gps.ppsFreqHz},                                       // CFG-TP-FREQ_LOCK_TP1
                    {0x40050005, ppsLengthUs(Config.gps.ppsLenMs, Config.gps.ppsFreqHz)},               // CFG-TP-LEN_LOCK_TP1 (us)
                    {0x10050007, 1u}                                                                    // CFG-TP-TP1_ENA
                };
                const UbxKeyValue shape[] = {
                    {0x1005000B, Config.gps.ppsRising ? 1u : 0u},                                       // CFG-TP-POL_TP1
                    {0x10050009, 1u},                                                                   // CFG-TP-USE_LOCKED_TP1
                    {0x30050001, (uint32_t)(int32_t)Config.gps.ppsCableDelayNs},                        // CFG-TP-ANT_CABLEDELAY (ns)
                    {0x40050006, (uint32_t)(int32_t)Config.gps.ppsUserDelayNs}                          // CFG-TP-USER_DELAY_TP1 (ns)
                };
                const int8_t r1 = ubxValset(pulse, 6), r2 = ubxValset(shape, 4);
                rPps = (r1 == 1 && r2 == 1) ? 1 : (r1 < r2 ? r1 : r2);
            }
            Utils::println("GPS: M10 AssistNow " + String(rAna) + ", static hold " + String(rHold) + ", model " + String(rDyn) +
                           ", rate " + String(rRate) + ", min elev " + String(rElev) + ", SBAS " + String(rSbas) + ", PPS " + String(rPps) +
                           " (1 = applied, 0 = rejected, -1 = no answer)");
        }

        void sendPcas(const char* body) {
            char line[96];
            const size_t n = Casic::build(body, line, sizeof(line));
            if (n == 0) return;
            gpsSerial.write((const uint8_t*)line, n);
            gpsSerial.flush();
            delay(60);                                              // el receptor procesa cada orden antes de la siguiente
        }

        void configureL76K() {
            maskValue = (uint8_t)(Casic::sanitizeMask(maskValue) | GNSS_QZSS);      // QZSS va siempre activo en el L76K
            int mode = Casic::constellationMode(maskValue);
            if (mode == 0) mode = 1;
            char body[48];
            snprintf(body, sizeof(body), "PCAS04,%d", mode);
            sendPcas(body);
            const int period = 1000;                                // estacion fija: 1 Hz (no hace falta subir la velocidad del puerto)
            Casic::pcas03Body(Config.gps.nmeaLean, period, body, sizeof(body));
            sendPcas(body);                                         // salida NMEA reducida (o completa)
            snprintf(body, sizeof(body), "PCAS02,%d", period);
            sendPcas(body);
            Utils::println("GPS: L76K PCAS04 mode " + String(mode) + ", 1 Hz, NMEA " + String(Config.gps.nmeaLean ? "lean" : "full"));
        }
    }

    bool available() { return true; }

    void apply(uint32_t baud) {
        uint8_t wanted = mask(Config.gps.useGps, Config.gps.useGalileo, Config.gps.useBeidou, Config.gps.useGlonass, Config.gps.useQzss, Config.gps.useSbas);
        const uint8_t l76kWanted = wanted;
        if (!m10MaskValid(wanted)) {
            Utils::println("GPS: constellation choice not valid for the M10, using GPS + Galileo + SBAS");
            wanted = M10_DEFAULT_MASK;
        }
        maskValue = wanted;
        if (configureConstellations()) {
            moduleType = 1;
            configureM10(baud);
        } else {
            moduleType = 2;                                         // habla NMEA pero no responde a UBX: L76K u otro modulo
            maskValue  = l76kWanted;                                // el L76K admite GPS / BeiDou / GLONASS en cualquier combinacion
            configureL76K();
        }
        if (!antennaBegun) { antennaText.begin(gps, "GPTXT", 4); antennaBegun = true; }
    }

    void poll() {
        if (!antennaBegun || !antennaText.isUpdated()) return;
        const uint8_t state = Casic::antennaFromText(antennaText.value());
        if (state == 0 || state == antennaState) return;
        antennaState = state;
        Utils::println(String("GPS: antenna ") + (state == Casic::ANT_OK ? "OK" : (state == Casic::ANT_OPEN ? "OPEN (no antenna)" : "SHORT circuit")));
    }

    uint8_t module()        { return moduleType; }
    uint8_t antenna()       { return antennaState; }
    uint8_t activeMask()    { return maskValue; }

}

#else

namespace GNSS_Config {
    bool    available()         { return false; }
    void    apply(uint32_t)     {}
    void    poll()              {}
    uint8_t module()            { return 0; }
    uint8_t antenna()           { return 0; }
    uint8_t activeMask()        { return 0; }
}

#endif

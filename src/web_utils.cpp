/* Copyright (C) 2026 Ricardo Guzman - CA2RXU
 *
 * This file is part of LoRa APRS iGate.
 *
 * LoRa APRS iGate is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * LoRa APRS iGate is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with LoRa APRS iGate. If not, see <https://www.gnu.org/licenses/>.
 */

#include <ArduinoJson.h>
#include <WiFi.h>
#include "sat_gate.h"
#include "health_utils.h"
#include "wsjtx_utils.h"
#include "online_tasks.h"
#include "rx_modes.h"
#include "network_manager.h"
#include "configuration.h"
#include "lora_utils.h"
#include "fw_update.h"
#include "digi_utils.h"
#include "aprs_is_utils.h"
#include "psk_reporter.h"
#include "emergency_utils.h"
#include "web_utils.h"
#include "map_utils.h"
#include "display.h"
#include "utils.h"
#include "gnss_config.h"


extern Configuration               Config;
extern String                      versionNumber;
extern WiFiClient                  aprsIsClient;
extern NetManager              *networkManager;
extern uint32_t                    lastBeaconTx;
extern std::vector<ReceivedPacket> receivedPackets;

extern const char web_index_html[] asm("_binary_data_embed_index_html_gz_start");
extern const char web_index_html_end[] asm("_binary_data_embed_index_html_gz_end");
extern const size_t web_index_html_len = web_index_html_end - web_index_html;

// Declare external symbols for the embedded image data
extern const unsigned char favicon_data[] asm("_binary_data_embed_favicon_png_gz_start");
extern const unsigned char favicon_data_end[] asm("_binary_data_embed_favicon_png_gz_end");
extern const size_t favicon_data_len = favicon_data_end - favicon_data;

extern const unsigned char aprs_symbols_24_0_data[] asm("_binary_data_embed_aprs_symbols_24_0_png_gz_start");
extern const unsigned char aprs_symbols_24_0_data_end[] asm("_binary_data_embed_aprs_symbols_24_0_png_gz_end");
extern const size_t aprs_symbols_24_0_data_len = aprs_symbols_24_0_data_end - aprs_symbols_24_0_data;

extern const unsigned char aprs_symbols_24_1_data[] asm("_binary_data_embed_aprs_symbols_24_1_png_gz_start");
extern const unsigned char aprs_symbols_24_1_data_end[] asm("_binary_data_embed_aprs_symbols_24_1_png_gz_end");
extern const size_t aprs_symbols_24_1_data_len = aprs_symbols_24_1_data_end - aprs_symbols_24_1_data;

extern const unsigned char aprs_symbols_24_2_data[] asm("_binary_data_embed_aprs_symbols_24_2_png_gz_start");
extern const unsigned char aprs_symbols_24_2_data_end[] asm("_binary_data_embed_aprs_symbols_24_2_png_gz_end");
extern const size_t aprs_symbols_24_2_data_len = aprs_symbols_24_2_data_end - aprs_symbols_24_2_data;


namespace WEB_Utils {

    AsyncWebServer server(80);

    void handleNotFound(AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(404, "text/plain", "Not found");
        response->addHeader("Cache-Control", "max-age=3600");
        request->send(response);
    }

    void handleStatus(AsyncWebServerRequest *request) {
        request->send(200, "text/plain", "OK");
    }

    // Estado para el Panel de la WebUI (APRS LoRa+ iGate, EA7JRS)
    void handleStatusJson(AsyncWebServerRequest *request) {
        if(Config.webadmin.active && !request->authenticate(Config.webadmin.username.c_str(), Config.webadmin.password.c_str()))
            return request->requestAuthentication();
        JsonDocument doc;
        doc["version"]      = versionNumber;
        doc["board"]        = FW_Update::boardId();
        Online::fillStatus(doc);
        if (Config.wsjtx.active) {
            doc["wsjtx"]["datagrams"]   = WSJTX_Utils::datagrams();
            if (WSJTX_Utils::lastSeenSec() != 0xFFFFFFFFu) doc["wsjtx"]["age"] = WSJTX_Utils::lastSeenSec();
            doc["wsjtx"]["kHz"]         = (uint32_t)(WSJTX_Utils::dialHz() / 1000ULL);
            doc["wsjtx"]["mode"]        = WSJTX_Utils::mode();
        }
        doc["mode"]         = RxModes::name(LoRa_Utils::currentMode());     // modo que se escucha ahora mismo
        doc["mainMode"]     = RxModes::name(LoRa_Utils::mainMode());
        doc["scan"]         = LoRa_Utils::scanCount();
        doc["fmt"]["lora"]  = LoRa_Utils::formatCount(0);
        doc["fmt"]["fsk"]   = LoRa_Utils::formatCount(1);
        doc["fmt"]["ais"]   = LoRa_Utils::formatCount(2);
        doc["fmt"]["cw"]    = LoRa_Utils::formatCount(3);
        doc["fmt"]["sat"]   = LoRa_Utils::formatCount(4);
        doc["caps"]         = String("digi,igate,psk,emergency,validation,iaru,freqcal,modes") + ((LoRa_Utils::supportedModes() & (1u << RxModes::FSK)) ? ",fsk,cw" : "") + ",wsjtx" + ((SAT_Gate::available() && LoRa_Utils::satAvailable()) ? ",sat" : "") + (Online::available() ? ",online,autoupd" : "") + (GNSS_Config::available() ? ",gnss" : "") + (LoRa_Utils::carrierSupported() ? ",carrier" : "");
        doc["carrier"]      = LoRa_Utils::carrierActive();
        doc["iaruRegion"]   = LoRa_Utils::iaruRegion();         // la que usa el equipo: la elegida o la de su posicion
        if (GNSS_Config::available()) {                         // 0 sin respuesta, 1 u-blox M10, 2 L76K; antena: 1 OK, 2 abierta, 3 corto
            doc["gnss"]["module"]   = GNSS_Config::module();
            doc["gnss"]["antenna"]  = GNSS_Config::antenna();
            doc["gnss"]["mask"]     = GNSS_Config::activeMask();
        }
        doc["validated"]    = Utils::callsignVerified();      // lo que este firmware ya hace: la WebUI oculta el resto
        doc["uptimeSec"]    = (uint32_t)(millis() / 1000);
        doc["is"]           = APRS_IS_Utils::state() == 3;
        doc["isState"]      = APRS_IS_Utils::state();
        doc["isServer"]     = APRS_IS_Utils::serverId();
        doc["isUp"]         = APRS_IS_Utils::stats().rfToIs;
        doc["isDown"]       = APRS_IS_Utils::stats().isToRf;
        doc["isLimited"]    = APRS_IS_Utils::stats().rateLimited;
        doc["server"]       = APRS_IS_Utils::serverName();
        doc["wifi"]         = WiFi.RSSI();
        { int hh, mm, ss; doc["timeSrc"] = Utils::utcSource(hh, mm, ss); }      // 1 = GPS, 2 = NTP, 0 = sin hora (baliza horaria)
        const DIGI_Utils::Stats& d = DIGI_Utils::stats();
        doc["digi"]         = d.repeated;
        doc["dupes"]        = d.duplicates;
        doc["viscous"]      = d.viscousDropped;
        doc["limited"]      = d.rateLimited;
        doc["pskSent"]      = PSK_Reporter::reported();
        doc["pskPending"]   = PSK_Reporter::pending();
        EMERGENCY_Utils::toJson(doc["emergencies"].to<JsonArray>());
        Health::toJson(doc["health"].to<JsonObject>());         // reinicio, memoria, vigilancia y cola de emision (EA7JRS)
        String out;
        serializeJson(doc, out);
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", out);
        response->addHeader("Cache-Control", "no-store");
        request->send(response);
    }

    void handleHome(AsyncWebServerRequest *request) {
        if(Config.webadmin.active && !request->authenticate(Config.webadmin.username.c_str(), Config.webadmin.password.c_str()))
            return request->requestAuthentication();

        AsyncWebServerResponse *response = request->beginResponse(200, "text/html", (const uint8_t*)web_index_html, web_index_html_len);
        response->addHeader("Content-Encoding", "gzip");
        request->send(response);
    }

    void handleFavicon(AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(200, "image/x-icon", (const uint8_t*)favicon_data, favicon_data_len);
        response->addHeader("Content-Encoding", "gzip");
        request->send(response);
    }

    void handleAprsSymbols24Primary(AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(
            200,
            "image/png",
            (const uint8_t*)aprs_symbols_24_0_data,
            aprs_symbols_24_0_data_len
        );
        response->addHeader("Content-Encoding", "gzip");
        response->addHeader("Cache-Control", "max-age=3600");
        request->send(response);
    }

    void handleAprsSymbols24Alternate(AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(
            200,
            "image/png",
            (const uint8_t*)aprs_symbols_24_1_data,
            aprs_symbols_24_1_data_len
        );
        response->addHeader("Content-Encoding", "gzip");
        response->addHeader("Cache-Control", "max-age=3600");
        request->send(response);
    }

    void handleAprsSymbols24Overlay(AsyncWebServerRequest *request) {
        AsyncWebServerResponse *response = request->beginResponse(
            200,
            "image/png",
            (const uint8_t*)aprs_symbols_24_2_data,
            aprs_symbols_24_2_data_len
        );
        response->addHeader("Content-Encoding", "gzip");
        response->addHeader("Cache-Control", "max-age=3600");
        request->send(response);
    }

    void handleReadConfiguration(AsyncWebServerRequest *request) {
        if(Config.webadmin.active && !request->authenticate(Config.webadmin.username.c_str(), Config.webadmin.password.c_str()))
            return request->requestAuthentication();

        File file = SPIFFS.open("/igate_conf.json");

        String fileContent;
        while(file.available()){
            fileContent += String((char)file.read());
        }

        request->send(200, "application/json", fileContent);
    }

    void handleReceivedPackets(AsyncWebServerRequest *request) {
        JsonDocument data;

        for (int i = 0; i < receivedPackets.size(); i++) {
            data[i]["rxDate"]   = receivedPackets[i].rxDate;
            data[i]["rxTime"]   = receivedPackets[i].rxTime;
            data[i]["packet"]   = receivedPackets[i].packet;
            data[i]["RSSI"]     = receivedPackets[i].RSSI;
            data[i]["FreqErr"]  = receivedPackets[i].freqError;
            data[i]["SNR"]      = receivedPackets[i].SNR;
            data[i]["fmt"]      = receivedPackets[i].format;
        }

        String buffer;

        serializeJson(data, buffer);

        request->send(200, "application/json", buffer);
    }

    void handleStations(AsyncWebServerRequest *request) {
        request->send(200, "application/json", MAP_Utils::getStationsJson());
    }

    void handleWriteConfiguration(AsyncWebServerRequest *request) {
        Serial.println("Got new Configuration Data from www");

        auto getParamStringSafe = [&](const String& name, const String& defaultValue = "") -> String {
            if (request->hasParam(name, true)) {
                return request->getParam(name, true)->value();
            }
            return defaultValue;
        };

        auto getParamIntSafe = [&](const String& name, int defaultValue = 0) -> int {
            if (request->hasParam(name, true)) {
                return request->getParam(name, true)->value().toInt();
            }
            return defaultValue;
        };

        auto getParamFloatSafe = [&](const String& name, float defaultValue = 0.0) -> float {
            if (request->hasParam(name, true)) {
                return request->getParam(name, true)->value().toFloat();
            }
            return defaultValue;
        };

        auto getParamDoubleSafe = [&](const String& name, double defaultValue = 0.0) -> double {
            if (request->hasParam(name, true)) {
                return request->getParam(name, true)->value().toDouble();
            }
            return defaultValue;
        };

        int networks = getParamIntSafe("wifi.APs");

        Config.wifiAPs = {};

        for (int i = 0; i < networks; i++) {
            WiFi_AP wifiap;
            wifiap.ssid                   = getParamStringSafe("wifi.AP." + String(i) + ".ssid");
            wifiap.password               = getParamStringSafe("wifi.AP." + String(i) + ".password");

            Config.wifiAPs.push_back(wifiap);
        }

        Config.startupDelay                 = getParamIntSafe("startupDelay", Config.startupDelay);

        Config.callsign                     = getParamStringSafe("callsign", Config.callsign);
        Config.tacticalCallsign             = getParamStringSafe("tacticalCallsign", Config.tacticalCallsign);
        Config.wifiAutoAP.enabled           = request->hasParam("wifi.autoAP.enabled", true);
        Config.wifiAutoAP.password          = getParamStringSafe("wifi.autoAP.password", Config.wifiAutoAP.password);
        Config.wifiAutoAP.timeout           = getParamIntSafe("wifi.autoAP.timeout", Config.wifiAutoAP.timeout);

        Config.aprs_is.active               = request->hasParam("aprs_is.active", true);
        if (Config.aprs_is.active) {
            Config.aprs_is.messagesToRF     = request->hasParam("aprs_is.messagesToRF", true);
            Config.aprs_is.objectsToRF      = request->hasParam("aprs_is.objectsToRF", true);
            Config.aprs_is.is2Metadata      = request->hasParam("aprs_is.is2Metadata", true);
            Config.aprs_is.server           = getParamStringSafe("aprs_is.server", Config.aprs_is.server);
            Config.aprs_is.serverAuto       = request->hasParam("aprs_is.serverAuto", true);
            Config.aprs_is.passcode         = getParamStringSafe("aprs_is.passcode", Config.aprs_is.passcode);
            Config.aprs_is.port             = getParamIntSafe("aprs_is.port", Config.aprs_is.port);
            Config.aprs_is.filter           = getParamStringSafe("aprs_is.filter", Config.aprs_is.filter);
        }

        Config.beacon.interval              = getParamIntSafe("beacon.interval", Config.beacon.interval);
        if (Config.beacon.interval < 20) Config.beacon.interval = 20;   // minimo 20 min (etiqueta del canal, EA7JRS)
        Config.beacon.sendViaAPRSIS         = request->hasParam("beacon.sendViaAPRSIS", true);
        Config.beacon.sendViaRF             = request->hasParam("beacon.sendViaRF", true);
        Config.beacon.beaconFreq            = getParamIntSafe("beacon.beaconFreq", Config.beacon.beaconFreq);
        Config.beacon.latitude              = getParamDoubleSafe("beacon.latitude", Config.beacon.latitude);
        Config.beacon.longitude             = getParamDoubleSafe("beacon.longitude", Config.beacon.longitude);
        Config.beacon.comment               = getParamStringSafe("beacon.comment", Config.beacon.comment);
        Config.beacon.phgMode               = getParamIntSafe("beacon.phgMode", Config.beacon.phgMode);
        Config.beacon.phgPowerW             = getParamIntSafe("beacon.phgPowerW", Config.beacon.phgPowerW);
        Config.beacon.phgHeightFt           = getParamIntSafe("beacon.phgHeightFt", Config.beacon.phgHeightFt);
        Config.beacon.phgGainDbi            = getParamIntSafe("beacon.phgGainDbi", Config.beacon.phgGainDbi);
        Config.beacon.phgDir                = getParamIntSafe("beacon.phgDir", Config.beacon.phgDir);
        Config.beacon.dfsStrength           = getParamIntSafe("beacon.dfsStrength", Config.beacon.dfsStrength);
        Config.beacon.rfCommentEveryXBeacons = getParamIntSafe("beacon.rfCommentEveryXBeacons", Config.beacon.rfCommentEveryXBeacons);
        Config.beacon.overlay               = getParamStringSafe("beacon.overlay", Config.beacon.overlay);
        Config.beacon.symbol                = getParamStringSafe("beacon.symbol", Config.beacon.symbol);
        Config.beacon.path                  = getParamStringSafe("beacon.path", Config.beacon.path);

        Config.beacon.statusActive          = request->hasParam("beacon.statusActive", true);
        if (Config.beacon.statusActive) {
            Config.beacon.statusPacket      = getParamStringSafe("beacon.statusPacket", Config.beacon.statusPacket);
        }

        Config.beacon.gpsActive             = request->hasParam("beacon.gpsActive", true);
        Config.beacon.timestamp             = request->hasParam("beacon.timestamp", true);
        Config.beacon.timeBeaconMode        = constrain(getParamIntSafe("beacon.timeBeaconMode", Config.beacon.timeBeaconMode), 0, 2);
        Config.beacon.timeBeaconHour        = constrain(getParamIntSafe("beacon.timeBeaconHour", Config.beacon.timeBeaconHour), 0, 23);
        Config.beacon.timeBeaconMinute      = constrain(getParamIntSafe("beacon.timeBeaconMinute", Config.beacon.timeBeaconMinute), 0, 59);
        Config.beacon.ambiguityLevel        = getParamIntSafe("beacon.ambiguityLevel", Config.beacon.ambiguityLevel);

        Config.personalNote                 = getParamStringSafe("personalNote", Config.personalNote);

        Config.blacklist                    = getParamStringSafe("blacklist", Config.blacklist);

        Config.igate.heardWindowMin         = constrain(getParamIntSafe("igate.heardWindowMin", Config.igate.heardWindowMin), 5, 240);
        Config.igate.maxHops                = constrain(getParamIntSafe("igate.maxHops", Config.igate.maxHops), 0, 7);
        Config.igate.txLimitPerMin          = constrain(getParamIntSafe("igate.txLimitPerMin", Config.igate.txLimitPerMin), 0, 30);
        Config.igate.courtesyPosit          = request->hasParam("igate.courtesyPosit", true);
        if (request->hasParam("sat.present", true)) {
            Config.sat.active                   = request->hasParam("sat.active", true);
            Config.sat.minElevation             = constrain(getParamIntSafe("sat.minElevation", Config.sat.minElevation), 0, 60);
            Config.sat.follow                   = getParamStringSafe("sat.follow", "");
            Config.sat.ignore                   = getParamStringSafe("sat.ignore", "");
            Config.sat.gate                     = request->hasParam("sat.gate", true);
        }
        if (request->hasParam("wsjtx.present", true)) {
            Config.wsjtx.active                 = request->hasParam("wsjtx.active", true);
            Config.wsjtx.port                   = constrain(getParamIntSafe("wsjtx.port", Config.wsjtx.port), 1024, 65535);
            Config.wsjtx.group                  = getParamStringSafe("wsjtx.group", "");
            Config.wsjtx.calls                  = getParamStringSafe("wsjtx.calls", "");
        }
        if (request->hasParam("update.present", true)) {
            Config.update.notify                = request->hasParam("update.notify", true);
            Config.update.automatic             = getParamStringSafe("update.mode", "manual") == "auto";
            Config.update.windowFrom            = constrain(getParamIntSafe("update.windowFrom", Config.update.windowFrom), 0, 23);
            Config.update.windowTo              = constrain(getParamIntSafe("update.windowTo", Config.update.windowTo), 0, 23);
        }
        if (request->hasParam("modes.present", true)) {     // la WebUI que conoce los modos manda el grupo entero
            Config.igate.gateFsk                = request->hasParam("igate.gateFsk", true);
            Config.igate.gateAis                = request->hasParam("igate.gateAis", true);
            Config.igate.gateCw                 = request->hasParam("igate.gateCw", true);
            Config.cwRx.freq                    = getParamIntSafe("cw.freq", Config.cwRx.freq);
            Config.cwRx.wpm                     = constrain(getParamIntSafe("cw.wpm", Config.cwRx.wpm), 5, 40);
            Config.rxModes.mainMode             = getParamStringSafe("radio.mode", Config.rxModes.mainMode);
            Config.rxModes.returnMain           = request->hasParam("scan.returnMain", true);
            for (int i = 0; i < RxModes::COUNT; i++) {
                const String key = String("scan.") + RxModes::name(i);
                Config.rxModes.on[i]            = request->hasParam(key + ".on", true);
                Config.rxModes.dwellSec[i]      = constrain(getParamIntSafe(key + ".dwell", Config.rxModes.dwellSec[i]), RxModes::MIN_DWELL, RxModes::MAX_DWELL);
            }
            Config.fsk.freq                     = getParamIntSafe("fsk.freq", Config.fsk.freq);
            Config.fsk.bitRate                  = constrain(getParamIntSafe("fsk.bitRate", Config.fsk.bitRate), 1200, 19200);
            Config.fsk.deviation                = constrain(getParamIntSafe("fsk.deviation", Config.fsk.deviation), 600, 20000);
            Config.fsk.rxBw                     = constrain(getParamIntSafe("fsk.rxBw", Config.fsk.rxBw), 4800, 467000);
            Config.fsk.fx25                     = request->hasParam("fsk.fx25", true);
            Config.fsk.il2p                     = request->hasParam("fsk.il2p", true);
            Config.loramodule.cadFskRssi        = constrain(getParamIntSafe("lora.cadFskRssi", Config.loramodule.cadFskRssi), -130, -40);
        }

        Config.validation.callsign          = getParamStringSafe("validation.callsign", "");
        Config.validation.dmrId             = (uint32_t)getParamIntSafe("validation.dmrId", 0);

        if (request->hasParam("gps.present", true)) {       // el grupo GNSS solo va en el formulario de las placas que lo tienen
            Config.gps.useGps              = request->hasParam("gps.useGps", true);
            Config.gps.useGalileo          = request->hasParam("gps.useGalileo", true);
            Config.gps.useBeidou           = request->hasParam("gps.useBeidou", true);
            Config.gps.useGlonass          = request->hasParam("gps.useGlonass", true);
            Config.gps.useQzss             = request->hasParam("gps.useQzss", true);
            Config.gps.useSbas             = request->hasParam("gps.useSbas", true);
            Config.gps.assistNow           = request->hasParam("gps.assistNow", true);
            Config.gps.sbasDiffCorr        = request->hasParam("gps.sbasDiffCorr", true);
            Config.gps.sbasRanging         = request->hasParam("gps.sbasRanging", true);
            Config.gps.sbasIntegrity       = request->hasParam("gps.sbasIntegrity", true);
            Config.gps.ppsEnabled          = request->hasParam("gps.ppsEnabled", true);
            Config.gps.ppsRising           = request->hasParam("gps.ppsRising", true);
            Config.gps.nmeaLean            = request->hasParam("gps.nmeaLean", true);
            Config.gps.dynModel            = constrain(getParamIntSafe("gps.dynModel", Config.gps.dynModel), 0, 9);
            Config.gps.rateMs              = constrain(getParamIntSafe("gps.rateMs", Config.gps.rateMs), 1000, 10000);
            Config.gps.minElev             = constrain(getParamIntSafe("gps.minElev", Config.gps.minElev), 0, 30);
            Config.gps.staticHoldCms       = constrain(getParamIntSafe("gps.staticHoldCms", Config.gps.staticHoldCms), 0, 255);
            Config.gps.staticHoldDistM     = constrain(getParamIntSafe("gps.staticHoldDistM", Config.gps.staticHoldDistM), 0, 1000);
            Config.gps.ppsFreqHz           = constrain(getParamIntSafe("gps.ppsFreqHz", Config.gps.ppsFreqHz), 1, 10);
            Config.gps.ppsLenMs            = constrain(getParamIntSafe("gps.ppsLenMs", Config.gps.ppsLenMs), 1, 500);
            Config.gps.ppsCableDelayNs     = constrain(getParamIntSafe("gps.ppsCableDelayNs", Config.gps.ppsCableDelayNs), -32000, 32000);
            Config.gps.ppsUserDelayNs      = constrain(getParamIntSafe("gps.ppsUserDelayNs", Config.gps.ppsUserDelayNs), -1000000, 1000000);
        }
        Config.pskReporter.active           = request->hasParam("pskReporter.active", true);
        Config.pskReporter.antenna          = getParamStringSafe("pskReporter.antenna", Config.pskReporter.antenna);

        Config.digi.mode                    = getParamIntSafe("digi.mode", Config.digi.mode);
        Config.digi.ecoMode                 = getParamIntSafe("digi.ecoMode", Config.digi.ecoMode);
        Config.digi.backupDigiMode          = request->hasParam("digi.backupDigiMode", true);
        Config.digi.maxHops                 = constrain(getParamIntSafe("digi.maxHops", Config.digi.maxHops), 1, 3);
        Config.digi.aliases                 = getParamStringSafe("digi.aliases", Config.digi.aliases);
        Config.digi.directOnly              = request->hasParam("digi.directOnly", true);
        Config.digi.dupeSec                 = constrain(getParamIntSafe("digi.dupeSec", Config.digi.dupeSec), 5, 120);
        Config.digi.viscousSec              = constrain(getParamIntSafe("digi.viscousSec", Config.digi.viscousSec), 0, 8);
        Config.digi.ratePerMin              = constrain(getParamIntSafe("digi.ratePerMin", Config.digi.ratePerMin), 0, 60);
        Config.digi.srcRatePerMin           = constrain(getParamIntSafe("digi.srcRatePerMin", Config.digi.srcRatePerMin), 0, 30);
        Config.digi.trapExcess              = request->hasParam("digi.trapExcess", true);

        Config.loramodule.rxActive          = request->hasParam("lora.rxActive", true);
        Config.loramodule.rxFreq            = getParamIntSafe("lora.rxFreq", Config.loramodule.rxFreq);
        Config.loramodule.rxSpreadingFactor = getParamIntSafe("lora.rxSpreadingFactor", Config.loramodule.rxSpreadingFactor);
        Config.loramodule.rxCodingRate4     = getParamIntSafe("lora.rxCodingRate4", Config.loramodule.rxCodingRate4);
        Config.loramodule.rxSignalBandwidth = getParamIntSafe("lora.rxSignalBandwidth", Config.loramodule.rxSignalBandwidth);
        Config.loramodule.txActive          = request->hasParam("lora.txActive", true);
        Config.loramodule.txFreq            = getParamIntSafe("lora.txFreq", Config.loramodule.txFreq);
        Config.loramodule.txSpreadingFactor = getParamIntSafe("lora.txSpreadingFactor", Config.loramodule.txSpreadingFactor);
        Config.loramodule.txCodingRate4     = getParamIntSafe("lora.txCodingRate4", Config.loramodule.txCodingRate4);
        Config.loramodule.txSignalBandwidth = getParamIntSafe("lora.txSignalBandwidth", Config.loramodule.txSignalBandwidth);
        Config.loramodule.power             = LoRa_Utils::validPower(getParamIntSafe("lora.power", Config.loramodule.power));  // saved as the power the radio chip really uses
        if (Config.loramodule.txActive)
            Config.loramodule.cadActive     = request->hasParam("lora.cadActive", true);
        Config.loramodule.freqCorrPpm       = constrain(getParamDoubleSafe("lora.freqCorrPpm", Config.loramodule.freqCorrPpm), -50.0, 50.0);
        Config.loramodule.iaruRegion        = constrain(getParamIntSafe("lora.iaruRegion", Config.loramodule.iaruRegion), 0, 3);

        Config.display.alwaysOn             = request->hasParam("display.alwaysOn", true);
        if (!Config.display.alwaysOn) {
            Config.display.timeout          = getParamIntSafe("display.timeout", Config.display.timeout);
        }
        Config.display.turn180              = request->hasParam("display.turn180", true);

        Config.battery.sendInternalVoltage          = request->hasParam("battery.sendInternalVoltage", true);
        Config.battery.monitorInternalVoltage       = request->hasParam("battery.monitorInternalVoltage", true);
        if (Config.battery.monitorInternalVoltage) {
            Config.battery.internalSleepVoltage     = getParamFloatSafe("battery.internalSleepVoltage", Config.battery.internalSleepVoltage);
        }

        Config.battery.sendExternalVoltage          = request->hasParam("battery.sendExternalVoltage", true);
        if (Config.battery.sendExternalVoltage) {
            Config.battery.useExternalI2CSensor     = request->hasParam("battery.useExternalI2CSensor", true);
        }
        if (Config.battery.sendExternalVoltage) {
            Config.battery.externalVoltagePin       = getParamIntSafe("battery.externalVoltagePin", Config.battery.externalVoltagePin);
            Config.battery.voltageDividerR1         = getParamFloatSafe("battery.voltageDividerR1", Config.battery.voltageDividerR1);
            Config.battery.voltageDividerR2         = getParamFloatSafe("battery.voltageDividerR2", Config.battery.voltageDividerR2);
        }
        Config.battery.monitorExternalVoltage       = request->hasParam("battery.monitorExternalVoltage", true);
        if (Config.battery.monitorExternalVoltage) {
            Config.battery.externalSleepVoltage     = getParamFloatSafe("battery.externalSleepVoltage", Config.battery.externalSleepVoltage);
        }
        Config.battery.sendVoltageAsTelemetry       = request->hasParam("battery.sendVoltageAsTelemetry", true);

        Config.wxsensor.active                      = request->hasParam("wxsensor.active", true);
        if (Config.wxsensor.active) {
            Config.wxsensor.heightCorrection        = getParamIntSafe("wxsensor.heightCorrection", Config.wxsensor.heightCorrection);
            Config.wxsensor.temperatureCorrection   = getParamFloatSafe("wxsensor.temperatureCorrection", Config.wxsensor.temperatureCorrection);
            Config.beacon.symbol = "_";
        }

        Config.syslog.active                    = request->hasParam("syslog.active", true);
        if (Config.syslog.active) {
            Config.syslog.server                = getParamStringSafe("syslog.server", Config.syslog.server);
            Config.syslog.port                  = getParamIntSafe("syslog.port", Config.syslog.port);
            Config.syslog.logBeaconOverTCPIP    = request->hasParam("syslog.logBeaconOverTCPIP", true);
        }

        Config.tnc.enableServer             = request->hasParam("tnc.enableServer", true);
        Config.tnc.enableSerial             = request->hasParam("tnc.enableSerial", true);
        Config.tnc.acceptOwn                = request->hasParam("tnc.acceptOwn", true);
        Config.tnc.aprsBridgeActive         = request->hasParam("tnc.aprsBridgeActive", true);
        Config.tnc.kissProtocol             = getParamStringSafe("tnc.kissProtocol", Config.tnc.kissProtocol ? "KISS" : "TNC2") != "TNC2";

        Config.mqtt.active                  = request->hasParam("mqtt.active", true);
        if (Config.mqtt.active) {
            Config.mqtt.server              = getParamStringSafe("mqtt.server", Config.mqtt.server);
            Config.mqtt.topic               = getParamStringSafe("mqtt.topic", Config.mqtt.topic);
            Config.mqtt.username            = getParamStringSafe("mqtt.username", Config.mqtt.username);
            Config.mqtt.password            = getParamStringSafe("mqtt.password", Config.mqtt.password);
            Config.mqtt.port                = getParamIntSafe("mqtt.port", Config.mqtt.port);
            Config.mqtt.beaconOverMqtt      = request->hasParam("mqtt.beaconOverMqtt", true);
            Config.mqtt.emergency           = request->hasParam("mqtt.emergency", true);
        }

        Config.rebootMode                   = request->hasParam("other.rebootMode", true);
        if (Config.rebootMode) {
            Config.rebootModeTime           = getParamIntSafe("other.rebootModeTime", Config.rebootModeTime);
        }

        Config.ota.username                 = getParamStringSafe("ota.username", Config.ota.username);
        Config.ota.password                 = getParamStringSafe("ota.password", Config.ota.password);

        Config.webadmin.active              = request->hasParam("webadmin.active", true);
        if (Config.webadmin.active) {
            Config.webadmin.username        = getParamStringSafe("webadmin.username", Config.webadmin.username);
            Config.webadmin.password        = getParamStringSafe("webadmin.password", Config.webadmin.password);
        }

        Config.remoteManagement.managers    = getParamStringSafe("remoteManagement.managers", Config.remoteManagement.managers);
        Config.remoteManagement.rfOnly      = request->hasParam("remoteManagement.rfOnly", true);

        Config.ntp.server                   = getParamStringSafe("ntp.server", Config.ntp.server);
        Config.ntp.gmtCorrection            = getParamFloatSafe("ntp.gmtCorrection", Config.ntp.gmtCorrection);

        Config.rememberStationTime          = getParamIntSafe("other.rememberStationTime", Config.rememberStationTime);

        bool saveSuccess = Config.writeFile();

        if (saveSuccess) {
            Serial.println("Configuration saved successfully");
            AsyncWebServerResponse *response = request->beginResponse(302, "text/html", "");
            response->addHeader("Location", "/?success=1");
            request->send(response);

            displayToggle(false);
            delay(500);
            ESP.restart();
        } else {
            Serial.println("Error saving configuration!");
            String errorPage = "<!DOCTYPE html><html><head><title>Error</title></head><body>";
            errorPage += "<h1>Configuration Error:</h1>";
            errorPage += "<p>Couldn't save new configuration. Please try again.</p>";
            errorPage += "<a href='/'>Back</a></body></html>";

            AsyncWebServerResponse *response = request->beginResponse(500, "text/html", errorPage);
            request->send(response);
        }
    }

    void handleAction(AsyncWebServerRequest *request) {
        String type = request->getParam("type", false)->value();

        if (type == "send-beacon") {
            lastBeaconTx = 0;

            request->send(200, "text/plain", "Beacon will be sent in a while");
        } else if (type == "carrier") {                 // calibracion de frecuencia: portadora sin modular en la frecuencia de emision
            int seconds = request->hasParam("s", false) ? request->getParam("s", false)->value().toInt() : 10;
            const int result = LoRa_Utils::requestCarrier(seconds);
            if (result == 0)        request->send(200, "text/plain", "Carrier on");
            else if (result == 1)   request->send(409, "text/plain", "This radio chip cannot emit a carrier");
            else if (result == 2)   request->send(403, "text/plain", "Callsign not validated or transmission disabled");
            else                    request->send(409, "text/plain", "Carrier already on");
        } else if (type == "validate") {                // el equipo consulta radioid.net con su conexion; el resultado va en status.json
            const String call = request->hasParam("call", false) ? request->getParam("call", false)->value() : Config.callsign;
            const uint32_t id = request->hasParam("id", false) ? (uint32_t)request->getParam("id", false)->value().toInt() : 0;
            if (!Online::available()) request->send(503, "text/plain", "Not available in this build");
            else { Online::requestValidation(call, id); request->send(200, "text/plain", "Validation started"); }
        } else if (type == "update-check") {
            Online::requestUpdateCheck();
            request->send(200, "text/plain", "Checking");
        } else if (type == "update-install") {
            Online::requestInstall();
            request->send(200, "text/plain", "Installing");
        } else if (type == "reboot") {
            displayToggle(false);
            ESP.restart();
        } else {
            request->send(404, "text/plain", "Not Found");
        }
    }

    void setup() {
        if (Config.digi.ecoMode == 0 && networkManager->hasActiveInterface()) {  // no WiFi STA/AP or Ethernet started = no TCP/IP stack
            server.on("/", HTTP_GET, handleHome);
            server.on("/status", HTTP_GET, handleStatus);
            server.on("/status.json", HTTP_GET, handleStatusJson);
            server.on("/received-packets.json", HTTP_GET, handleReceivedPackets);
            server.on("/stations.json", HTTP_GET, handleStations);
            server.on("/configuration.json", HTTP_GET, handleReadConfiguration);
            server.on("/configuration.json", HTTP_POST, handleWriteConfiguration);
            server.on("/action", HTTP_POST, handleAction);
            server.on("/sat.json", HTTP_GET, [](AsyncWebServerRequest *request) {        // satelites: seguidos, pasos y el que se escucha
                AsyncWebServerResponse *response = request->beginResponse(200, "application/json", SAT_Gate::statusJson());
                response->addHeader("Cache-Control", "no-store");
                request->send(response);
            });
            server.on("/wsjtx.json", HTTP_GET, [](AsyncWebServerRequest *request) {     // lo decodificado por WSJT-X
                AsyncWebServerResponse *response = request->beginResponse(200, "application/json", WSJTX_Utils::listJson());
                response->addHeader("Cache-Control", "no-store");
                request->send(response);
            });
            server.on("/favicon.png", HTTP_GET, handleFavicon);
            server.on("/aprs-symbols-24-0.png", HTTP_GET, handleAprsSymbols24Primary);
            server.on("/aprs-symbols-24-1.png", HTTP_GET, handleAprsSymbols24Alternate);
            server.on("/aprs-symbols-24-2.png", HTTP_GET, handleAprsSymbols24Overlay);

            FW_Update::registerRoutes(server);     // informacion y actualizacion propias (sustituyen a ElegantOTA)

            server.onNotFound(handleNotFound);

            server.begin();
        }
    }

}
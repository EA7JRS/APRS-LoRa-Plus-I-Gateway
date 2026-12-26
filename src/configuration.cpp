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
#if defined(ARDUINO_ARCH_RP2040)
#include <LittleFS.h>
#define IGATE_FS LittleFS
#define IGATE_FS_BEGIN() LittleFS.begin()
#define IGATE_RESTART() rp2040.restart()
#else
#include <SPIFFS.h>
#define IGATE_FS SPIFFS
#define IGATE_FS_BEGIN() SPIFFS.begin(false)
#define IGATE_RESTART() ESP.restart()
#endif
#include "rx_modes.h"
#include "configuration.h"
#include "board_pinout.h"
#include "display.h"
#include "station_check.h"
#include "fsk_params.h"

extern String versionNumber;


bool shouldSleepStop = true;


bool Configuration::writeFile() {
    Serial.println("Saving configuration...");

    JsonDocument data;
    File configFile = IGATE_FS.open("/igate_conf.json", "w");

    if (!configFile) {
        Serial.println("Error: Could not open config file for writing");
        return false;
    }
    try {

        if (wifiAPs[0].ssid != "") { // We don't want to save Auto AP empty SSID
            for (int i = 0; i < wifiAPs.size(); i++) {
                data["wifi"]["AP"][i]["ssid"] = wifiAPs[i].ssid;
                data["wifi"]["AP"][i]["password"] = wifiAPs[i].password;
            }
        }

        data["other"]["startupDelay"]               = startupDelay;

        data["wifi"]["autoAP"]["enabled"]           = wifiAutoAP.enabled;
        data["wifi"]["autoAP"]["password"]          = wifiAutoAP.password;
        data["wifi"]["autoAP"]["timeout"]           = wifiAutoAP.timeout;

        callsign.trim();
        data["callsign"]                            = callsign;
        tacticalCallsign.trim();
        data["tacticalCallsign"]                    = tacticalCallsign;

        data["aprs_is"]["active"]                   = aprs_is.active;
        data["aprs_is"]["passcode"]                 = aprs_is.passcode;
        data["aprs_is"]["server"]                   = aprs_is.server;
        data["aprs_is"]["serverAuto"]               = aprs_is.serverAuto;
        data["aprs_is"]["port"]                     = aprs_is.port;
        data["aprs_is"]["filter"]                   = aprs_is.filter;
        data["aprs_is"]["messagesToRF"]             = aprs_is.messagesToRF;
        data["aprs_is"]["objectsToRF"]              = aprs_is.objectsToRF;
        data["aprs_is"]["is2Metadata"]              = aprs_is.is2Metadata;

        data["beacon"]["comment"]                   = beacon.comment;
        data["beacon"]["rfCommentEveryXBeacons"]    = beacon.rfCommentEveryXBeacons;
        data["beacon"]["phgMode"]                   = beacon.phgMode;
        data["beacon"]["phgPowerW"]                 = beacon.phgPowerW;
        data["beacon"]["phgHeightFt"]               = beacon.phgHeightFt;
        data["beacon"]["phgGainDbi"]                = beacon.phgGainDbi;
        data["beacon"]["phgDir"]                    = beacon.phgDir;
        data["beacon"]["dfsStrength"]               = beacon.dfsStrength;
        data["beacon"]["interval"]                  = beacon.interval;
        // 8 decimales siempre: ArduinoJson guarda 9 cifras significativas en total y a una longitud de tres cifras le quitaba el octavo
        data["beacon"]["latitude"]                  = serialized(String(beacon.latitude, 8));
        data["beacon"]["longitude"]                 = serialized(String(beacon.longitude, 8));
        data["beacon"]["overlay"]                   = beacon.overlay;
        data["beacon"]["symbol"]                    = beacon.symbol;
        data["beacon"]["path"]                      = beacon.path;

        data["beacon"]["sendViaAPRSIS"]             = beacon.sendViaAPRSIS;
        data["beacon"]["sendViaRF"]                 = beacon.sendViaRF;
        data["beacon"]["beaconFreq"]                = beacon.beaconFreq;

        data["beacon"]["statusActive"]              = beacon.statusActive;
        data["beacon"]["statusPacket"]              = beacon.statusPacket;

        data["beacon"]["gpsActive"]                 = beacon.gpsActive;
        data["beacon"]["timestamp"]                 = beacon.timestamp;
        data["beacon"]["timeBeaconMode"]            = beacon.timeBeaconMode;
        data["beacon"]["timeBeaconHour"]            = beacon.timeBeaconHour;
        data["beacon"]["timeBeaconMinute"]          = beacon.timeBeaconMinute;
        #if !defined(HAS_GPS)
            data["beacon"]["gpsActive"]             = false;
        #endif
        data["beacon"]["ambiguityLevel"]            = beacon.ambiguityLevel;

        data["personalNote"]                        = personalNote;

        data["blacklist"]                           = blacklist;

        data["igate"]["heardWindowMin"]             = igate.heardWindowMin;
        data["igate"]["maxHops"]                    = igate.maxHops;
        data["igate"]["txLimitPerMin"]              = igate.txLimitPerMin;
        data["igate"]["courtesyPosit"]              = igate.courtesyPosit;
        data["igate"]["gateFsk"]                    = igate.gateFsk;
        data["igate"]["gateAis"]                    = igate.gateAis;
        data["igate"]["gateCw"]                     = igate.gateCw;
        data["cw"]["freq"]                          = cwRx.freq;
        data["cw"]["wpm"]                           = cwRx.wpm;

        data["radio"]["mode"]                       = rxModes.mainMode;
        data["scan"]["returnMain"]                  = rxModes.returnMain;
        for (int i = 0; i < RxModes::COUNT; i++) {
            data["scan"]["p"][i]["id"]              = RxModes::name(i);
            data["scan"]["p"][i]["on"]              = rxModes.on[i];
            data["scan"]["p"][i]["dwell"]           = rxModes.dwellSec[i];
        }
        data["update"]["notify"]                    = update.notify;
        data["update"]["mode"]                      = update.automatic ? "auto" : "manual";
        data["update"]["windowFrom"]                = update.windowFrom;
        data["update"]["windowTo"]                  = update.windowTo;
        data["fsk"]["freq"]                         = fsk.freq;
        data["fsk"]["bitRate"]                      = fsk.bitRate;
        data["fsk"]["deviation"]                    = fsk.deviation;
        data["fsk"]["rxBw"]                         = fsk.rxBw;
        data["fsk"]["fx25"]                         = fsk.fx25;
        data["fsk"]["il2p"]                         = fsk.il2p;

        data["gps"]["useGps"]                      = gps.useGps;
        data["gps"]["useGalileo"]                  = gps.useGalileo;
        data["gps"]["useBeidou"]                   = gps.useBeidou;
        data["gps"]["useGlonass"]                  = gps.useGlonass;
        data["gps"]["useQzss"]                     = gps.useQzss;
        data["gps"]["useSbas"]                     = gps.useSbas;
        data["gps"]["assistNow"]                   = gps.assistNow;
        data["gps"]["sbasDiffCorr"]                = gps.sbasDiffCorr;
        data["gps"]["sbasRanging"]                 = gps.sbasRanging;
        data["gps"]["sbasIntegrity"]               = gps.sbasIntegrity;
        data["gps"]["ppsEnabled"]                  = gps.ppsEnabled;
        data["gps"]["ppsRising"]                   = gps.ppsRising;
        data["gps"]["nmeaLean"]                    = gps.nmeaLean;
        data["gps"]["dynModel"]                    = gps.dynModel;
        data["gps"]["rateMs"]                      = gps.rateMs;
        data["gps"]["minElev"]                     = gps.minElev;
        data["gps"]["staticHoldCms"]               = gps.staticHoldCms;
        data["gps"]["staticHoldDistM"]             = gps.staticHoldDistM;
        data["gps"]["ppsFreqHz"]                   = gps.ppsFreqHz;
        data["gps"]["ppsLenMs"]                    = gps.ppsLenMs;
        data["gps"]["ppsCableDelayNs"]             = gps.ppsCableDelayNs;
        data["gps"]["ppsUserDelayNs"]              = gps.ppsUserDelayNs;
        data["pskReporter"]["active"]               = pskReporter.active;
        data["pskReporter"]["antenna"]              = pskReporter.antenna;
        data["sat"]["active"]                       = sat.active;
        data["sat"]["minElevation"]                 = sat.minElevation;
        data["sat"]["follow"]                       = sat.follow;
        data["sat"]["ignore"]                       = sat.ignore;
        data["sat"]["gate"]                         = sat.gate;
        data["wsjtx"]["active"]                     = wsjtx.active;
        data["wsjtx"]["port"]                       = wsjtx.port;
        data["wsjtx"]["group"]                      = wsjtx.group;
        data["wsjtx"]["calls"]                      = wsjtx.calls;

        data["digi"]["mode"]                        = digi.mode;
        data["digi"]["ecoMode"]                     = digi.ecoMode;
        if (digi.ecoMode == 1) data["aprs_is"]["active"] = false;
        #if defined(HAS_A7670)
            if (digi.ecoMode == 1) data["digi"]["ecoMode"] = 2;
        #endif
        data["digi"]["backupDigiMode"]              = digi.backupDigiMode;
        data["digi"]["maxHops"]                     = digi.maxHops;
        data["digi"]["aliases"]                     = digi.aliases;
        data["digi"]["directOnly"]                  = digi.directOnly;
        data["digi"]["dupeSec"]                     = digi.dupeSec;
        data["digi"]["viscousSec"]                  = digi.viscousSec;
        data["digi"]["ratePerMin"]                  = digi.ratePerMin;
        data["digi"]["srcRatePerMin"]               = digi.srcRatePerMin;
        data["digi"]["trapExcess"]                  = digi.trapExcess;

        data["lora"]["rxActive"]                    = loramodule.rxActive;
        data["lora"]["rxFreq"]                      = loramodule.rxFreq;
        data["lora"]["rxCodingRate4"]               = loramodule.rxCodingRate4;
        data["lora"]["rxSignalBandwidth"]           = loramodule.rxSignalBandwidth;
        data["lora"]["txActive"]                    = loramodule.txActive;
        data["lora"]["txFreq"]                      = loramodule.txFreq;
        data["lora"]["txCodingRate4"]               = loramodule.txCodingRate4;
        data["lora"]["txSignalBandwidth"]           = loramodule.txSignalBandwidth;
        data["lora"]["power"]                       = loramodule.power;
        data["lora"]["cadActive"]                   = loramodule.cadActive;
        data["lora"]["freqCorrPpm"]                 = loramodule.freqCorrPpm;
        data["lora"]["iaruRegion"]                  = loramodule.iaruRegion;
        data["lora"]["cadFskRssi"]                  = loramodule.cadFskRssi;

        int rxSpreadingFactor = loramodule.rxSpreadingFactor;
        int txSpreadingFactor = loramodule.txSpreadingFactor;
        #if defined(HAS_SX1276) || defined(HAS_SX1278)
            const int minSF = 6, maxSF = 12;
        #endif
        #if defined(HAS_SX1262) || defined(HAS_SX1268)
            const int minSF = 5, maxSF = 12;
        #endif
        #if defined(HAS_LLCC68)
            const int minSF = 5, maxSF = 11;
        #endif

        rxSpreadingFactor = (rxSpreadingFactor < minSF) ? minSF : (rxSpreadingFactor > maxSF) ? maxSF : rxSpreadingFactor;
        txSpreadingFactor = (txSpreadingFactor < minSF) ? minSF : (txSpreadingFactor > maxSF) ? maxSF : txSpreadingFactor;

        data["lora"]["rxSpreadingFactor"]           = rxSpreadingFactor;
        data["lora"]["txSpreadingFactor"]           = txSpreadingFactor;

        data["display"]["alwaysOn"]                 = display.alwaysOn;
        data["display"]["timeout"]                  = display.timeout;
        data["display"]["turn180"]                  = display.turn180;

        data["battery"]["sendInternalVoltage"]      = battery.sendInternalVoltage;
        data["battery"]["monitorInternalVoltage"]   = battery.monitorInternalVoltage;
        data["battery"]["internalSleepVoltage"]     = battery.internalSleepVoltage;

        data["battery"]["sendExternalVoltage"]      = battery.sendExternalVoltage;
        data["battery"]["monitorExternalVoltage"]   = battery.monitorExternalVoltage;
        data["battery"]["externalSleepVoltage"]     = battery.externalSleepVoltage;
        data["battery"]["useExternalI2CSensor"]     = battery.useExternalI2CSensor;
        data["battery"]["voltageDividerR1"]         = battery.voltageDividerR1;
        data["battery"]["voltageDividerR2"]         = battery.voltageDividerR2;
        data["battery"]["externalVoltagePin"]       = battery.externalVoltagePin;

        data["battery"]["sendVoltageAsTelemetry"]   = battery.sendVoltageAsTelemetry;

        data["wxsensor"]["active"]                  = wxsensor.active;
        data["wxsensor"]["heightCorrection"]        = wxsensor.heightCorrection;
        data["wxsensor"]["temperatureCorrection"]   = wxsensor.temperatureCorrection;

        data["syslog"]["active"]                    = syslog.active;
        data["syslog"]["server"]                    = syslog.server;
        data["syslog"]["port"]                      = syslog.port;
        data["syslog"]["logBeaconOverTCPIP"]        = syslog.logBeaconOverTCPIP;

        data["tnc"]["enableServer"]                 = tnc.enableServer;
        data["tnc"]["enableSerial"]                 = tnc.enableSerial;
        data["tnc"]["acceptOwn"]                    = tnc.acceptOwn;
        data["tnc"]["aprsBridgeActive"]             = tnc.aprsBridgeActive;
        data["tnc"]["kissProtocol"]                 = tnc.kissProtocol;

        data["mqtt"]["active"]                      = mqtt.active;
        data["mqtt"]["server"]                      = mqtt.server;
        data["mqtt"]["topic"]                       = mqtt.topic;
        data["mqtt"]["username"]                    = mqtt.username;
        data["mqtt"]["password"]                    = mqtt.password;
        data["mqtt"]["port"]                        = mqtt.port;
        data["mqtt"]["beaconOverMqtt"]              = mqtt.beaconOverMqtt;
        data["mqtt"]["emergency"]                   = mqtt.emergency;

        data["ota"]["username"]                     = ota.username;
        data["ota"]["password"]                     = ota.password;

        data["validation"]["callsign"]              = validation.callsign;
        data["validation"]["dmrId"]                 = validation.dmrId;

        data["webadmin"]["active"]                  = webadmin.active;
        data["webadmin"]["username"]                = webadmin.username;
        data["webadmin"]["password"]                = webadmin.password;

        data["remoteManagement"]["managers"]        = remoteManagement.managers;
        data["remoteManagement"]["rfOnly"]          = remoteManagement.rfOnly;

        data["ntp"]["server"]                       = ntp.server;
        data["ntp"]["gmtCorrection"]                = ntp.gmtCorrection;

#if defined(ARDUINO_ARCH_RP2040)
        // Wired IP settings: only the RP2350 + W5500 build has an Ethernet stack
        // to configure (the web UI shows its "IP Config" block when this exists).
        data["network"]["dhcp"]                     = network.dhcp;
        data["network"]["ip"]                       = network.ip;
        data["network"]["gateway"]                  = network.gateway;
        data["network"]["subnet"]                   = network.subnet;
        data["network"]["dns"]                      = network.dns;
#endif

        data["other"]["rebootMode"]                 = rebootMode;
        data["other"]["rebootModeTime"]             = rebootModeTime;

        data["other"]["rememberStationTime"]        = rememberStationTime;

        serializeJson(data, configFile);
        configFile.close();
        return true;
    } catch (...) {
        Serial.println("Error: Exception occurred while saving config");
        configFile.close();
        return false;
    }
}

bool Configuration::readFile() {
    Serial.println("Reading config..");
    File configFile = IGATE_FS.open("/igate_conf.json", "r");

    if (configFile) {
        bool needsRewrite = false;
        JsonDocument data;
        DeserializationError error = deserializeJson(data, configFile);
        if (error) {
            Serial.println("Failed to read file, using default configuration");
        }

        JsonArray WiFiArray = data["wifi"]["AP"];
        for (int i = 0; i < WiFiArray.size(); i++) {
            WiFi_AP wifiap;
            wifiap.ssid                   = WiFiArray[i]["ssid"].as<String>();
            wifiap.password               = WiFiArray[i]["password"].as<String>();

            wifiAPs.push_back(wifiap);
        }

        if (data["other"]["startupDelay"].isNull()) needsRewrite = true;
        startupDelay                    = data["other"]["startupDelay"] | 0;

        if (data["wifi"]["autoAP"]["enabled"].isNull() ||
            data["wifi"]["autoAP"]["password"].isNull() ||
            data["wifi"]["autoAP"]["timeout"].isNull()) needsRewrite = true;
        wifiAutoAP.enabled              = data["wifi"]["autoAP"]["enabled"] | true;
        wifiAutoAP.password             = data["wifi"]["autoAP"]["password"] | "1234567890";
        wifiAutoAP.timeout              = data["wifi"]["autoAP"]["timeout"] | 10;

        if (data["callsign"].isNull()) needsRewrite = true;
        callsign                        = data["callsign"] | "NOCALL-10";
        if (data["tacticalCallsign"].isNull()) needsRewrite = true;
        tacticalCallsign                = data["tacticalCallsign"] | "";

        if (data["aprs_is"]["active"].isNull() ||
            data["aprs_is"]["passcode"].isNull() ||
            data["aprs_is"]["server"].isNull() ||
            data["aprs_is"]["port"].isNull() ||
            data["aprs_is"]["filter"].isNull() ||
            data["aprs_is"]["messagesToRF"].isNull() ||
            data["aprs_is"]["objectsToRF"].isNull() ||
            data["aprs_is"]["is2Metadata"].isNull()) needsRewrite = true;
        aprs_is.active                  = data["aprs_is"]["active"] | false;
        aprs_is.passcode                = data["aprs_is"]["passcode"] | "XYZWV";
        aprs_is.server                  = data["aprs_is"]["server"] | "rotate.aprs2.net";
        aprs_is.serverAuto              = data["aprs_is"]["serverAuto"] | true;
        aprs_is.port                    = data["aprs_is"]["port"] | 14580;
        aprs_is.filter                  = data["aprs_is"]["filter"] | "m/10";
        aprs_is.messagesToRF            = data["aprs_is"]["messagesToRF"] | false;
        aprs_is.objectsToRF             = data["aprs_is"]["objectsToRF"] | false;
        aprs_is.is2Metadata             = data["aprs_is"]["is2Metadata"] | false;

        if (data["beacon"]["latitude"].isNull() ||
            data["beacon"]["longitude"].isNull() ||
            data["beacon"]["comment"].isNull() ||
            data["beacon"]["rfCommentEveryXBeacons"].isNull() ||
            data["beacon"]["interval"].isNull() ||
            data["beacon"]["overlay"].isNull() ||
            data["beacon"]["symbol"].isNull() ||
            data["beacon"]["path"].isNull() ||
            data["beacon"]["sendViaAPRSIS"].isNull() ||
            data["beacon"]["sendViaRF"].isNull() ||
            data["beacon"]["beaconFreq"].isNull() ||
            data["beacon"]["statusActive"].isNull() ||
            data["beacon"]["statusPacket"].isNull() ||
            data["beacon"]["gpsActive"].isNull() ||
            data["beacon"]["ambiguityLevel"].isNull()) needsRewrite = true;
        beacon.latitude                 = data["beacon"]["latitude"] | 0.0;
        beacon.longitude                = data["beacon"]["longitude"] | 0.0;
        beacon.comment                  = data["beacon"]["comment"] | "LoRa APRS";
        {   // El comentario predefinido lleva la version instalada y la sigue mientras no se cambie (Manuel - EA7JRS)
            const String fresh = StationCheck::refreshComment(beacon.comment.c_str(), versionNumber.c_str()).c_str();
            if (fresh != beacon.comment) { beacon.comment = fresh; needsRewrite = true; }
        }
        beacon.rfCommentEveryXBeacons   = data["beacon"]["rfCommentEveryXBeacons"] | 1;
        beacon.phgMode                  = data["beacon"]["phgMode"] | 0;
        beacon.phgPowerW                = data["beacon"]["phgPowerW"] | 0;
        beacon.phgHeightFt              = data["beacon"]["phgHeightFt"] | 0;
        beacon.phgGainDbi               = data["beacon"]["phgGainDbi"] | 0;
        beacon.phgDir                   = data["beacon"]["phgDir"] | 0;
        beacon.dfsStrength              = data["beacon"]["dfsStrength"] | 0;
        beacon.interval                 = data["beacon"]["interval"] | 20;
        if (beacon.interval < 20) beacon.interval = 20;   // minimo 20 min (etiqueta del canal, EA7JRS)
        beacon.overlay                  = data["beacon"]["overlay"] | "L";
        beacon.symbol                   = data["beacon"]["symbol"] | "&";   // icono estándar de iGate LoRa "L&" (antes "a", no estándar)
        beacon.path                     = data["beacon"]["path"] | "WIDE1-1";
        beacon.sendViaAPRSIS            = data["beacon"]["sendViaAPRSIS"] | false;
        beacon.sendViaRF                = data["beacon"]["sendViaRF"] | false;
        beacon.beaconFreq               = data["beacon"]["beaconFreq"] | 1;
        beacon.statusActive             = data["beacon"]["statusActive"] | false;
        beacon.statusPacket             = data["beacon"]["statusPacket"] | "";
        beacon.gpsActive                = data["beacon"]["gpsActive"] | false;
        beacon.timestamp                = data["beacon"]["timestamp"] | false;
        beacon.timeBeaconMode           = data["beacon"]["timeBeaconMode"] | 0;
        beacon.timeBeaconHour           = data["beacon"]["timeBeaconHour"] | 12;
        beacon.timeBeaconMinute         = data["beacon"]["timeBeaconMinute"] | 0;
        beacon.ambiguityLevel           = data["beacon"]["ambiguityLevel"] | 0;

        if (data["personalNote"].isNull()) needsRewrite = true;
        personalNote    	            = data["personalNote"] | "personal note here";

        if (data["blacklist"].isNull()) needsRewrite = true;
        blacklist                       = data["blacklist"] | "station callsign";

        igate.heardWindowMin            = constrain((int)(data["igate"]["heardWindowMin"] | 60), 5, 240);
        igate.maxHops                   = constrain((int)(data["igate"]["maxHops"] | 2), 0, 7);
        igate.txLimitPerMin             = constrain((int)(data["igate"]["txLimitPerMin"] | 6), 0, 30);
        igate.courtesyPosit             = data["igate"]["courtesyPosit"] | true;
        igate.gateFsk                   = data["igate"]["gateFsk"] | true;
        igate.gateAis                   = data["igate"]["gateAis"] | true;
        igate.gateCw                    = data["igate"]["gateCw"] | false;
        cwRx.freq                       = data["cw"]["freq"] | 432050000L;
        cwRx.wpm                        = constrain((int)(data["cw"]["wpm"] | 18), 5, 40);

        {   // modos de recepcion: de serie, solo APRS LoRa en escucha fija
            const RxModes::Plan def = RxModes::defaults();
            rxModes.mainMode            = data["radio"]["mode"] | "lora1";
            rxModes.returnMain          = data["scan"]["returnMain"] | true;
            for (int i = 0; i < RxModes::COUNT; i++) { rxModes.on[i] = def.on[i]; rxModes.dwellSec[i] = def.dwellSec[i]; }
            JsonArrayConst slots = data["scan"]["p"];
            for (JsonObjectConst slot : slots) {
                const int id = RxModes::idOf(slot["id"] | "");
                if (id < 0) continue;
                rxModes.on[id]          = slot["on"] | def.on[id];
                rxModes.dwellSec[id]    = constrain((int)(slot["dwell"] | def.dwellSec[id]), RxModes::MIN_DWELL, RxModes::MAX_DWELL);
            }
        }
        update.notify                   = data["update"]["notify"] | true;
        update.automatic                = String((const char*)(data["update"]["mode"] | "manual")) == "auto";
        update.windowFrom               = constrain((int)(data["update"]["windowFrom"] | 3), 0, 23);
        update.windowTo                 = constrain((int)(data["update"]["windowTo"] | 5), 0, 23);
        fsk.freq                        = data["fsk"]["freq"] | 432500000L;
        fsk.bitRate                     = constrain((int)(data["fsk"]["bitRate"] | 9600), 1200, 19200);
        fsk.deviation                   = constrain((int)(data["fsk"]["deviation"] | 3000), 600, 20000);
        fsk.rxBw                        = FskParams::snapRxBw((long)(data["fsk"]["rxBw"] | 39000L));   // el ancho admitido por el SX126x mas cercano
        fsk.fx25                        = data["fsk"]["fx25"] | true;
        fsk.il2p                        = data["fsk"]["il2p"] | false;

        gps.useGps                      = data["gps"]["useGps"] | true;
        gps.useGalileo                  = data["gps"]["useGalileo"] | true;
        gps.useBeidou                   = data["gps"]["useBeidou"] | false;
        gps.useGlonass                  = data["gps"]["useGlonass"] | false;
        gps.useQzss                     = data["gps"]["useQzss"] | false;
        gps.useSbas                     = data["gps"]["useSbas"] | true;
        gps.assistNow                   = data["gps"]["assistNow"] | true;
        gps.sbasDiffCorr                = data["gps"]["sbasDiffCorr"] | true;
        gps.sbasRanging                 = data["gps"]["sbasRanging"] | true;
        gps.sbasIntegrity               = data["gps"]["sbasIntegrity"] | false;
        gps.ppsEnabled                  = data["gps"]["ppsEnabled"] | true;
        gps.ppsRising                   = data["gps"]["ppsRising"] | true;
        gps.nmeaLean                    = data["gps"]["nmeaLean"] | true;
        gps.dynModel                    = constrain((int)(data["gps"]["dynModel"] | 0), 0, 9);
        gps.rateMs                      = constrain((int)(data["gps"]["rateMs"] | 1000), 1000, 10000);
        gps.minElev                     = constrain((int)(data["gps"]["minElev"] | 5), 0, 30);
        gps.staticHoldCms               = constrain((int)(data["gps"]["staticHoldCms"] | 0), 0, 255);
        gps.staticHoldDistM             = constrain((int)(data["gps"]["staticHoldDistM"] | 0), 0, 1000);
        gps.ppsFreqHz                   = constrain((int)(data["gps"]["ppsFreqHz"] | 1), 1, 10);
        gps.ppsLenMs                    = constrain((int)(data["gps"]["ppsLenMs"] | 100), 1, 500);
        gps.ppsCableDelayNs             = constrain((int)(data["gps"]["ppsCableDelayNs"] | 50), -32000, 32000);
        gps.ppsUserDelayNs              = constrain((int)(data["gps"]["ppsUserDelayNs"] | 0), -1000000, 1000000);
        pskReporter.active              = data["pskReporter"]["active"] | false;
        pskReporter.antenna             = data["pskReporter"]["antenna"] | "";
        sat.active                      = data["sat"]["active"] | false;
        sat.minElevation                = constrain((int)(data["sat"]["minElevation"] | 10), 0, 60);
        sat.follow                      = data["sat"]["follow"] | "";
        sat.ignore                      = data["sat"]["ignore"] | "FORESAIL";
        sat.gate                        = data["sat"]["gate"] | true;
        wsjtx.active                    = data["wsjtx"]["active"] | false;
        wsjtx.port                      = constrain((int)(data["wsjtx"]["port"] | 2237), 1024, 65535);
        wsjtx.group                     = data["wsjtx"]["group"] | "";
        wsjtx.calls                     = data["wsjtx"]["calls"] | "";

        if (data["digi"]["mode"].isNull() ||
            data["digi"]["ecoMode"].isNull() ||
            data["digi"]["backupDigiMode"].isNull()) needsRewrite = true;
        digi.mode                       = data["digi"]["mode"] | 0;
        digi.ecoMode                    = data["digi"]["ecoMode"] | 0;
        if (digi.ecoMode == 1) shouldSleepStop = false;
        #if defined(HAS_A7670)
            if (digi.ecoMode == 1) digi.ecoMode = 2;
        #endif
        digi.backupDigiMode             = data["digi"]["backupDigiMode"] | false;
        if (data["digi"]["dupeSec"].isNull()) needsRewrite = true;
        digi.maxHops                    = constrain((int)(data["digi"]["maxHops"] | 2), 1, 3);
        digi.aliases                    = data["digi"]["aliases"] | "";
        digi.directOnly                 = data["digi"]["directOnly"] | true;
        digi.dupeSec                    = constrain((int)(data["digi"]["dupeSec"] | 30), 5, 120);
        digi.viscousSec                 = constrain((int)(data["digi"]["viscousSec"] | 0), 0, 8);
        digi.ratePerMin                 = constrain((int)(data["digi"]["ratePerMin"] | 12), 0, 60);
        digi.srcRatePerMin              = constrain((int)(data["digi"]["srcRatePerMin"] | 4), 0, 30);
        digi.trapExcess                 = data["digi"]["trapExcess"] | true;

        if (data["lora"]["rxActive"].isNull() ||
            data["lora"]["rxFreq"].isNull() ||
            data["lora"]["rxSpreadingFactor"].isNull() ||
            data["lora"]["rxCodingRate4"].isNull() ||
            data["lora"]["rxSignalBandwidth"].isNull() ||
            data["lora"]["txActive"].isNull() ||
            data["lora"]["txFreq"].isNull() ||
            data["lora"]["txSpreadingFactor"].isNull() ||
            data["lora"]["txCodingRate4"].isNull() ||
            data["lora"]["txSignalBandwidth"].isNull() ||
            data["lora"]["power"].isNull() ||
            data["lora"]["cadActive"].isNull()) needsRewrite = true;
        loramodule.rxActive             = data["lora"]["rxActive"] | true;
        loramodule.rxFreq               = data["lora"]["rxFreq"] | 433775000;
        loramodule.rxSpreadingFactor    = data["lora"]["rxSpreadingFactor"] | 12;
        loramodule.rxCodingRate4        = data["lora"]["rxCodingRate4"] | 5;
        loramodule.rxSignalBandwidth    = data["lora"]["rxSignalBandwidth"] | 125000;
        loramodule.txActive             = data["lora"]["txActive"] | false;
        loramodule.txFreq               = data["lora"]["txFreq"] | 433775000;
        loramodule.txSpreadingFactor    = data["lora"]["txSpreadingFactor"] | 12;
        loramodule.txCodingRate4        = data["lora"]["txCodingRate4"] | 5;
        loramodule.txSignalBandwidth    = data["lora"]["txSignalBandwidth"] | 125000;
        loramodule.power                = data["lora"]["power"] | 20;
        loramodule.cadActive            = data["lora"]["cadActive"] | true;
        loramodule.freqCorrPpm          = constrain((double)(data["lora"]["freqCorrPpm"] | 0.0), -50.0, 50.0);
        loramodule.iaruRegion           = constrain((int)(data["lora"]["iaruRegion"] | 0), 0, 3);
        loramodule.cadFskRssi           = constrain((int)(data["lora"]["cadFskRssi"] | -95), -130, -40);

        if (data["display"]["alwaysOn"].isNull() ||
            data["display"]["timeout"].isNull() ||
            data["display"]["turn180"].isNull()) needsRewrite = true;
        #ifdef HAS_EPAPER
            display.alwaysOn            = true;
        #else
            display.alwaysOn            = data["display"]["alwaysOn"] | true;
        #endif
        display.timeout                 = data["display"]["timeout"] | 4;
        display.turn180                 = data["display"]["turn180"] | false;

        if (data["battery"]["sendInternalVoltage"].isNull() ||
            data["battery"]["monitorInternalVoltage"].isNull() ||
            data["battery"]["internalSleepVoltage"].isNull() ||
            data["battery"]["sendExternalVoltage"].isNull() ||
            data["battery"]["monitorExternalVoltage"].isNull() ||
            data["battery"]["externalSleepVoltage"].isNull() ||
            data["battery"]["useExternalI2CSensor"].isNull() ||
            data["battery"]["voltageDividerR1"].isNull() ||
            data["battery"]["voltageDividerR2"].isNull() ||
            data["battery"]["externalVoltagePin"].isNull() ||
            data["battery"]["sendVoltageAsTelemetry"].isNull()) needsRewrite = true;
        battery.sendInternalVoltage     = data["battery"]["sendInternalVoltage"] | false;
        battery.monitorInternalVoltage  = data["battery"]["monitorInternalVoltage"] | false;
        battery.internalSleepVoltage    = data["battery"]["internalSleepVoltage"] | 2.9;
        battery.sendExternalVoltage     = data["battery"]["sendExternalVoltage"] | false;
        battery.monitorExternalVoltage  = data["battery"]["monitorExternalVoltage"] | false;
        battery.externalSleepVoltage    = data["battery"]["externalSleepVoltage"] | 10.9;
        battery.useExternalI2CSensor    = data["battery"]["useExternalI2CSensor"] | false;
        battery.voltageDividerR1        = data["battery"]["voltageDividerR1"] | 100.0;
        battery.voltageDividerR2        = data["battery"]["voltageDividerR2"] | 27.0;
        battery.externalVoltagePin      = data["battery"]["externalVoltagePin"] | 34;
        battery.sendVoltageAsTelemetry  = data["battery"]["sendVoltageAsTelemetry"] | false;

        if (data["wxsensor"]["active"].isNull() ||
            data["wxsensor"]["heightCorrection"].isNull() ||
            data["wxsensor"]["temperatureCorrection"].isNull()) needsRewrite = true;
        wxsensor.active                 = data["wxsensor"]["active"] | false;
        wxsensor.heightCorrection       = data["wxsensor"]["heightCorrection"] | 0;
        wxsensor.temperatureCorrection  = data["wxsensor"]["temperatureCorrection"] | 0.0;

        if (data["syslog"]["active"].isNull() ||
            data["syslog"]["server"].isNull() ||
            data["syslog"]["port"].isNull() ||
            data["syslog"]["logBeaconOverTCPIP"].isNull()) needsRewrite = true;
        syslog.active                   = data["syslog"]["active"] | false;
        syslog.server                   = data["syslog"]["server"] | "lora.link9.net";
        syslog.port                     = data["syslog"]["port"] | 1514;
        syslog.logBeaconOverTCPIP       = data["syslog"]["logBeaconOverTCPIP"] | false;

        if (data["tnc"]["enableServer"].isNull() ||
            data["tnc"]["enableSerial"].isNull() ||
            data["tnc"]["acceptOwn"].isNull() ||
            data["tnc"]["aprsBridgeActive"].isNull() ||
            data["tnc"]["kissProtocol"].isNull()) needsRewrite = true;
        tnc.enableServer                = data["tnc"]["enableServer"] | false;
        tnc.enableSerial                = data["tnc"]["enableSerial"] | false;
        tnc.acceptOwn                   = data["tnc"]["acceptOwn"] | false;
        tnc.aprsBridgeActive            = data["tnc"]["aprsBridgeActive"] | false;
        tnc.kissProtocol                = data["tnc"]["kissProtocol"] | true;

        if (data["mqtt"]["active"].isNull() ||
            data["mqtt"]["server"].isNull() ||
            data["mqtt"]["topic"].isNull() ||
            data["mqtt"]["username"].isNull() ||
            data["mqtt"]["password"].isNull() ||
            data["mqtt"]["port"].isNull() ||
            data["mqtt"]["beaconOverMqtt"].isNull()) needsRewrite = true;
        mqtt.active                     = data["mqtt"]["active"] | false;
        mqtt.server                     = data["mqtt"]["server"] | "";
        mqtt.topic                      = data["mqtt"]["topic"] | "aprs-igate";
        mqtt.username                   = data["mqtt"]["username"] | "";
        mqtt.password                   = data["mqtt"]["password"] | "";
        mqtt.port                       = data["mqtt"]["port"] | 1883;
        mqtt.beaconOverMqtt             = data["mqtt"]["beaconOverMqtt"] | false;
        mqtt.emergency                  = data["mqtt"]["emergency"] | true;

        if (data["ota"]["username"].isNull() ||
            data["ota"]["password"].isNull()) needsRewrite = true;
        ota.username                    = data["ota"]["username"] | "";
        ota.password                    = data["ota"]["password"] | "";

        if (data["webadmin"]["active"].isNull() ||
            data["webadmin"]["username"].isNull() ||
            data["webadmin"]["password"].isNull()) needsRewrite = true;
        validation.callsign             = data["validation"]["callsign"] | "";
        validation.dmrId                = data["validation"]["dmrId"] | 0;

        webadmin.active                 = data["webadmin"]["active"] | false;
        webadmin.username               = data["webadmin"]["username"] | "admin";
        webadmin.password               = data["webadmin"]["password"] | "";

        if (data["remoteManagement"]["managers"].isNull() ||
            data["remoteManagement"]["rfOnly"].isNull()) needsRewrite = true;
        remoteManagement.managers       = data["remoteManagement"]["managers"] | "";
        remoteManagement.rfOnly         = data["remoteManagement"]["rfOnly"] | true;

        if (data["ntp"]["server"].isNull() ||
            data["ntp"]["gmtCorrection"].isNull()) needsRewrite = true;
        ntp.server                      = data["ntp"]["server"] | "pool.ntp.org";
        ntp.gmtCorrection               = data["ntp"]["gmtCorrection"] | 0.0;

#if defined(ARDUINO_ARCH_RP2040)
        if (data["network"]["dhcp"].isNull()) needsRewrite = true;
        network.dhcp                    = data["network"]["dhcp"] | true;
        network.ip                      = data["network"]["ip"] | "";
        network.gateway                 = data["network"]["gateway"] | "";
        network.subnet                  = data["network"]["subnet"] | "255.255.255.0";
        network.dns                     = data["network"]["dns"] | "";
#endif

        if (data["other"]["rebootMode"].isNull() ||
            data["other"]["rebootModeTime"].isNull()) needsRewrite = true;
        rebootMode                      = data["other"]["rebootMode"] | false;
        rebootModeTime                  = data["other"]["rebootModeTime"] | 6;

        if (data["other"]["rememberStationTime"].isNull()) needsRewrite = true;
        rememberStationTime             = data["other"]["rememberStationTime"] | 30;

        if (wifiAPs.size() == 0) { // If we don't have any WiFi's from config we need to add "empty" SSID for AUTO AP
            WiFi_AP wifiap;
            wifiap.ssid = "";
            wifiap.password = "";

            wifiAPs.push_back(wifiap);
        }
        configFile.close();

        if (needsRewrite) {
            Serial.println("Config JSON incomplete, rewriting...");
            writeFile();
            delay(1000);
            IGATE_RESTART();
        }
        Serial.println("Config read successfuly");
        return true;
    } else {
        Serial.println("Config file not found");
        return false;
    }
}

void Configuration::setDefaultValues() {

    WiFi_AP wifiap;
    wifiap.ssid                     = "";
    wifiap.password                 = "";

    wifiAPs.push_back(wifiap);

    startupDelay                    = 0;

    wifiAutoAP.enabled              = true;
    wifiAutoAP.password             = "1234567890";
    wifiAutoAP.timeout              = 10;

    callsign                        = "N0CALL-10";
    tacticalCallsign                = "";

    aprs_is.active                  = false;
    aprs_is.passcode                = "XYZVW";
    aprs_is.server                  = "rotate.aprs2.net";
    aprs_is.serverAuto              = true;
    aprs_is.port                    = 14580;
    aprs_is.filter                  = "m/10";
    aprs_is.messagesToRF            = false;
    aprs_is.objectsToRF             = false;
    aprs_is.is2Metadata             = false;

    beacon.comment                  = StationCheck::defaultComment(versionNumber.c_str()).c_str();
    beacon.rfCommentEveryXBeacons   = 1;
    beacon.phgMode                  = 0;        // PHG / DFS apagado por defecto (EA7JRS)
    beacon.phgPowerW                = 0;
    beacon.phgHeightFt              = 0;
    beacon.phgGainDbi               = 0;
    beacon.phgDir                   = 0;
    beacon.dfsStrength              = 0;
    beacon.latitude                 = 0.0;
    beacon.longitude                = 0.0;
    beacon.interval                 = 20;       // minimo 20 min (etiqueta del canal, EA7JRS)
    beacon.overlay                  = "L";
    beacon.symbol                   = "&";   // icono estándar de iGate LoRa "L&" (antes "a", no estándar)
    beacon.path                     = "WIDE1-1";

    beacon.sendViaAPRSIS            = true;
    beacon.sendViaRF                = false;
    beacon.beaconFreq               = 1;

    beacon.statusActive             = false;
    beacon.statusPacket             = "";

    beacon.gpsActive                = false;
    beacon.timestamp                = false;
    beacon.timeBeaconMode           = 0;
    beacon.timeBeaconHour           = 12;
    beacon.timeBeaconMinute         = 0;
    beacon.ambiguityLevel           = 0;

    personalNote                    = "";

    blacklist                       = "";

    igate.heardWindowMin            = 60;
    igate.maxHops                   = 2;
    igate.txLimitPerMin             = 6;
    igate.courtesyPosit             = true;
    igate.gateFsk                   = true;
    igate.gateAis                   = true;
    igate.gateCw                    = false;
    cwRx.freq                       = 432050000L;
    cwRx.wpm                        = 18;

    {
        const RxModes::Plan def = RxModes::defaults();
        rxModes.mainMode            = "lora1";
        rxModes.returnMain          = true;
        for (int i = 0; i < RxModes::COUNT; i++) { rxModes.on[i] = def.on[i]; rxModes.dwellSec[i] = def.dwellSec[i]; }
    }
    update.notify                   = true;
    update.automatic                = false;
    update.windowFrom               = 3;
    update.windowTo                 = 5;
    fsk.freq                        = 432500000L;
    fsk.bitRate                     = 9600;
    fsk.deviation                   = 3000;
    fsk.rxBw                        = 39000L;
    fsk.fx25                        = true;
    fsk.il2p                        = false;

    validation.callsign             = "";
    validation.dmrId                = 0;

    gps.useGps                      = true;
    gps.useGalileo                  = true;
    gps.useBeidou                   = false;
    gps.useGlonass                  = false;
    gps.useQzss                     = false;
    gps.useSbas                     = true;
    gps.assistNow                   = true;
    gps.sbasDiffCorr                = true;
    gps.sbasRanging                 = true;
    gps.sbasIntegrity               = false;
    gps.ppsEnabled                  = true;
    gps.ppsRising                   = true;
    gps.nmeaLean                    = true;
    gps.dynModel                    = 0;
    gps.rateMs                      = 1000;
    gps.minElev                     = 5;
    gps.staticHoldCms               = 0;
    gps.staticHoldDistM             = 0;
    gps.ppsFreqHz                   = 1;
    gps.ppsLenMs                    = 100;
    gps.ppsCableDelayNs             = 50;
    gps.ppsUserDelayNs              = 0;
    pskReporter.active              = false;
    pskReporter.antenna             = "";
    sat.active                      = false;
    sat.minElevation                = 10;
    sat.follow                      = "";
    sat.ignore                      = "FORESAIL";       // usa el protocolo Skylink, no AX.25
    sat.gate                        = true;
    wsjtx.active                    = false;
    wsjtx.port                      = 2237;
    wsjtx.group                     = "";
    wsjtx.calls                     = "";

    digi.mode                       = 0;
    digi.ecoMode                    = 0;
    digi.backupDigiMode             = false;
    digi.maxHops                    = 2;
    digi.aliases                    = "";
    digi.directOnly                 = true;
    digi.dupeSec                    = 30;
    digi.viscousSec                 = 0;
    digi.ratePerMin                 = 12;
    digi.srcRatePerMin              = 4;
    digi.trapExcess                 = true;

    loramodule.rxActive             = true;
    loramodule.rxFreq               = 433775000;
    loramodule.rxSpreadingFactor    = 12;
    loramodule.rxCodingRate4        = 5;
    loramodule.rxSignalBandwidth    = 125000;
    loramodule.txActive             = false;
    loramodule.txFreq               = 433775000;
    loramodule.txSpreadingFactor    = 12;
    loramodule.txCodingRate4        = 5;
    loramodule.txSignalBandwidth    = 125000;
    loramodule.power                = 20;
    loramodule.cadActive            = true;
    loramodule.freqCorrPpm          = 0.0;
    loramodule.iaruRegion           = 0;
    loramodule.cadFskRssi           = -95;

    display.alwaysOn                = true;
    display.timeout                 = 4;
    display.turn180                 = false;

    battery.sendInternalVoltage     = false;
    battery.monitorInternalVoltage  = false;
    battery.internalSleepVoltage    = 2.9;

    battery.sendExternalVoltage     = false;
    battery.monitorExternalVoltage  = false;
    battery.externalSleepVoltage    = 10.9;
    battery.useExternalI2CSensor    = false;
    battery.voltageDividerR1        = 100.0;
    battery.voltageDividerR2        = 27.0;
    battery.externalVoltagePin      = 34;

    battery.sendVoltageAsTelemetry  = false;

    wxsensor.active                 = false;
    wxsensor.heightCorrection       = 0;
    wxsensor.temperatureCorrection  = 0.0;

    syslog.active                   = false;
    syslog.server                   = "lora.link9.net";
    syslog.port                     = 1514;
    syslog.logBeaconOverTCPIP       = false;

    tnc.enableServer                = false;
    tnc.enableSerial                = false;
    tnc.acceptOwn                   = false;
    tnc.aprsBridgeActive            = false;
    tnc.kissProtocol                = true;

    mqtt.active                     = false;
    mqtt.server                     = "";
    mqtt.topic                      = "aprs-igate";
    mqtt.username                   = "";
    mqtt.password                   = "";
    mqtt.port                       = 1883;
    mqtt.beaconOverMqtt             = false;
    mqtt.emergency                  = true;

    ota.username                    = "";
    ota.password                    = "";

    webadmin.active                 = false;
    webadmin.username               = "admin";
    webadmin.password               = "";

    remoteManagement.managers       = "";
    remoteManagement.rfOnly         = true;

    ntp.server                      = "pool.ntp.org";
    ntp.gmtCorrection               = 0.0;

    network.dhcp                    = true;
    network.ip                      = "";
    network.gateway                 = "";
    network.subnet                  = "255.255.255.0";
    network.dns                     = "";

    rebootMode                      = false;
    rebootModeTime                  = 0;

    rememberStationTime             = 30;

    Serial.println("New Data Created... All is Written!");
}

void Configuration::setup() {
    if (!IGATE_FS_BEGIN()) {
#if defined(ARDUINO_ARCH_RP2040)
        // A stale/incompatible LittleFS (e.g. this board previously ran a
        // firmware with a different filesystem_size, leaving the FS region with
        // data that mounts but can't be written) fails to mount cleanly — format
        // once and retry rather than giving up.
        Serial.println("File system mount failed — formatting...");
        LittleFS.format();
        if (!IGATE_FS_BEGIN()) {
            Serial.println("File system unusable after format");
            return;
        }
        Serial.println("File system formatted and mounted");
#else
        Serial.println("SPIFFS Mount Failed, formatting...");

        if (!SPIFFS.begin(true)) {
            Serial.println("SPIFFS Format Failed");
            return;
        }
        Serial.println("SPIFFS Ready");
#endif
    } else {
        Serial.println("File system mounted");
    }

    bool exists = IGATE_FS.exists("/igate_conf.json");
    if (!exists) {
        Serial.println("Config not found, creating default...");
        setDefaultValues();
        bool ok = writeFile();
#if defined(ARDUINO_ARCH_RP2040)
        if (!ok) {
            // Mounted but the write was rejected (stale FS from a different
            // layout). Format once, remount and retry so we never reboot-loop
            // here on a config that can't be created.
            Serial.println("Config write failed — formatting file system and retrying...");
            LittleFS.format();
            IGATE_FS_BEGIN();
            ok = writeFile();
        }
        if (ok) {
            delay(1000);
            IGATE_RESTART();
        } else {
            Serial.println("Config could not be persisted — continuing with defaults");
        }
#else
        (void)ok;
        delay(1000);
        IGATE_RESTART();
#endif
    }

    readFile();
}
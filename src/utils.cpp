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

#include <APRSPacketLib.h>
#include <TinyGPS++.h>
#include "telemetry_utils.h"
#include "configuration.h"
#include "fw_update.h"
#include "aprs_is.h"
#include "aprs_tocall.h"
#include "network_manager.h"
#include "station_utils.h"
#include "battery_utils.h"
#include "aprs_is_utils.h"
#include "board_pinout.h"
#include "power_utils.h"
#include "syslog_utils.h"
#include "thermal_utils.h"
#include "A7670_utils.h"
#include "lora_utils.h"
#include "wifi_utils.h"
#include "gps_utils.h"
#include "aprs_gate.h"
#include <string>
#include <time.h>
#include "wx_utils.h"
#include "display.h"
#include "utils.h"

#define DAY_MS (24UL * 60UL * 60UL * 1000UL)

extern Configuration        Config;
extern NetManager       *networkManager;
extern TinyGPSPlus          gps;
extern bool                 ntpSynced;
extern String               versionDate;
extern String               versionNumber;
extern String               firstLine;
extern String               secondLine;
extern String               thirdLine;
extern String               fourthLine;
extern String               fifthLine;
extern String               sixthLine;
extern String               seventhLine;
extern String               iGateAPRSISBeaconPacket;
extern String               iGateLoRaBeaconPacket;
extern int                  rssi;
extern float                snr;
extern int                  freqError;
extern String               distance;
extern int                  wxModuleType;
extern bool                 backupDigiMode;
extern bool                 shouldSleepLowVoltage;
extern bool                 transmitFlag;
extern bool                 passcodeValid;
extern bool                 sendEUP;    // Equations Units Parameters

extern std::vector<LastHeardStation>    lastHeardStations;

bool        statusUpdate            = true;
bool        beaconUpdate            = false;
uint32_t    lastBeaconTx            = 0;
uint32_t    lastScreenOn            = millis();
uint32_t    lastStatusTx            = 0;
bool        stationCallsignIsValid  = false;
uint32_t    rfBeaconCounter         = 0;


namespace Utils {

    // Sin el indicativo validado con DMR ID / CCS7 el equipo no transmite por radio ni entra en APRS-IS: solo recibe.
    bool callsignVerified() {
        return AprsIs::callsignValidated(Config.callsign.c_str(), Config.validation.callsign.c_str(), Config.validation.dmrId);
    }


    void processStatus() {
        bool sendOverAPRSIS = Config.beacon.sendViaAPRSIS && Config.aprs_is.active && networkManager->isConnected();
        bool sendOverRF     = !Config.beacon.sendViaAPRSIS && Config.beacon.sendViaRF;

        if (!sendOverAPRSIS && !sendOverRF) {
            statusUpdate = false;
            return;
        }

        String statusCallsign   = (Config.tacticalCallsign == "") ? Config.callsign : Config.tacticalCallsign;
        String statusPacket     = APRSPacketLib::generateStatusPacket(statusCallsign, APRS_TOCALL, Config.beacon.path, Config.beacon.statusPacket);

        if (sendOverAPRSIS) {
            String aprsisStatusPacket = APRSPacketLib::generateAPRSISPacket(statusPacket);
            APRS_IS_Utils::upload(aprsisStatusPacket);
            SYSLOG_Utils::logAPRSISTx(aprsisStatusPacket);
        } else {
            STATION_Utils::addToOutputPacketBuffer(statusPacket, true); // treated also as beacon on Tx Freq
        }
        statusUpdate = false;
        lastStatusTx = millis();
    }

    void checkStatusInterval() {
        if (lastStatusTx == 0 || millis() - lastStatusTx > DAY_MS) statusUpdate = true;
    }

    String getLocalIP() {
        if (Config.digi.ecoMode == 1 || Config.digi.ecoMode == 2) {
            return "** WiFi AP  Killed **";
        } else if (networkManager->isEthernetConnected()) {
            return "LAN: " + networkManager->getEthernetIP().toString();
        } else if (!networkManager->isWiFiConnected() && networkManager->isWifiAPActive()) {
            return "IP :  " + networkManager->getWiFiAPIP().toString();
        } else if (backupDigiMode) {
            return "- BACKUP DIGI MODE -";
        } else {
            return "IP :  " + networkManager->getWiFiIP().toString();
        }
    }

    void setupDisplay() {
        if (Config.digi.ecoMode != 1) displaySetup();
        #ifdef INTERNAL_LED_PIN
            digitalWrite(INTERNAL_LED_PIN,HIGH);
        #endif
        Serial.println("\n[INFO][Main] APRS LoRa+ iGate (c) 2026 Manuel - EA7JRS");
        FW_Update::printBanner();
        Serial.println("Starting Station: " + Config.callsign + "   Version: " + versionNumber + " (" + versionDate + ")");
        Serial.print("(DigiEcoMode: ");
        if (Config.digi.ecoMode == 0) {
            Serial.println("OFF)");
        } else if (Config.digi.ecoMode == 1) {
            Serial.println("ON)");
        } else {
            Serial.println("ON / Only Serial Output)");
        }
        displayShow(" APRS LoRa+", "", "", "   ( iGATE & DIGI )", "", "" , "  EA7JRS  v" + versionNumber, 4000);
        if (!callsignVerified()) {
            Serial.println("Callsign not validated with DMR ID / CCS7: receive only (no RF transmission, no APRS-IS)");
            displayShow(" APRS LoRa+", "", " CALLSIGN NOT VALIDATED", "", "  receive only: validate", "  it in the Web UI", "", 4000);
        }
        #ifdef INTERNAL_LED_PIN
            digitalWrite(INTERNAL_LED_PIN,LOW);
        #endif
        if (Config.tacticalCallsign != "") {
            firstLine = Config.tacticalCallsign;
        } else {
            firstLine = Config.callsign;
        }
        seventhLine = "     listening...";
    }

    void showActiveStations() {
        char buffer[30]; // Adjust size as needed
        sprintf(buffer, "Stations (%dmin) = %2d", Config.rememberStationTime, lastHeardStations.size());
        fourthLine = buffer;
    }

    // Hora UTC para la baliza horaria. 1 = GPS (posicion fijada hace menos de 2 s), 2 = NTP, 0 = sin hora fiable
    int utcSource(int& hour, int& minute, int& second) {
        #ifdef HAS_GPS
            if (Config.beacon.gpsActive && gps.time.isValid() && gps.date.isValid() && gps.date.year() >= 2024 && gps.time.age() < 2000) {
                hour = gps.time.hour(); minute = gps.time.minute(); second = gps.time.second();
                return 1;
            }
        #endif
        if (ntpSynced) {
            const time_t t = time(nullptr);
            struct tm utc;
            if (t > 1704067200 && gmtime_r(&t, &utc) != nullptr) {      // 2024 o despues
                hour = utc.tm_hour; minute = utc.tm_min; second = utc.tm_sec;
                return 2;
            }
        }
        return 0;
    }

    bool utcNow(int& hour, int& minute, int& second) { return utcSource(hour, minute, second) != 0; }

    void checkBeaconInterval() {
        uint32_t lastTx = millis() - lastBeaconTx;
        if (lastBeaconTx == 0 || lastTx >= Config.beacon.interval * 60 * 1000) {
            beaconUpdate = true;
        }

        if (Config.beacon.timeBeaconMode != 0) {    // baliza a una hora fija (UTC): sale en el segundo 0 de ese minuto
            static int lastSlot = -1;
            int hh, mm, ss;
            if (utcNow(hh, mm, ss) && AprsGate::timeBeaconDue(Config.beacon.timeBeaconMode, Config.beacon.timeBeaconHour, Config.beacon.timeBeaconMinute, hh, mm, ss, lastSlot)) {
                beaconUpdate = true;
            }
        }

        bool configLocationIsValid = !(Config.beacon.latitude == 0.0 && Config.beacon.longitude == 0.0);
        #ifdef HAS_GPS
            if (Config.beacon.gpsActive) {      // GPS activated
                if (!gps.location.isValid()) {
                    GPS_Utils::getData();       // refresh GPS
                    beaconUpdate = false;
                }
            } else {                            // GPS not active: use saved data in Config
                if (!configLocationIsValid) beaconUpdate = false;
            }
        #else                                   // No GPS available: use saved data in Config
            if (!configLocationIsValid) beaconUpdate = false;
        #endif

        if (beaconUpdate) {
            #ifdef SOLAR_CHARGE_PIN
                POWER_Utils::checkSolarCharge();    // solar boards: enable/disable charging by board temperature
            #endif
            if (!Config.display.alwaysOn && Config.display.timeout != 0) displayToggle(true);

            TELEMETRY_Utils::checkEUPInterval();
            if (sendEUP &&
                Config.battery.sendVoltageAsTelemetry &&
                !Config.wxsensor.active &&
                (Config.battery.sendInternalVoltage || Config.battery.sendExternalVoltage) &&
                (lastBeaconTx > 0)) {
                TELEMETRY_Utils::sendEquationsUnitsParameters();
            }

            STATION_Utils::deleteNotHeard();

            showActiveStations();

            String aprsisBeaconPacket   = iGateAPRSISBeaconPacket;
            String loraBeaconPacket     = iGateLoRaBeaconPacket;
            #ifdef HAS_GPS
                if (Config.beacon.gpsActive && Config.digi.ecoMode == 0) {
                    GPS_Utils::getData();
                    if (gps.location.isUpdated() && gps.location.lat() != 0.0 && gps.location.lng() != 0.0) {
                        String beaconCallsign   = (stationCallsignIsValid && Config.tacticalCallsign != "") ? Config.tacticalCallsign : Config.callsign;
                        String encodedGPS       = APRSPacketLib::encodeGPSIntoBase91(gps.location.lat(),gps.location.lng(), 0, 0, Config.beacon.symbol, false, 0, true, Config.beacon.ambiguityLevel);

                        loraBeaconPacket    = APRSPacketLib::generateBase91GPSBeaconPacket(beaconCallsign, APRS_TOCALL, Config.beacon.path, Config.beacon.overlay, encodedGPS);
                        aprsisBeaconPacket  = APRSPacketLib::generateAPRSISPacket(loraBeaconPacket);
                    }
                }
            #endif

            // PHG / PHGR / DFS es una extension de datos: solo existe tras una posicion SIN comprimir (APRS 1.0.1, cap. 7 y 9). Tras la
            // comprimida que se enviaba era texto del comentario y los mapas no dibujaban el alcance: con ella la baliza va sin comprimir.
            bool phgPlain = false;
            if (!Config.wxsensor.active && Config.beacon.phgMode > 0) {
                std::string rf(loraBeaconPacket.c_str()), is(aprsisBeaconPacket.c_str());
                if (AprsGate::compressedToPlain(rf, Config.beacon.ambiguityLevel) && AprsGate::compressedToPlain(is, Config.beacon.ambiguityLevel)) {
                    loraBeaconPacket   = rf.c_str();
                    aprsisBeaconPacket = is.c_str();
                    phgPlain = true;
                }
            }

            if (Config.beacon.timestamp || Config.beacon.timeBeaconMode != 0) {     // baliza horaria: la hora UTC del GPS o, sin el, la de NTP
                int hh, mm, ss;
                if (Utils::utcNow(hh, mm, ss)) {
                    std::string rf(loraBeaconPacket.c_str()), is(aprsisBeaconPacket.c_str());
                    if (AprsGate::stampPosition(rf, hh, mm, ss)) loraBeaconPacket = rf.c_str();
                    if (AprsGate::stampPosition(is, hh, mm, ss)) aprsisBeaconPacket = is.c_str();
                }
            }

            // Extension de datos APRS PHG / PHGR / DFS: va justo tras la posicion, antes del comentario; se omite si hay sensor meteo (ocupa la misma ranura). (EA7JRS)
            if (phgPlain) {
                const BEACON& b = Config.beacon;
                auto cd = [](int v){ return v < 0 ? 0 : (v > 9 ? 9 : v); };
                int p = cd((int)lround(sqrt((double)(b.phgPowerW > 0 ? b.phgPowerW : 0))));
                // Altura de la antena SOBRE EL TERRENO MEDIO (HAAT), no la altitud: antes, con 0, se tomaba la del GPS (sobre el mar) y
                // el alcance salia muy exagerado. Sin altura puesta va el digito 0 (10 pies).
                int htFt = b.phgHeightFt > 0 ? b.phgHeightFt : 0;
                int h = htFt > 10 ? cd((int)lround(log((double)htFt / 10.0) / log(2.0))) : 0;
                int g = cd(b.phgGainDbi);
                int d = b.phgDir < 0 ? 0 : (b.phgDir > 8 ? 8 : b.phgDir);
                char ext[12];
                if (b.phgMode == 3) {
                    snprintf(ext, sizeof(ext), "DFS%d%d%d%d", cd(b.dfsStrength), h, g, d);
                } else {
                    int n = snprintf(ext, sizeof(ext), "PHG%d%d%d%d", p, h, g, d);
                    if (b.phgMode == 2 && n > 0 && n < (int)sizeof(ext) - 2) {       // PHGR: ritmo en balizas/hora (1-9, A-Z = 10-35; 0 = no programada)
                        int r  = b.interval > 0 ? (60 / b.interval) : 0;
                        ext[n] = (r <= 0) ? '0' : (r <= 9) ? ('0' + r) : (r <= 35) ? ('A' + (r - 10)) : 'Z';
                        ext[n + 1] = '/';                       // la barra es parte del PHGR: sin ella la tasa se lee como comentario (aprs.org/aprs12/probes.txt)
                        ext[n + 2] = '\0';
                    }
                }
                aprsisBeaconPacket += ext;
                loraBeaconPacket   += ext;
            }

            if (Config.wxsensor.active) {
                String sensorData = (wxModuleType == 0) ? ".../...g...t..." : WX_Utils::readDataSensor();
                aprsisBeaconPacket  += sensorData;
                loraBeaconPacket    += sensorData;
            }
            aprsisBeaconPacket      += Config.beacon.comment;                           // APRS-IS beacon always carries the comment
            int commentEveryX       = max(1, Config.beacon.rfCommentEveryXBeacons);   // safety: 0 or negative behaves as "every beacon"
            if (rfBeaconCounter % commentEveryX == 0) loraBeaconPacket += Config.beacon.comment;
            if (stationCallsignIsValid && Config.tacticalCallsign != "") {
                aprsisBeaconPacket  += " de ";
                aprsisBeaconPacket  += Config.callsign;
                loraBeaconPacket    += " de ";
                loraBeaconPacket    += Config.callsign;
            }

            #if defined(BATTERY_PIN) || defined(HAS_AXP192) || defined(HAS_AXP2101)
                if (Config.battery.sendInternalVoltage || Config.battery.monitorInternalVoltage) {
                    float internalVoltage       = BATTERY_Utils::checkInternalVoltage();
                    if (Config.battery.monitorInternalVoltage && internalVoltage < Config.battery.internalSleepVoltage) {
                        aprsisBeaconPacket      += " **IntBattWarning:SLEEP**";
                        loraBeaconPacket        += " **IntBattWarning:SLEEP**";
                        shouldSleepLowVoltage   = true;
                    }

                    if (Config.battery.sendInternalVoltage) {
                        char internalVoltageInfo[10];   // Enough to hold "xx.xxV\0"
                        snprintf(internalVoltageInfo, sizeof(internalVoltageInfo), "%.2fV", internalVoltage);

                        char sixthLineBuffer[25];       // Enough to hold "    (Batt=xx.xxV)"
                        snprintf(sixthLineBuffer, sizeof(sixthLineBuffer), "    (Batt=%s)", internalVoltageInfo);
                        sixthLine = sixthLineBuffer;

                        if (!Config.battery.sendVoltageAsTelemetry) {
                            aprsisBeaconPacket  += " Batt=";
                            aprsisBeaconPacket  += internalVoltageInfo;
                            loraBeaconPacket    += " Batt=";
                            loraBeaconPacket    += internalVoltageInfo;
                        }
                    }
                }
            #endif

            #ifndef HELTEC_WP_V1
                if (Config.battery.sendExternalVoltage || Config.battery.monitorExternalVoltage) {
                    float externalVoltage       = BATTERY_Utils::checkExternalVoltage();
                    if (Config.battery.monitorExternalVoltage && externalVoltage < Config.battery.externalSleepVoltage) {
                        aprsisBeaconPacket      += " **ExtBattWarning:SLEEP**";
                        loraBeaconPacket        += " **ExtBattWarning:SLEEP**";
                        shouldSleepLowVoltage   = true;
                    }

                    if (Config.battery.sendExternalVoltage) {
                        char externalVoltageInfo[10];  // "xx.xxV\0" (max 7 chars)
                        snprintf(externalVoltageInfo, sizeof(externalVoltageInfo), "%.2fV", externalVoltage);

                        char sixthLineBuffer[25];  // Ensure enough space
                        snprintf(sixthLineBuffer, sizeof(sixthLineBuffer), "    (Ext V=%s)", externalVoltageInfo);
                        sixthLine = sixthLineBuffer;

                        if (!Config.battery.sendVoltageAsTelemetry) {
                            aprsisBeaconPacket  += " Ext=";
                            aprsisBeaconPacket  += externalVoltageInfo;
                            loraBeaconPacket    += " Ext=";
                            loraBeaconPacket    += externalVoltageInfo;
                        }
                    }
                }
            #endif

            if (Config.battery.sendVoltageAsTelemetry && !Config.wxsensor.active && (Config.battery.sendInternalVoltage || Config.battery.sendExternalVoltage)){
                String encodedTelemetry = TELEMETRY_Utils::generateEncodedTelemetry();
                aprsisBeaconPacket  += encodedTelemetry;
                loraBeaconPacket    += encodedTelemetry;
            }

            if (Config.beacon.sendViaAPRSIS && Config.aprs_is.active && passcodeValid && !backupDigiMode) {
                Utils::println("-- Sending Beacon to APRSIS --");
                displayShow(firstLine, secondLine, thirdLine, fourthLine, fifthLine, sixthLine, "SENDING IGATE BEACON", 0);
                seventhLine = "     listening...";
                #ifdef HAS_A7670
                    A7670_Utils::uploadToAPRSIS(aprsisBeaconPacket);
                #else
                    APRS_IS_Utils::upload(aprsisBeaconPacket);
                #endif
                if (Config.syslog.logBeaconOverTCPIP) SYSLOG_Utils::logAPRSISTx(aprsisBeaconPacket);
            }

            if (Config.beacon.sendViaRF || backupDigiMode) {
                Utils::println("-- Sending Beacon to RF --");
                displayShow(firstLine, secondLine, thirdLine, fourthLine, fifthLine, sixthLine, "SENDING DIGI BEACON", 0);
                seventhLine = "     listening...";
                STATION_Utils::addToOutputPacketBuffer(loraBeaconPacket, true);
                rfBeaconCounter++;
            }

            lastBeaconTx = millis();
            lastScreenOn = millis();
            beaconUpdate = false;
        }

        checkStatusInterval();
        if (statusUpdate && Config.beacon.statusActive && !Config.beacon.statusPacket.isEmpty()) processStatus();
    }

    void checkDisplayInterval() {
        uint32_t lastDisplayTime = millis() - lastScreenOn;
        if (!Config.display.alwaysOn && lastDisplayTime >= Config.display.timeout * 1000) {
            displayToggle(false);
        }
    }

    void validateFreqs() {
        if (Config.loramodule.txFreq != Config.loramodule.rxFreq && abs(Config.loramodule.txFreq - Config.loramodule.rxFreq) < 125000) {
            Serial.println("Tx Freq less than 125kHz from Rx Freq ---> NOT VALID");
            displayShow("Tx Freq is less than ", "125kHz from Rx Freq", "device will autofix", "and then reboot", 1000);
            Config.loramodule.txFreq = Config.loramodule.rxFreq; // Inform about that but then change the TX QRG to RX QRG and reset the device
            Config.beacon.beaconFreq = 1;   // return to LoRa Tx Beacon Freq
            Config.writeFile();
            ESP.restart();
        }
    }

    String padForDisplay(const String& text) {      // left-aligned, 9 chars wide (callsign column on screen)
        char buffer[10];
        snprintf(buffer, sizeof(buffer), "%-9s", text.c_str());
        return String(buffer);
    }

    void updateLoRaPacketDisplayInfo(APRSPacket& aprsPacket, const uint8_t packetType) {
        switch (packetType) {
            case 0: // LoRa-APRS
                fifthLine = "LoRa Rx ----> APRS-IS";
                break;
            case 1: // Digipeater
                fifthLine = "LoRa Rx ----> LoRa Tx";
                break;
        }

        sixthLine = padForDisplay(aprsPacket.sender);

        switch (aprsPacket.type) {
            case 1:     // MESSAGE
                sixthLine += "> MESSAGE";
                break;
            case 2:     // STATUS
                sixthLine += "> NEW STATUS";
                break;
            case 0:     // GPS
                sixthLine += "> GPS BEACON";
                if (!Config.syslog.active) GPS_Utils::buildDistanceAndComment(aprsPacket.latitude, aprsPacket.longitude, aprsPacket.payload);
                seventhLine = "RSSI:";
                seventhLine += String(rssi);
                seventhLine += "dBm";
                seventhLine += (rssi <= -100) ? " " : "  ";
                if (distance.indexOf(".") == 1) seventhLine += " ";
                seventhLine += "D:";
                seventhLine += distance;
                seventhLine += "km";
                break;
            case 3:     // TELEMETRY
                sixthLine += "> TELEMETRY";
                break;
            case 4:     // MIC-E
                sixthLine += ">  MIC-E";
                break;
            case 5:     // OBJECT
                sixthLine += ">  OBJECT";
                break;
            default:    // unrecognized
                sixthLine += "> ?????????";
                break;
        }
        if (aprsPacket.type != 0) {    // Common assignment for non-GPS cases
            seventhLine = "RSSI:";
            seventhLine += String(rssi);
            seventhLine += "dBm SNR: ";
            seventhLine += String(snr);
            seventhLine += "dBm";
        }
    }

    void updateAPRSISPacketDisplayInfo(const String& packet) {
        fifthLine = "APRS-IS ----> LoRa Tx";

        sixthLine = padForDisplay(packet.substring(0,packet.indexOf(">")));

        if (packet.indexOf("::") > 0) {
            sixthLine += "> MESSAGE";
        } else {
            sixthLine += ">  OBJECT";
        }
        seventhLine = "";
    }

    void print(const String& text) {
        if (!Config.tnc.enableSerial) {
            Serial.print(text);
        }
    }

    void println(const String& text) {
        if (!Config.tnc.enableSerial) {
            Serial.println(text);
        }
    }

    void checkRebootMode() {
        if (Config.rebootMode && Config.rebootModeTime > 0) {
            Serial.println("(Reboot Time Set to " + String(Config.rebootModeTime) + " hours)");
        }
    }

    void checkRebootTime() {
        if (Config.rebootMode && Config.rebootModeTime > 0) {
            if (millis() > Config.rebootModeTime * 60 * 60 * 1000) {
                Serial.println("\n*** Automatic Reboot Time Restart! ****\n");
                ESP.restart();
            }
        }
    }

    void checkSleepByLowBatteryVoltage(uint8_t mode) {
        if (shouldSleepLowVoltage) {
            if (mode == 0) {    // at startup
                delay(3000);
            }
            Serial.println("\n\n*** Sleeping Low Battery Voltage ***\n\n");
            esp_sleep_enable_timer_wakeup(30 * 60 * 1000000); // sleep 30 min
            if (mode == 1) {    // low voltage detected after a while
                displayToggle(false);
            }
            #ifdef VEXT_CTRL_PIN
                POWER_Utils::vext_ctrl_OFF();       // VEXT off before deep sleep (always, regardless of ecoMode)
            #endif
            #ifdef FAN_CTRL_PIN
                THERMAL_Utils::turnOffFan();
            #endif
            LoRa_Utils::sleepRadio();
            POWER_Utils::deactivateGPS();       // GPS rail off (AXP boards), otherwise it keeps draining the low battery while sleeping
            #ifdef RADIO_VCC_PIN
                digitalWrite(RADIO_VCC_PIN, LOW);   // cut LoRa module power (QRP Labs LightGateway) so it draws nothing while sleeping
            #endif
            #ifdef SOLAR_CHARGE_PIN
                gpio_hold_en((gpio_num_t)SOLAR_CHARGE_PIN);     // keep charge on/off decided by temperature while sleeping
                gpio_deep_sleep_hold_en();
            #endif
            transmitFlag = true;
            delay(100);
            esp_deep_sleep_start();
        }
    }

    bool callsignIsValid(const String& callsign) {
        if (callsign == "WLNK-1") return true;
        int totalCallsignLength = callsign.length();
        if (totalCallsignLength < 4) return false;

        int hyphenIndex         = callsign.indexOf("-");
        int baseCallsignLength  = (hyphenIndex > 0) ? hyphenIndex : totalCallsignLength;

        if (hyphenIndex > 0) {    // SSID Validation
            if (hyphenIndex < 4) return false;                                  // base Callsign must have at least 4 characters
            int ssidStart   = hyphenIndex + 1;
            int ssidLength  = totalCallsignLength - ssidStart;
            if (ssidLength == 0 || ssidLength > 2) return false;
            if (callsign.indexOf('-', ssidStart) != -1) return false;           // avoid another "-" in ssid
            if (ssidLength == 2 && callsign[ssidStart] == '0') return false;    // ssid can't start with "0"
            for (int i = ssidStart; i < totalCallsignLength; i++) {
                if (!isDigit(callsign[i])) return false;
            }
        }

        if (baseCallsignLength < 4 || baseCallsignLength > 6) return false;

        bool padded = false;    // Callsigns with 4 characters like A0AA are padded into 5 characters for further analisis : A0AA --> _A0AA
        if (baseCallsignLength == 4 && isAlpha(callsign[0]) && isDigit(callsign[1]) && isAlpha(callsign[2]) && isAlpha(callsign[3])) padded = true;
        char c0, c1, c2, c3;
        if (padded) {
            c0 = ' ';
            c1 = callsign[0];
            c2 = callsign[1];
            c3 = callsign[2];
        } else {
            c0 = callsign[0];
            c1 = callsign[1];
            c2 = callsign[2];
            c3 = callsign[3];
        }
        if (!isDigit(c2) || !isAlpha(c3)) {                                     // __0A__ must be validated
            if (c0 != 'R' && !isDigit(c1) && !isAlpha(c2)) return false;        // to accepto R0A___
        }

        bool isValid =
            ((isAlphaNumeric(c0) || c0 == ' ') && isAlpha(c1)) ||               //  AA0A (+A+A) + _A0AA (+A) + 0A0A (+A+A)
            (isAlpha(c0) && isDigit(c1)) ||                                     //  A00A (+A+A)
            (c0 == 'R' && baseCallsignLength == 6 && isDigit(c1) && isAlpha(c2) && isAlpha(c3) && isAlpha(callsign[4]));  //  R0AA (+A+A)
        if (!isValid) return false;                                             // also 00__ avoided

        if (baseCallsignLength > 4 ) {                                          // to validate ____AA
            for (int i = 4; i < baseCallsignLength; i++) {
                if (!isAlpha(callsign[i])) return false;
            }
        }
        return true;
    }

    void startupDelay() {
        if (Config.startupDelay > 0) {
            displayShow("", "  STARTUP DELAY ...", "", "", 0);
            delay(Config.startupDelay * 60 * 1000);
        }
    }

}

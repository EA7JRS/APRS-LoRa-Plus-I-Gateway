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
#include <WiFi.h>
#include "configuration.h"
#include "station_utils.h"
#include "aprs_is_utils.h"
#include "digi_utils.h"
#include "wifi_utils.h"
#include "lora_utils.h"
#include "display.h"
#include "utils.h"
#include "aprs_gate.h"
#include "aprs_is.h"


extern Configuration    Config;
extern uint32_t         lastScreenOn;
extern APRSPacket       lastAprsPacket;
extern String           firstLine;
extern String           secondLine;
extern String           thirdLine;
extern String           fourthLine;
extern String           fifthLine;
extern String           sixthLine;
extern String           seventhLine;
extern bool             backupDigiMode;


// APRS LoRa+ iGate (Manuel - EA7JRS): en la misma frecuencia el digipeater sigue las reglas New-N de lib/aprs_gate
// (WIDEn-N, alias, corte de rutas abusivas, duplicados, espera viscosa y limites de emision). El digipeater de
// frecuencia cruzada conserva la logica original de CA2RXU.
static AprsGate::DupeCache       digiDupes(48);
static AprsGate::ViscousQueue    digiViscous(8);
static AprsGate::RateLimiter     digiRate(64);
static AprsGate::SourceLimiter   digiSrcRate(24);
static DIGI_Utils::Stats         digiStats = {0, 0, 0, 0};

namespace DIGI_Utils {

    const Stats& stats() { return digiStats; }

    static AprsGate::DigiConfig engineConfig() {
        AprsGate::DigiConfig c;
        const String& call = (Config.tacticalCallsign == "" ? Config.callsign : Config.tacticalCallsign);
        c.mycall        = call.c_str();
        c.mode          = (Config.digi.mode >= 1 && Config.digi.mode <= 3) ? Config.digi.mode : (backupDigiMode ? AprsGate::DIGI_FILLIN : AprsGate::DIGI_OFF);
        c.maxN          = Config.digi.maxHops;
        c.directOnly    = Config.digi.directOnly;
        c.trapExcess    = Config.digi.trapExcess;
        if (Config.tacticalCallsign != "") c.owncalls.push_back(Config.callsign.c_str());   // con tactico, el indicativo real tambien es propio
        int start = 0;
        const String& al = Config.digi.aliases;
        while (start < (int)al.length()) {
            int comma = al.indexOf(',', start);
            if (comma == -1) comma = al.length();
            String a = al.substring(start, comma);
            a.trim();
            if (a.length() >= 2 && a.length() <= 7) c.aliases.push_back(a.c_str());
            start = comma + 1;
        }
        return c;
    }

    String cleanPath(const String& path) {
        String result;
        unsigned int start = 0;
        while (true) {
            int delim = path.indexOf(',', start);
            int end = (delim == -1) ? path.length() : delim;
            String token = path.substring(start, end);
            if (token != "WIDE1*" && token != "WIDE2*") {
                if (result.length() > 0) result += ",";
                result += token;
            }
            if (delim == -1) break;
            start = delim + 1;
        }
        return result;
    }

    static int pathTokenIndex(const String& path, const String& token) {
        unsigned int start = 0;
        while (start < path.length()) {
            int end = path.indexOf(",", start);
            if (end == -1) end = path.length();
            if (path.substring(start, end) == token) return start;
            start = end + 1;
        }
        return -1;
    }

    String processMode3Path(const String& path, const String& stationCallsign) {
        int start = 0;
        bool prevTokensAllStar = true;
        int ownTokenEnd = -1;

        while (start < path.length()) {
            int delim = path.indexOf(',', start);
            if (delim == -1) delim = path.length();         // busca todo hasta lograr encontra una coma o el final del string

            String token = path.substring(start, delim);
            bool tokenIsOwn = (token == stationCallsign) || (token == stationCallsign + "*");
            bool tokenStar = token.endsWith("*");

            if (tokenIsOwn) {
                if (tokenStar) return "";                   // already digipeated
                if (!prevTokensAllStar) return "";          // earlier tokens must be marked
                ownTokenEnd = delim;
                break;
            }

            if (!tokenStar) prevTokensAllStar = false;
            start = delim + 1;
        }

        if (ownTokenEnd == -1) return "";
        String tempPacket = cleanPath(path.substring(0, ownTokenEnd));
        return tempPacket + "*" + path.substring(ownTokenEnd);
    }

    String buildPacket(const String& path, const String& packet, bool crossFreq) {
        String stationCallsign  = (Config.tacticalCallsign == "" ? Config.callsign : Config.tacticalCallsign);
        String suffix           = (lastAprsPacket.header != "") ? ":}" : ":";
        int suffixIndex         = packet.indexOf(suffix);
        String packetToRepeat;
        if (!crossFreq) {
            int digiMode        = Config.digi.mode;
            String tempPath     = path;

            if (tempPath.indexOf("WIDE1-1") != -1 && (digiMode == 1 || digiMode == 2 || backupDigiMode)) {    // WIDE1-1
                if (tempPath.indexOf("*") != -1 ) return "";                                // "*" shouldn't be in WIDE1-1 (only) type of packet
                if (pathTokenIndex(tempPath, "WIDE1-1") != 0) return "";                    // WIDE1-1 must be the first hop
                tempPath = stationCallsign + "*" + tempPath.substring(7);
            } else if (tempPath.indexOf("WIDE2-") != -1 && digiMode == 2) {                 // WIDE2-n Digipeater
                tempPath = cleanPath(path);
                int idx = pathTokenIndex(tempPath, "WIDE2-1");
                if (idx != -1) {
                    tempPath = tempPath.substring(0, idx) + stationCallsign + "*" + tempPath.substring(idx + 7);
                } else {
                    idx = pathTokenIndex(tempPath, "WIDE2-2");
                    if (idx == -1) return "";
                    tempPath = tempPath.substring(0, idx) + stationCallsign + "*,WIDE2-1" + tempPath.substring(idx + 7);
                }
            } else if (digiMode == 3) {                                                     // Repeat if station callsign is in path (free to repeat).
                tempPath = processMode3Path(tempPath, stationCallsign);
                if (tempPath == "") return "";
            }
            packetToRepeat = packet.substring(0, packet.indexOf(",") + 1);
            packetToRepeat += tempPath;
        } else {   // CrossFreq Digipeater
            String cleanedPath = cleanPath(path);
            if (pathTokenIndex(cleanedPath, stationCallsign) != -1 ||
                pathTokenIndex(cleanedPath, stationCallsign + "*") != -1) return "";         // stationCallsign shouldn't be in path (exact token, path only)
            if (Config.tacticalCallsign != "" &&
                (pathTokenIndex(cleanedPath, Config.callsign) != -1 ||
                 pathTokenIndex(cleanedPath, Config.callsign + "*") != -1)) return "";      // ni el indicativo real si se firma con el tactico (EA7JRS)
            packetToRepeat = cleanPath(packet.substring(0, suffixIndex));
            packetToRepeat += ",";
            packetToRepeat += stationCallsign;
            packetToRepeat += "*";
        }
        packetToRepeat += APRSPacketLib::checkForStartingBytes(packet.substring(suffixIndex));
        return packetToRepeat;
    }

    String generateDigipeatedPacket(const String& packet){
        String temp;
        if (lastAprsPacket.header != "") {   // thirdparty : only header is used
            const String& header = packet.substring(0, packet.indexOf(":}"));
            temp = header.substring(header.indexOf(">") + 1);
        } else {
            temp = packet.substring(packet.indexOf(">") + 1, packet.indexOf(":"));
        }
        int commaIndex      = temp.indexOf(",");
        int digiMode        = Config.digi.mode;
        bool crossFreq      = abs(Config.loramodule.txFreq - Config.loramodule.rxFreq) >= 125000;   // CrossFreq Digi

        if (!crossFreq) {                                   // misma frecuencia: reglas New-N del motor
            std::string out;
            if (AprsGate::digipeat(AprsGate::parse(AprsIs::firstLine(packet.c_str())), engineConfig(), out) != AprsGate::DIGI_REPEAT) return "";
            return String(out.c_str());
        }

        if (commaIndex > 2) {   // "path" found
            const String& path  = temp.substring(commaIndex + 1);
            if (digiMode == 1 || backupDigiMode) {
                bool hasWide = path.indexOf("WIDE1-1") != -1;
                if (hasWide || crossFreq) {
                    return buildPacket(path, packet, !hasWide);
                }
                return "";
            }
            if (digiMode == 2) {
                int wide1Index = path.indexOf("WIDE1-1");
                int wide2Index = path.indexOf("WIDE2-");
                bool hasWide1 = wide1Index != -1;
                bool hasWide2 = wide2Index != -1;

                if (hasWide1 && hasWide2 && wide2Index < wide1Index) return "";                     // check that WIDE1 before WIDE2

                if (hasWide1 || hasWide2) return buildPacket(path, packet, false);      // regular APRS with WIDEn-N

                if (crossFreq) return buildPacket(path, packet, true);                  // CrossFreq (without WIDE)

                return "";
            }
            if (digiMode == 3) {
                String stationCallsign  = (Config.tacticalCallsign == "" ? Config.callsign : Config.tacticalCallsign);
                bool containsOwnCall    = path.indexOf(stationCallsign) != -1;
                if (containsOwnCall) return buildPacket(path, packet, false);
                return "";
            }
            return "";
        }

        if (commaIndex == -1 && (digiMode == 1 || backupDigiMode || digiMode == 2) && crossFreq) return buildPacket("", packet, true);  // no "path" but is CrossFreq Digi

        return "";
    }

    void processLoRaPacket(const String& packet) {
        String stationCallsign = Config.tacticalCallsign == "" ? Config.callsign : Config.tacticalCallsign;
        if (lastAprsPacket.sender == stationCallsign || lastAprsPacket.sender == Config.callsign) return;   // lo propio no se repite, tambien con indicativo tactico (EA7JRS)
        if (lastAprsPacket.header == "" && Config.tacticalCallsign == "" && !Utils::callsignIsValid(lastAprsPacket.sender)) return;  // No thirdParty + no tactical y no valid callsign

        // NOGATE / RFONLY solo afectan a los iGates: el digipeater repite igual.
        // El paquete se repite tal cual llego (ni se quitan espacios finales): solo se corta en CR / LF
        const AprsGate::Packet parsed = AprsGate::parse(AprsIs::firstLine(packet.substring(3).c_str()));
        if (!parsed.valid) return;
        const uint32_t now = millis();
        const uint32_t key = AprsGate::dupeKey(parsed);
        if (digiViscous.cancel(key)) {                      // otro digipeater lo ha repetido durante la espera: no hace falta
            digiStats.viscousDropped++;
            return;
        }
        if (digiDupes.seen(key, now, (uint32_t)Config.digi.dupeSec * 1000UL)) {
            digiStats.duplicates++;
            return;
        }

        STATION_Utils::updateLastHeard(lastAprsPacket.sender);
        Utils::updateLoRaPacketDisplayInfo(lastAprsPacket, 1);               // Digi
        bool queryMessage = false;
        if (lastAprsPacket.type == 1) {   // MESSAGE
            if (lastAprsPacket.addressee == stationCallsign) {     // it's a message for me!
                String AddresseeAndMessage = lastAprsPacket.addressee + ":" + lastAprsPacket.payload;
                queryMessage = APRS_IS_Utils::processReceivedLoRaMessage(lastAprsPacket.sender, APRSPacketLib::checkForStartingBytes(AddresseeAndMessage));
            }
        }
        if (queryMessage) {                         // answer should not be repeated.
            digiDupes.add(key, now);
            return;
        }

        String loraPacket = generateDigipeatedPacket(packet.substring(3));
        if (loraPacket == "") return;
        digiDupes.add(key, now);                    // desde aqui, otra copia del mismo paquete es un duplicado
        if (!digiSrcRate.allow(parsed.src, now, Config.digi.srcRatePerMin) || !digiRate.allow(now, Config.digi.ratePerMin)) {
            digiStats.rateLimited++;
            return;
        }
        if (Config.digi.viscousSec > 0 && digiViscous.hold(key, loraPacket.c_str(), now, (uint32_t)Config.digi.viscousSec * 1000UL)) return;   // espera
        digiStats.repeated++;
        STATION_Utils::addToOutputPacketBuffer(loraPacket, false, true);
        if (Config.digi.ecoMode != 1) displayToggle(true);
        lastScreenOn = millis();
    }

    void loop() {
        std::string due;
        while (digiViscous.pop(millis(), due)) {    // nadie mas lo repitio: sale ahora
            digiStats.repeated++;
            STATION_Utils::addToOutputPacketBuffer(String(due.c_str()), false, true);
        }
    }

}

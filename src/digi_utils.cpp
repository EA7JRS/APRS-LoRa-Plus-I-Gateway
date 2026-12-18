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
// (WIDEn-N, alias, corte de rutas abusivas, duplicados, espera viscosa y limites de emision). El de frecuencia cruzada
// usa el mismo motor (crossDigipeat): New-N cuando toca y, si no, el paquete pasa a la otra frecuencia con la ruta gastada.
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

    String generateDigipeatedPacket(const String& packet) {
        const bool crossFreq = abs(Config.loramodule.txFreq - Config.loramodule.rxFreq) >= 125000;
        const AprsGate::Packet parsed = AprsGate::parse(AprsIs::firstLine(packet.c_str()));
        std::string out;
        const AprsGate::DigiResult r = crossFreq ? AprsGate::crossDigipeat(parsed, engineConfig(), out)
                                                 : AprsGate::digipeat(parsed, engineConfig(), out);
        return r == AprsGate::DIGI_REPEAT ? String(out.c_str()) : String("");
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

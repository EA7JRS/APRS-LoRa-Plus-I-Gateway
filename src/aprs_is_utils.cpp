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
#include <WiFiClient.h>
#include "configuration.h"
#include "aprs_tocall.h"
#include "aprs_gate.h"
#include "aprs_is.h"
#include <string>
#include "network_manager.h"
#include "net_connector.h"
#include "aprs_is_utils.h"
#include "station_utils.h"
#include "board_pinout.h"
#include "syslog_utils.h"
#include "query_utils.h"
#include "A7670_utils.h"
#include "digi_utils.h"
#include "tnc_utils.h"
#include "display.h"
#include "utils.h"


extern Configuration        Config;
extern APRSPacket           lastAprsPacket;
extern NetManager       *networkManager;
extern WiFiClient           aprsIsClient;
extern uint32_t             lastScreenOn;
extern String               firstLine;
extern String               secondLine;
extern String               thirdLine;
extern String               fourthLine;
extern String               fifthLine;
extern String               sixthLine;
extern String               seventhLine;
extern bool                 modemLoggedToAPRSIS;
extern bool                 backupDigiMode;
extern String               versionNumber;

bool        passcodeValid   = false;
uint32_t    lastServerCheck = 0;

// APRS LoRa+ iGate (Manuel - EA7JRS): acceso a APRS-IS segun las notas de aprsc para autores de iGates
// (lib/aprs_gate/aprs_is.h): un solo intento por vez y espaciados, respuesta de acceso comprobada, vigilancia
// del enlace, paquetes sin modificar y reglas de Internet a radio del motor (lib/aprs_gate/aprs_gate.h).
extern std::string              lastRawFrame;
static AprsIs::Backoff          isBackoff;
static bool                     isWasConnected  = false;
static bool                     passcodeRejected = false;
static uint32_t                 lastServerRx    = 0;
static String                   isServerId      = "";
static std::string              isRxLine;
static bool                     isRxOverflow    = false;
static AprsGate::HeardTable     rfHeard(40);
static AprsGate::RateLimiter    isToRfRate(32);
static APRS_IS_Utils::Stats     isStats = {0, 0, 0, 0};
struct CourtesyPosit { String station; uint32_t t; bool used; };
static CourtesyPosit            courtesy[6];


#ifdef HAS_A7670
    extern bool             stationBeacon;
#endif


namespace APRS_IS_Utils {

    // APRS LoRa+ iGate: con "serverAuto" se usa la direccion regional de aprs2.net que toca por la posicion de la estacion
    String serverName() {
        if (!Config.aprs_is.serverAuto) return Config.aprs_is.server;
        return String(AprsGate::regionalServer(Config.beacon.latitude, Config.beacon.longitude));
    }


    void upload(const String& line) {
        if (line == "") return;                     // never send an empty line to APRS-IS
        if (line.length() > AprsIs::MAX_LINE || line.indexOf('\n') >= 0 || line.indexOf('\r') >= 0) return;
        aprsIsClient.print(line + "\r\n");
    }

    // Linea en bytes, tal cual: sin pasar por String, que la cortaria en un byte nulo
    static bool uploadRaw(const std::string& line) {
        if (!AprsIs::lineOk(line)) return false;
        aprsIsClient.write((const uint8_t*)line.data(), line.size());
        aprsIsClient.write((const uint8_t*)"\r\n", 2);
        return true;
    }

    const Stats& stats() { return isStats; }

    // 0 = apagado, 1 = sin conexion / reintentando, 2 = conectado esperando respuesta, 3 = verificado, 4 = codigo rechazado
    int state() {
        if (!Config.aprs_is.active && !passcodeRejected) return 0;
        if (passcodeRejected) return 4;
        if (!Utils::callsignVerified()) return 5;
        if (!aprsIsClient.connected()) return 1;
        return passcodeValid ? 3 : 2;
    }
    String serverId() { return isServerId; }

    void noteHeardOnRF() {                          // cada paquete recibido por radio: quien y a cuantos saltos
        if (lastRawFrame.empty()) return;
        const AprsGate::Packet p = AprsGate::parse(AprsIs::firstLine(lastRawFrame));
        if (!p.valid) return;
        const uint32_t now = millis();
        rfHeard.heard(p.src, p.usedHops(), now);
        // Consulta general ?IGATE? (APRS, cap. 15): un iGate contesta con sus capacidades, MSG_CNT = mensajes pasados
        // a radio y LOC_CNT = estaciones locales a las que pasaria mensajes. Como mucho una respuesta por minuto.
        static uint32_t lastAnswer = 0;
        if (p.info.compare(0, 7, "?IGATE?") == 0 && Config.aprs_is.active && Config.loramodule.txActive && (lastAnswer == 0 || now - lastAnswer > 60000UL)) {
            lastAnswer = now;
            String answer = Config.callsign + ">" + APRS_TOCALL + ":<IGATE,MSG_CNT=" + String(isStats.messagesToRf) + ",LOC_CNT=" +
                            String((unsigned)rfHeard.count(now, (uint32_t)Config.igate.heardWindowMin * 60000UL));
            STATION_Utils::addToOutputPacketBuffer(answer);
        }
    }

    // Un intento cada vez, con esperas crecientes (5 s ... 5 min). El nombre se resuelve por DNS en cada intento.
    // La resolucion y la conexion TCP las hace una tarea aparte (net_connector): el bucle principal sigue leyendo la
    // radio mientras tanto y aqui solo se recoge el resultado.
    void connect() {
        const uint32_t now = millis();
        if (passcodeRejected) return;
        if (!Utils::callsignVerified()) return;     // indicativo sin validar con DMR ID / CCS7: no se entra en APRS-IS
        if (isWasConnected) {                       // la conexion se ha caido
            isWasConnected = false;
            passcodeValid = false;
            aprsIsClient.stop();
            isBackoff.failed(now);
            Serial.println("APRS-IS: connection lost, next try in " + String(isBackoff.currentDelaySec()) + " s");
            return;
        }
        const NetConnector::Result r = NetConnector::take(NetConnector::APRS_IS, aprsIsClient);
        if (r == NetConnector::PENDING) return;
        if (r == NetConnector::FAILED) {
            isBackoff.failed(now);
            Serial.println("APRS-IS: connection to " + serverName() + " failed, next try in " + String(isBackoff.currentDelaySec()) + " s");
            return;
        }
        const std::string login = AprsIs::loginLine(Config.callsign.c_str(), Config.aprs_is.passcode.c_str(), "APRS-LoRa-Plus-iGate", versionNumber.c_str(), Config.aprs_is.filter.c_str());
        if (r == NetConnector::DONE) {
            Serial.println("APRS-IS: connected");
            isWasConnected  = true;
            lastServerRx    = now;
            isBackoff.connected(now);
            if (login.empty() || !uploadRaw(login)) aprsIsClient.stop();    // se anota como caida en la siguiente vuelta
            return;
        }
        if (!isBackoff.ready(now)) return;
        if (login.empty()) {
            Serial.println("APRS-IS: callsign not valid for login");
            isBackoff.failed(now);
            return;
        }
        passcodeValid = false;
        isRxLine.clear();
        isRxOverflow = false;
        aprsIsClient.stop();
        Serial.println("Connecting to APRS-IS (" + serverName() + ":" + String(Config.aprs_is.port) + ") ...");
        if (!NetConnector::start(NetConnector::APRS_IS, serverName(), (uint16_t)Config.aprs_is.port, 4000)) isBackoff.failed(now);
    }

    void updateWiFiAPRSISDisplayInfo() {
        static String lastWifiState     = "";
        static String lastAprsisState   = "";
        String wifiState, aprsisState;
        if (networkManager->isWiFiConnected()) {
            wifiState = "OK";
        } else {
            if (backupDigiMode || Config.digi.ecoMode == 1 || Config.digi.ecoMode == 2) {
                wifiState = "--";
            } else {
                wifiState = "AP";
            }
        }

        if (!Config.aprs_is.active) {
            aprsisState = "OFF";
        } else {
            #ifdef HAS_A7670
                if (modemLoggedToAPRSIS) {
                    aprsisState = "OK";
                } else {
                    aprsisState = "--";
                }
            #else
                if (aprsIsClient.connected()) {
                    aprsisState = "OK";
                } else {
                    aprsisState = "--";
                }
            #endif
        }

        if (wifiState != lastWifiState || aprsisState != lastAprsisState) {     // wake display only on status change (not every loop) so display timeout works
            if (!Config.display.alwaysOn && Config.display.timeout != 0) displayToggle(true);
            lastScreenOn    = millis();
            lastWifiState   = wifiState;
            lastAprsisState = aprsisState;
        }

        secondLine = "WiFi: ";
        secondLine += wifiState;
        secondLine += " APRS-IS: ";
        secondLine += aprsisState;
    }

    // Paquete de radio listo para APRS-IS, sin tocar su contenido: se corta en el primer CR / LF y se anade qAR
    // (iGate con transmision) o qAO (solo recepcion). "" si el paquete no debe subirse (NOGATE, RFONLY, TCPIP, consulta...).
    static std::string buildRawUpload() {
        std::string out;
        const bool txIgate = Config.loramodule.txActive && (Config.aprs_is.messagesToRF || Config.aprs_is.objectsToRF);
        if (AprsGate::rfToIs(AprsGate::parse(AprsIs::firstLine(lastRawFrame)), Config.callsign.c_str(), txIgate, out) != AprsGate::GATE_OK) return "";
        return out;
    }

    String buildPacketToUpload(const String& packet) {      // vista de texto (modem A7670 y registro)
        (void)packet;
        return String(buildRawUpload().c_str());
    }

    String buildIS2Meta() {
        static String fixedTail;                    // rx_modem + rx_bitrate + rx_frequency: RX config doesn't change at runtime
        if (fixedTail == "") {
            // LoRa bit rate = SF * (BW / 2^SF) * 4/CR   (CR = denominator: 5..8)
            uint32_t bitrate = (uint32_t)(Config.loramodule.rxSpreadingFactor
                               * ((float)Config.loramodule.rxSignalBandwidth / (1 << Config.loramodule.rxSpreadingFactor))
                               * (4.0 / Config.loramodule.rxCodingRate4));
            fixedTail = " rx_modem=2 rx_bitrate=" + String(bitrate) + " rx_frequency=" + String(Config.loramodule.rxFreq);
        }
        return "#is2-meta rx_rssi_dbm=" + String(lastAprsPacket.rssi) + " rx_snr_db=" + String(lastAprsPacket.snr, 1) + fixedTail;
    }

    bool processReceivedLoRaMessage(const String& sender, const String& packet) {
        String receivedMessage;
        int leftCurlyBraceIndex = packet.indexOf("{");
        int colonIndex          = packet.indexOf(":");
        if (leftCurlyBraceIndex > 0) {     // ack?
            String ackCallsign  = (Config.tacticalCallsign == "") ? Config.callsign : Config.tacticalCallsign;     // ack from the callsign the message was addressed to
            String ackPath      = (lastAprsPacket.header == "") ? "RFONLY," + Config.beacon.path : Config.beacon.path;
            String ackPacket    = APRSPacketLib::generateAckPacket(ackCallsign, APRS_TOCALL, ackPath, sender, packet);
            if (ackPacket != "") STATION_Utils::addToOutputPacketBuffer(ackPacket);
            receivedMessage = packet.substring(colonIndex + 1, leftCurlyBraceIndex);
        } else {
            receivedMessage = packet.substring(colonIndex + 1);
        }
        if (QUERY_Utils::isQuery(receivedMessage)) {
            if (!Config.display.alwaysOn && Config.display.timeout != 0) displayToggle(true);

            String queryAnswer = QUERY_Utils::process(receivedMessage, sender, false, lastAprsPacket.header != "");
            if (queryAnswer != "") STATION_Utils::addToOutputPacketBuffer(queryAnswer);     // unknown query: no answer
            lastScreenOn = millis();
            displayShow(firstLine, secondLine, thirdLine, fourthLine, fifthLine, "Callsign = " + sender, "TYPE --> QUERY", 0);
            return true;
        } else {
            return false;
        }
    }

    void processLoRaPacket(const String& packet) {
        (void)packet;
        if (!(passcodeValid && (aprsIsClient.connected() || modemLoggedToAPRSIS))) return;     // sin conexion no se guarda nada para despues
        if (lastAprsPacket.sender == Config.callsign) return;
        // Un mensaje para mi (consulta) se contesta y no se sube. Los duplicados no se filtran: de eso se ocupa el servidor.
        if (lastAprsPacket.header == "" && lastAprsPacket.type == 1 && lastAprsPacket.addressee == Config.callsign) {
            String AddresseeAndMessage = lastAprsPacket.addressee + ":" + lastAprsPacket.payload;
            if (processReceivedLoRaMessage(lastAprsPacket.sender, APRSPacketLib::checkForStartingBytes(AddresseeAndMessage))) return;
        }
        const std::string up = buildRawUpload();
        if (up.empty()) return;
        STATION_Utils::updateLastHeard(lastAprsPacket.sender);
        Utils::updateLoRaPacketDisplayInfo(lastAprsPacket, 0);  // LoRa-APRS
        if (!Config.display.alwaysOn && Config.display.timeout != 0) displayToggle(true);
        lastScreenOn = millis();
        #ifdef HAS_A7670
            stationBeacon = true;
            A7670_Utils::uploadToAPRSIS(String(up.c_str()));
            stationBeacon = false;
        #else
            if (Config.aprs_is.is2Metadata) upload(buildIS2Meta());         // IS2PLAIN: meta line right before the packet
            if (!uploadRaw(up)) return;
        #endif
        isStats.rfToIs++;
        Utils::println("(Uploaded to APRS-IS)");
        displayShow(firstLine, secondLine, thirdLine, fourthLine, fifthLine, sixthLine, seventhLine, 0);
    }

    String buildPacketToTx(const String& aprsisPacket, uint8_t packetType) {
        String packet = aprsisPacket;
        packet.trim();
        String outputPacket = APRSPacketLib::generateBasePacket(Config.callsign, APRS_TOCALL, Config.beacon.path);
        outputPacket += ":}";
        outputPacket += packet.substring(0, packet.indexOf(",")); // Callsign>Tocall
        outputPacket.concat(",TCPIP,");
        outputPacket.concat(Config.callsign);
        outputPacket.concat("*");
        int colonEqualIndex         = packet.indexOf(":=");
        int doubleColonIndex        = packet.indexOf("::");
        int colonInvAccentIndex     = packet.indexOf(":`");

        switch (packetType) {
            case 0: // gps
                if (colonEqualIndex > 0) {
                    outputPacket += packet.substring(colonEqualIndex);
                } else {
                    outputPacket += packet.substring(packet.indexOf(":!"));
                }
                break;
            case 1: // messages
                outputPacket += packet.substring(doubleColonIndex);
                break;
            case 2: // status
                outputPacket += packet.substring(packet.indexOf(":>"));
                break;
            case 3: // telemetry
                outputPacket += packet.substring(doubleColonIndex);
                break;
            case 4: // mic-e
                if (colonInvAccentIndex > 0) {
                    outputPacket += packet.substring(colonInvAccentIndex);
                } else {
                    outputPacket += packet.substring(packet.indexOf(":'"));
                }
                break;
            case 5: // object
                outputPacket += packet.substring(packet.indexOf(":;"));
                break;
        }
        return outputPacket;
    }

    void processAckMessage(const String& sender, const String& message) {
        String ackPacket = APRSPacketLib::generateAckPacket(Config.callsign, APRS_TOCALL, "", sender, message);
        if (ackPacket == "") return;
        ackPacket = APRSPacketLib::generateAPRSISPacket(ackPacket);
        #ifdef HAS_A7670
            A7670_Utils::uploadToAPRSIS(ackPacket);
        #else
            upload(ackPacket);
        #endif
    }

    static bool courtesyTake(const String& station) {       // true una sola vez por mensaje pasado a radio (30 min de plazo)
        for (auto& c : courtesy) {
            if (c.used && c.station == station) { c.used = false; return (uint32_t)(millis() - c.t) < 1800000UL; }
        }
        return false;
    }
    static void courtesyAdd(const String& station) {
        CourtesyPosit* slot = &courtesy[0];
        for (auto& c : courtesy) {
            if (c.used && c.station == station) { c.t = millis(); return; }
            if (!c.used) { slot = &c; break; }
            if ((uint32_t)(millis() - c.t) > (uint32_t)(millis() - slot->t)) slot = &c;
        }
        slot->station = station; slot->t = millis(); slot->used = true;
    }

    // Internet -> radio con las reglas del motor: solo a estaciones oidas por radio hace poco y cerca, cuyo remitente
    // no este en radio; siempre en formato de terceros y con limite de emision por minuto.
    static void gateToRF(const std::string& raw, const String& packet) {
        if (!Config.loramodule.txActive || !(Config.aprs_is.messagesToRF || Config.aprs_is.objectsToRF)) return;
        const AprsGate::Packet p = AprsGate::parse(raw);
        if (!p.valid) return;
        AprsGate::IsToRfConfig cfg;
        cfg.mycall      = Config.callsign.c_str();
        cfg.tocall      = APRS_TOCALL;
        cfg.path        = Config.beacon.path.c_str();
        cfg.messages    = Config.aprs_is.messagesToRF;
        cfg.objects     = Config.aprs_is.objectsToRF;
        cfg.heardMs     = (uint32_t)Config.igate.heardWindowMin * 60000UL;
        cfg.maxHops     = Config.igate.maxHops;
        const uint32_t now = millis();
        const bool isMessage = !AprsGate::messageAddressee(p).empty();
        std::string out;
        AprsGate::GateResult r = AprsGate::isToRf(p, cfg, rfHeard, now, out);
        if (r == AprsGate::GATE_NO_TYPE && !isMessage && Config.igate.courtesyPosit && Config.aprs_is.messagesToRF) {
            const char t = p.info[0];                       // posicion de quien acaba de mandar un mensaje a una estacion local
            if ((t == '!' || t == '=' || t == '/' || t == '@' || t == '`' || t == '\'') && courtesyTake(String(p.src.c_str()))) {
                cfg.objects = true;
                r = AprsGate::isToRf(p, cfg, rfHeard, now, out);
            }
        }
        if (r != AprsGate::GATE_OK) return;
        if (isMessage && (packet.indexOf(":PARM.") > 0 || packet.indexOf(":UNIT.") > 0 || packet.indexOf(":EQNS.") > 0 || packet.indexOf(":BITS.") > 0)) return;  // definiciones de telemetria
        if (p.info[0] == ';' && !STATION_Utils::checkObjectTime(packet)) return;                // el mismo objeto, no mas de una vez cada 10 min
        if (!isToRfRate.allow(now, Config.igate.txLimitPerMin)) { isStats.rateLimited++; return; }
        Utils::println("APRS-IS -> RF : " + packet);
        STATION_Utils::addToOutputPacketBuffer(String(out.c_str()));
        if (isMessage && Config.igate.courtesyPosit) courtesyAdd(String(p.src.c_str()));
        isStats.isToRf++;
        if (isMessage) isStats.messagesToRf++;
        displayToggle(true);
        lastScreenOn = now;
        Utils::updateAPRSISPacketDisplayInfo(packet); // APRS-LoRa
        displayShow(firstLine, secondLine, thirdLine, fourthLine, fifthLine, sixthLine, seventhLine, 0);
    }

    static void processServerLine(const std::string& raw);

    void processAPRSISPacket(const String& packet) {        // entrada en texto (modem A7670)
        String line = packet;
        while (line.endsWith("\r") || line.endsWith("\n")) line.remove(line.length() - 1);
        processServerLine(std::string(line.c_str()));
    }

    static void processServerLine(const std::string& raw) {
        uint32_t currentTime = millis();
        lastServerRx = currentTime;                         // cualquier linea vale como señal de vida del servidor
        if (raw.empty()) return;
        const String packet = String(raw.c_str());          // vista de texto para lo que solo mira la cabecera
        if (raw[0] == '#') {
            if (Config.digi.backupDigiMode) lastServerCheck = currentTime;
            std::string server;
            const AprsIs::LogResp lr = AprsIs::parseLogresp(raw, Config.callsign.c_str(), &server);
            if (lr == AprsIs::LOGRESP_UNVERIFIED) {
                Serial.println("\n****APRS PASSCODE NOT VALID****\n");
                displayShow(firstLine, "", "    APRS PASSCODE", "    NOT VALID !!!", "", "", "", 3000);
                passcodeRejected    = true;                 // no se reintenta: el codigo seguira siendo incorrecto
                passcodeValid       = false;
                isWasConnected      = false;
                aprsIsClient.stop();
                Config.aprs_is.active = false;
            } else if (lr == AprsIs::LOGRESP_VERIFIED) {
                passcodeValid = true;
                isServerId = server.c_str();
                Serial.println("APRS-IS: verified, server " + isServerId);
            }
            return;
        }
        if (passcodeValid) {
            {
                int doubleColonIndex = packet.indexOf("::");
                if (doubleColonIndex > 0) {     // messages for this station are always answered; messagesToRF only gates forwarding to RF
                    String Sender = packet.substring(0, packet.indexOf(">"));
                    const String& AddresseeAndMessage = packet.substring(doubleColonIndex + 2);
                    int colonIndex = AddresseeAndMessage.indexOf(":");
                    String Addressee = AddresseeAndMessage.substring(0, colonIndex);
                    Addressee.trim();
                    if (Addressee == Config.callsign) {                 // its for me!
                        String receivedMessage;
                        int curlyBraceIndex = AddresseeAndMessage.indexOf("{");
                        if (curlyBraceIndex > 0) {     // ack?
                            processAckMessage(Sender, AddresseeAndMessage);
                            receivedMessage = AddresseeAndMessage.substring(colonIndex + 1, curlyBraceIndex);
                        } else {
                            receivedMessage = AddresseeAndMessage.substring(colonIndex + 1);
                        }
                        if (QUERY_Utils::isQuery(receivedMessage)) {
                            Utils::println("Rx Query (APRS-IS)  : " + packet);
                            String queryAnswer = QUERY_Utils::process(receivedMessage, Sender, true, false);
                            //Serial.println("---> QUERY Answer : " + queryAnswer.substring(0,queryAnswer.indexOf("\n")));
                            if (!Config.display.alwaysOn && Config.display.timeout != 0) {
                                displayToggle(true);
                            }
                            lastScreenOn = currentTime;
                            if (queryAnswer != "") {                                // unknown query: no answer
                                #ifdef HAS_A7670
                                    A7670_Utils::uploadToAPRSIS(queryAnswer);
                                #else
                                    upload(queryAnswer);
                                #endif
                                SYSLOG_Utils::logAPRSISTx(queryAnswer);
                            }
                            fifthLine = "APRS-IS ----> APRS-IS";
                            sixthLine = Utils::padForDisplay(Config.callsign);
                            sixthLine += "> ";
                            sixthLine += Sender;
                            seventhLine = "QUERY = ";
                            seventhLine += receivedMessage;
                        }
                        displayShow(firstLine, secondLine, thirdLine, fourthLine, fifthLine, sixthLine, seventhLine, 0);
                    } else {
                        gateToRF(raw, packet);
                    }
                } else {
                    gateToRF(raw, packet);
                }
                if (Config.tnc.aprsBridgeActive) {
                    if (Config.tnc.enableServer) TNC_Utils::sendToClients(packet);  // Send received packet to TNC KISS
                    if (Config.tnc.enableSerial) TNC_Utils::sendToSerial(packet);   // Send received packet to Serial KISS
                }
            }
        }
    }

    void listenAPRSIS() {
        #ifdef HAS_A7670
            A7670_Utils::listenAPRSIS();
        #else
            if (!aprsIsClient.connected()) return;
            const uint32_t now = millis();
            isBackoff.tick(now);
            if (AprsIs::linkDead(now, lastServerRx)) {      // 90 s sin una sola linea: el enlace esta muerto aunque el socket siga abierto
                Serial.println("APRS-IS: no data from server, reconnecting");
                aprsIsClient.stop();                        // connect() anota el corte y espera antes de reintentar
                return;
            }
            // Lectura en bytes, sin esperas: las lineas acaban en CR LF y pueden llevar bytes que no son texto.
            // Se vacia lo que haya llegado (por bloques, hasta 4 KB o 50 ms por vuelta): con un filtro amplio y el bucle
            // parado mientras se emite por radio, leer pocas lineas por vuelta dejaba atras al servidor y este acaba
            // cortando a los clientes lentos.
            static uint8_t chunk[256];
            int budget = 4096;
            const uint32_t t0 = millis();
            while (budget > 0 && (uint32_t)(millis() - t0) < 50) {
                const int avail = aprsIsClient.available();
                if (avail <= 0) break;
                const int n = aprsIsClient.read(chunk, (size_t)(avail < (int)sizeof(chunk) ? avail : (int)sizeof(chunk)));
                if (n <= 0) break;
                budget -= n;
                for (int k = 0; k < n; k++) {
                    const char c = (char)chunk[k];
                    if (c == '\n') {
                        if (!isRxOverflow) {
                            if (!isRxLine.empty() && isRxLine[isRxLine.size() - 1] == '\r') isRxLine.erase(isRxLine.size() - 1);
                            processServerLine(isRxLine);
                        }
                        isRxLine.clear();
                        isRxOverflow = false;
                    } else if (isRxLine.size() < AprsIs::MAX_LINE + 2) {
                        isRxLine += c;
                    } else {
                        isRxOverflow = true;                // linea demasiado larga: se descarta entera
                    }
                }
            }
        #endif
    }

    void firstConnection() {                        // al arrancar se espera un poco a quedar dentro (no sin fin)
        if (!(Config.aprs_is.active && networkManager->isConnected() && !aprsIsClient.connected())) return;
        const uint32_t start = millis();
        while (!passcodeValid && !passcodeRejected && millis() - start < 15000) {
            if (aprsIsClient.connected()) {
                listenAPRSIS();
            } else {
                connect();
                if (!NetConnector::busy(NetConnector::APRS_IS) && !aprsIsClient.connected() && !isBackoff.ready(millis())) break;   // fallo: sigue el arranque
            }
            delay(10);
        }
    }

}

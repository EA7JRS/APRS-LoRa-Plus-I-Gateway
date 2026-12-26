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

#ifndef CONFIGURATION_H_
#define CONFIGURATION_H_

#include <Arduino.h>
#include <vector>
#include <FS.h>


class WiFi_AP {
public:
    String  ssid;
    String  password;
};

class WiFi_Auto_AP {
public:
    bool    enabled;            // Enable Auto AP
    String  password;
    int     timeout;
};

// APRS LoRa+ iGate: receptor GNSS de la placa (u-blox M10 / Quectel L76K), como en el tracker. Solo placas con GPS_CONFIG_CONSTELLATIONS
class GPSCONFIG {
public:
    bool    useGps;
    bool    useGalileo;
    bool    useBeidou;
    bool    useGlonass;
    bool    useQzss;
    bool    useSbas;
    bool    assistNow;
    bool    sbasDiffCorr;
    bool    sbasRanging;
    bool    sbasIntegrity;
    bool    ppsEnabled;
    bool    ppsRising;
    bool    nmeaLean;
    int     dynModel;
    int     rateMs;
    int     minElev;
    int     staticHoldCms;
    int     staticHoldDistM;
    int     ppsFreqHz;
    int     ppsLenMs;
    int     ppsCableDelayNs;
    int     ppsUserDelayNs;
};

class BEACON {
public:
    double  latitude;
    double  longitude;
    String  comment;
    int     rfCommentEveryXBeacons;
    int     interval;
    String  overlay;
    String  symbol;
    String  path;
    bool    sendViaAPRSIS;
    bool    sendViaRF;
    int     beaconFreq;
    bool    statusActive;
    String  statusPacket;
    bool    gpsActive;
    int     timeBeaconMode;             // 0 = no, 1 = cada hora en el minuto fijado, 2 = cada dia a la hora fijada (UTC)
    int     timeBeaconHour;
    int     timeBeaconMinute;
    bool    timestamp;                  // APRS LoRa+ iGate: baliza horaria (posicion con la hora UTC del GPS o de NTP)
    int     ambiguityLevel;
    // Extension de datos APRS PHG / PHGR / DFS (estacion fija). Fuentes: aprs.org/phg.html, newN/probes.txt, APRS101. (EA7JRS)
    int     phgMode;                    // 0 apagada, 1 PHG, 2 PHGR (PHG + ritmo), 3 DFS (Omni-DF)
    int     phgPowerW;                  // PHG: potencia del transmisor (W); dígito = round(sqrt(W))
    int     phgHeightFt;                // PHG/DFS: altura de antena sobre el terreno medio (pies); dígito = round(log2(ft/10))
    int     phgGainDbi;                 // PHG/DFS: ganancia de antena (dBi, 0-9)
    int     phgDir;                     // PHG/DFS: directividad (0 omnidireccional, 1-8 = 45° × n hacia el máximo)
    int     dfsStrength;                // DFS: fuerza de la señal recibida (0-9, puntos S)
};

class APRS_IS {
public:
    bool    active;
    String  passcode;
    String  server;
    bool    serverAuto;     // APRS LoRa+ iGate: direccion regional de aprs2.net segun la posicion de la estacion
    int     port;
    String  filter;
    bool    messagesToRF;
    bool    objectsToRF;
    bool    is2Metadata;
};

class IGATE {                   // APRS LoRa+ iGate: reglas de Internet a radio (lib/aprs_gate)
public:
    int     heardWindowMin;     // el destinatario se oyo por radio en los ultimos N minutos
    int     maxHops;            // ...a estos saltos como mucho (0 = solo en directo)
    int     txLimitPerMin;      // paquetes de Internet a radio por minuto (0 = sin limite)
    bool    courtesyPosit;      // tras un mensaje, la siguiente posicion del remitente
    bool    gateFsk;            // subir a APRS-IS lo recibido en APRS FSK (G3RUH 9600 / 4800)
    bool    gateAis;            // subir a APRS-IS lo recibido en el perfil AIS LoRa / MAPRS
    bool    gateCw;             // subir a APRS-IS las balizas CW con locator, como objetos
};

class CWRXCONFIG {              // APRS LoRa+ iGate: escucha de balizas CW con locator (solo radios SX1262 / SX1268)
public:
    long    freq;               // Hz
    int     wpm;                // velocidad de partida; el decodificador se adapta a la que oye
};

class UPDATECONFIG {            // APRS LoRa+ iGate: avisos y actualizacion automatica del firmware
public:
    bool    notify;             // el equipo mira si hay version nueva (cada 6 h)
    bool    automatic;          // la instala el solo dentro de la franja horaria
    int     windowFrom;         // hora local del equipo (NTP), 0..23
    int     windowTo;
};

class RXMODES {                 // APRS LoRa+ iGate: modos de recepcion (lib/aprs_gate/rx_modes.h). Indices = RxModes::Id
public:
    String  mainMode;           // "lora1", "lora2", "fsk", "ais"
    bool    on[6];
    int     dwellSec[6];
    bool    returnMain;
};

class FSKCONFIG {               // APRS LoRa+ iGate: APRS FSK (AX.25 sobre G3RUH, 9600 o 4800 bd), solo radios SX1262 / SX1268
public:
    long    freq;               // Hz
    int     bitRate;            // bd
    int     deviation;          // Hz
    long    rxBw;               // Hz (la radio usa el ancho valido mas cercano)
    bool    fx25;               // emitir con FX.25 (correccion de errores; quien no lo conoce sigue leyendo la trama AX.25)
    bool    il2p;               // emitir en IL2P (solo lo leen estaciones IL2P)
};

class SATCONFIG {               // APRS LoRa+ iGate: recepcion de digipeaters de satelite en 70 cm (placas con HAS_SAT_RX)
public:
    bool    active;
    int     minElevation;       // grados sobre el horizonte para ponerse a escuchar
    String  follow;             // otros satelites a escuchar ademas de los que anuncian digipeater (nombres, por comas)
    String  ignore;             // satelites que no se escuchan
    bool    gate;               // subir a APRS-IS lo recibido
};

class WSJTXCONFIG {             // APRS LoRa+ iGate: escucha por UDP de lo que decodifica un WSJT-X de la red
public:
    bool    active;
    int     port;               // 2237 de serie
    String  group;              // direccion multicast (opcional), para compartir WSJT-X con otro programa
    String  calls;              // indicativos de los trackers, separados por comas (el de la estacion va siempre)
};

class PSKREPORTER {             // APRS LoRa+ iGate: pasarela de las balizas CW recibidas a PSK Reporter
public:
    bool    active;
    String  antenna;            // descripcion libre de la antena (opcional)
};

class DIGI {
public:
    int     mode;           // 0 = off | 1 = fill-in (WIDE1-1) | 2 = WIDEn-N | 3 = only own callsign in path
    int     ecoMode;        // 0 = Not Active | 1 = Ultra EcoMode | 2 = Not Active (WiFi OFF, Serial ON)
    bool    backupDigiMode;
    // APRS LoRa+ iGate (EA7JRS): reglas del digipeater (lib/aprs_gate)
    int     maxHops;        // WIDEn-N: n y N maximos aceptados (1..3)
    String  aliases;        // alias separados por comas
    bool    directOnly;     // relleno solo de lo oido en directo
    int     dupeSec;        // ventana de duplicados
    int     viscousSec;     // retardo viscoso (0 = apagado)
    int     ratePerMin;     // repeticiones por minuto (0 = sin limite)
    int     srcRatePerMin;  // por estacion y minuto (0 = sin limite)
    bool    trapExcess;     // cortar rutas abusivas
};

class LoraModule {
public:
    bool    rxActive;
    long    rxFreq;
    int     rxSpreadingFactor;
    int     rxCodingRate4;
    long    rxSignalBandwidth;
    bool    txActive;
    long    txFreq;
    int     txSpreadingFactor;
    int     txCodingRate4;
    long    txSignalBandwidth;
    int     power;
    bool    cadActive;
    double  freqCorrPpm;                // APRS LoRa+ iGate: correccion del oscilador en ppm (-50..50), en RX y TX, como en el tracker
    int     cadFskRssi;                 // umbral de canal ocupado en FSK (dBm)
    int     iaruRegion;                 // region IARU: 1, 2 o 3; 0 = automatica, la de la posicion de la estacion (IARU_Plan::regionAt)
};

class Display {
public:
    bool    alwaysOn;
    int     timeout;
    bool    turn180;
};

class BATTERY {
public:
    bool    sendInternalVoltage;
    bool    monitorInternalVoltage;
    float   internalSleepVoltage;
    bool    sendExternalVoltage;
    int     externalVoltagePin;
    bool    monitorExternalVoltage;
    float   externalSleepVoltage;
    bool    useExternalI2CSensor;
    float   voltageDividerR1;
    float   voltageDividerR2;
    bool    sendVoltageAsTelemetry;
};

class WXSENSOR {
public:
    bool    active;
    int     heightCorrection;
    float   temperatureCorrection;
};

class SYSLOG {
public:
    bool    active;
    String  server;
    int     port;
    bool    logBeaconOverTCPIP;
};

class TNC {
public:
    bool    enableServer;
    bool    enableSerial;
    bool    acceptOwn;
    bool    aprsBridgeActive;
    bool    kissProtocol;    // true = KISS, false = TNC2 -- applies to both Serial and TCP server
};

class OTA {
public:
    String  username;
    String  password;
};

class VALIDATION {              // APRS LoRa+ iGate: indicativo validado con DMR ID / CCS7 desde la WebUI
public:
    String      callsign;       // indicativo que se valido
    uint32_t    dmrId;          // su identificador (0 = sin validar)
};

class WEBADMIN {
public:
    bool    active;
    String  username;
    String  password;
};

class NTP {
public:
    String  server;
    float   gmtCorrection;
};

class REMOTE_MANAGEMENT {
public:
    String  managers;
    bool    rfOnly;
};

class MQTT {
public:
    bool    active;
    String  server;
    String  topic;
    String  username;
    String  password;
    int     port;
    bool    beaconOverMqtt;
    bool    emergency;      // APRS LoRa+ iGate: publicar las emergencias Mic-E en <tema>/emergency
};

class NETWORK {                     // IP configuration (Ethernet boards)
public:
    bool    dhcp;                   // true = DHCP, false = static IP below
    String  ip;
    String  gateway;
    String  subnet;
    String  dns;                    // one or more servers, space/comma-separated
};

class Configuration {
public:
    String                  callsign;
    String                  tacticalCallsign;
    int                     rememberStationTime;
    bool                    rebootMode;
    int                     rebootModeTime;
    int                     startupDelay;
    String                  personalNote;
    String                  blacklist;
    std::vector<WiFi_AP>    wifiAPs;
    WiFi_Auto_AP            wifiAutoAP;
    BEACON                  beacon;
    APRS_IS                 aprs_is;
    DIGI                    digi;
    PSKREPORTER             pskReporter;
    WSJTXCONFIG             wsjtx;
    SATCONFIG               sat;
    VALIDATION              validation;
    GPSCONFIG               gps;
    IGATE                   igate;
    RXMODES                 rxModes;
    UPDATECONFIG            update;
    FSKCONFIG               fsk;
    CWRXCONFIG              cwRx;
    LoraModule              loramodule;
    Display                 display;
    BATTERY                 battery;
    WXSENSOR                wxsensor;
    SYSLOG                  syslog;
    TNC                     tnc;
    OTA                     ota;
    WEBADMIN                webadmin;
    NTP                     ntp;
    REMOTE_MANAGEMENT       remoteManagement;
    MQTT                    mqtt;
    NETWORK                 network;

    void setup();
    void setDefaultValues();
    bool writeFile();

private:
    bool readFile();
    String _filePath;
};

#endif

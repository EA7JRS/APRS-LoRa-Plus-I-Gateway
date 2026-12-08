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
#include <RadioLib.h>
#include <string>
#include <math.h>
#include "radiolib_compat.h"

// Voltaje del TCXO de la placa (0 V = cristal); en RadioLib 8.0 se aplica antes de begin()
#if defined(RADIO_HAS_XTAL)
    #define BOARD_TCXO_V 0.0f
#elif defined(HAS_TCXO)
    #define BOARD_TCXO_V 1.8f
#else
    #define BOARD_TCXO_V 0.0f
#endif
#include "configuration.h"
#include "lora_utils.h"
#include "iaru_plan.h"
#include "freq_corr.h"
#include "rx_modes.h"
#include "ax25_g3ruh.h"
#include "cw_morse.h"
#include "cw_spot.h"
#include "psk_reporter.h"
#include "network_manager.h"
#include "aprs_is_utils.h"
#include "station_utils.h"
#include "board_pinout.h"
#include "syslog_utils.h"
#include "map_utils.h"
#include "ntp_utils.h"
#include "display.h"
#include "utils.h"
#include "thermal_utils.h"
#include "aprs_tocall.h"


extern Configuration    Config;
extern NetManager   *networkManager;
extern bool             packetIsBeacon;
extern bool             passcodeValid;
extern bool             backupDigiMode;

extern std::vector<ReceivedPacket> receivedPackets;

bool operationDone      = true;
bool transmitFlag       = true;

#define DIFS_SLOTS      2       // Number of secuential CAD slots to consider a free channel to Tx
int  backoffMax         = 4;    // Max Backoff value (number of CAD slots to wait before Tx)
#define CAD_MAX_WAIT_MS 10000   // Max total time waiting for a free channel, then the packet is dropped
unsigned long cadStartTime = 0;

#ifdef HAS_SX1262
    SX1262 radio = new Module(RADIO_CS_PIN, RADIO_DIO1_PIN, RADIO_RST_PIN, RADIO_BUSY_PIN);
#endif
#ifdef HAS_SX1268
    #if defined(LIGHTGATEWAY_1_0) || defined(LIGHTGATEWAY_PLUS_1_0)
        SPIClass loraSPI(FSPI);
        SX1268 radio = new Module(RADIO_CS_PIN, RADIO_DIO1_PIN, RADIO_RST_PIN, RADIO_BUSY_PIN, loraSPI);
    #else
        SX1268 radio = new Module(RADIO_CS_PIN, RADIO_DIO1_PIN, RADIO_RST_PIN, RADIO_BUSY_PIN);
    #endif
#endif
#ifdef HAS_SX1278
    SX1278 radio = new Module(RADIO_CS_PIN, RADIO_BUSY_PIN, RADIO_RST_PIN);
#endif
#ifdef HAS_SX1276
    SX1276 radio = new Module(RADIO_CS_PIN, RADIO_BUSY_PIN, RADIO_RST_PIN);
#endif
#if defined(HAS_LLCC68)         //LLCC68 supports spreading factor only in range of 5-11!
    LLCC68 radio = new Module(RADIO_CS_PIN, RADIO_DIO1_PIN, RADIO_RST_PIN, RADIO_BUSY_PIN);
#endif

int rssi, freqError;
float snr;
APRSPacket lastAprsPacket;
std::string lastRawFrame;                   // ultima trama LoRa recibida, sin los 3 bytes de cabecera y sin modificar

#if defined(HAS_SX1278) || defined(HAS_SX1276)
    #define CHIP_MIN_POWER  2       // PA_BOOST (below 2 RadioLib switches to RFO, not wired on most modules)
    #define CHIP_MAX_POWER  20
#else                               // SX1262 / SX1268 / LLCC68
    #define CHIP_MIN_POWER  -9
    #define CHIP_MAX_POWER  22
#endif

// APRS FSK 9600: el chip mueve bits en bloques de longitud fija y el G3RUH, el NRZI, el HDLC y el CRC se hacen por
// software. Solo SX1262 / SX1268: el SX127x no pasa de 64 bytes por bloque en FSK (una trama APRS no cabe) y el LLCC68
// es solo LoRa.
#if defined(HAS_SX1262) || defined(HAS_SX1268)
    #define RADIO_HAS_FSK   1
#else
    #define RADIO_HAS_FSK   0
#endif

#ifndef RADIO_MAX_POWER             // optional per board in board_pinout.h (e.g. 1W PA modules)
    #define RADIO_MAX_POWER CHIP_MAX_POWER
#endif


namespace LoRa_Utils {

    static String sanitizeForWeb(const String& s) {     // replaces non-printable ASCII with '.' for WebUI display
        String out = s;
        for (int i = 0; i < (int)out.length(); i++) {
            uint8_t c = (uint8_t)out[i];
            if (c < 32 || c == 127) out.setCharAt(i, '.');
        }
        return out;
    }

    static SemaphoreHandle_t    fskWake = nullptr;      // la interrupcion de la radio despierta a la tarea que lee los bloques FSK

    void setFlag(void) {
        operationDone = true;
        if (fskWake != nullptr) {
            BaseType_t woken = pdFALSE;
            xSemaphoreGiveFromISR(fskWake, &woken);
            if (woken == pdTRUE) portYIELD_FROM_ISR();
        }
    }

    int validPower(int requested) {
        const int maxPower = (RADIO_MAX_POWER < CHIP_MAX_POWER) ? RADIO_MAX_POWER : CHIP_MAX_POWER;
        int power = constrain(requested, CHIP_MIN_POWER, maxPower);
        #if defined(HAS_SX1278) || defined(HAS_SX1276)
            if (power > 17 && power < 20) power = 17;   // SX127x PA_BOOST: only 2-17 or 20
        #endif
        return power;
    }

    // ---- Modos de recepcion (lib/aprs_gate/rx_modes.h): una radio, un formato y una frecuencia a la vez -------------------
    // cw: FSK estrecho para escuchar telegrafia. baud / devHz / rxBwHz: FSK con parametros propios (satelites); 0 = los de la WebUI
    struct Rf { bool fsk; long freqHz; int sf; int cr4; long bwHz; bool cw = false; int baud = 0; long devHz = 0; long rxBwHz = 0; };
    static constexpr int SAT_MODE = RxModes::COUNT;                 // "modo" de lo recibido de un satelite: no es del plan de escaneo

    static RxModes::Plan        plan;
    static RxModes::Scheduler   scheduler;
    static int                  curMode       = RxModes::LORA1;     // modo que se esta escuchando
    static bool                 fskMode       = false;              // modem cargado en el chip (false = LoRa)
    static bool                 modemStarted  = false;
    static uint32_t             dwellStartMs  = 0;
    static uint32_t             fmtCount[5]   = { 0, 0, 0, 0, 0 };  // aceptados: LoRa, FSK, AIS, balizas CW y satelite
    static bool                 cwModem       = false;              // el modem cargado es el FSK estrecho de la escucha CW
    static int                  fskBaudNow    = 9600;               // velocidad del modem FSK cargado
    static bool                 satOn         = false;              // la radio esta con un satelite (sat_gate.cpp): el escaneo espera
    static Rf                   satRf         = { true, 0, 0, 0, 0 };
    static int                  lastRxMode    = RxModes::LORA1;     // modo en el que llego el ultimo paquete

    uint32_t supportedModes() {
        uint32_t m = (1u << RxModes::LORA1) | (1u << RxModes::LORA2) | (1u << RxModes::AIS);
        if (RADIO_HAS_FSK) m |= (1u << RxModes::FSK) | (1u << RxModes::CW);
        return m;
    }

    static void loadPlan() {
        plan.returnMain = Config.rxModes.returnMain;
        plan.mainId     = RxModes::idOf(Config.rxModes.mainMode.c_str());
        for (int i = 0; i < RxModes::COUNT; i++) { plan.on[i] = Config.rxModes.on[i]; plan.dwellSec[i] = Config.rxModes.dwellSec[i]; }
        if (Config.digi.ecoMode == 1) {                 // ahorro maximo: la radio despierta al equipo, solo APRS LoRa fijo
            for (int i = 0; i < RxModes::COUNT; i++) plan.on[i] = (i == RxModes::LORA1);
        }
        RxModes::normalize(plan, supportedModes());
        scheduler.start(plan);
        curMode = scheduler.current();
    }

    static RxModes::Lora mainLora(bool tx) {
        if (tx) return { Config.loramodule.txFreq, Config.loramodule.txSpreadingFactor, Config.loramodule.txCodingRate4, Config.loramodule.txSignalBandwidth };
        return { Config.loramodule.rxFreq, Config.loramodule.rxSpreadingFactor, Config.loramodule.rxCodingRate4, Config.loramodule.rxSignalBandwidth };
    }

    static Rf rxRf(int mode) {
        if (mode == RxModes::FSK) return { true, Config.fsk.freq, 0, 0, 0 };
        if (mode == RxModes::CW)  { Rf r = { true, Config.cwRx.freq, 0, 0, 0 }; r.cw = true; return r; }
        const RxModes::Lora l = RxModes::loraOf(mode, mainLora(false));
        return { false, l.freqHz, l.sf, l.cr4, l.bwHz };
    }

    // Se emite siempre en el modo principal. En APRS LoRa, con el perfil de transmision de la WebUI (frecuencia cruzada)
    static Rf txRf(bool onRxFreq) {
        if (plan.mainId == RxModes::LORA1 && !onRxFreq) {
            const RxModes::Lora l = mainLora(true);
            return { false, l.freqHz, l.sf, l.cr4, l.bwHz };
        }
        return rxRf(plan.mainId);
    }

    static bool sameRf(const Rf& a, const Rf& b) {
        return a.fsk == b.fsk && a.cw == b.cw && a.freqHz == b.freqHz && a.baud == b.baud && (a.fsk || (a.sf == b.sf && a.cr4 == b.cr4 && a.bwHz == b.bwHz));
    }

    static Rf listenRf() { return satOn ? satRf : rxRf(curMode); }  // lo que la radio escucha ahora

    // begin() y beginFSK() reinician el chip: hay que volver a poner lo que depende de la placa
    static void applyBoardRadioSettings() {
        int power = validPower(Config.loramodule.power);
        int state = radio.setOutputPower(power);
        if (state != RADIOLIB_ERR_NONE) Utils::println("LoRa setOutputPower failed! State: " + String(state));     // log and keep going
        #if defined(HAS_SX1278) || defined(HAS_SX1276)
            radio.setCurrentLimit(120); // OCP ceiling for SX127x: ~120mA needed at +20dBm (not a fixed consumption)
        #else                           // SX1262 / SX1268 / LLCC68 (also 1W Ebyte E22 / E220 modules)
            radio.setCurrentLimit(140);
        #endif
        #if defined(HAS_SX1262) || defined(HAS_SX1268) || defined(HAS_LLCC68)
            radio.setRxBoostedGainMode(true);
        #endif
        #if defined(HAS_TCXO) && !defined(HAS_1W_LORA) && !defined(HELTEC_WIRELESS_TRACKER_V2)
            radio.setDio2AsRfSwitch();      // en la Wireless Tracker V2 el conmutador es el FEM por GPIO, no DIO2
        #endif
        #if defined(TTGO_T_BEAM_1W)
            radio.setDio2AsRfSwitch(true);                          // DIO2 drives the 1W PA
            radio.setPaRampTime(RADIOLIB_SX126X_PA_RAMP_800U);      // PA needs >800us to settle (default 200us)
        #endif
    }

    #if RADIO_HAS_FSK
    #define G3RUH_RX_LEN        255         // bytes por bloque de recepcion (212 ms a 9600 bd)
    #define G3RUH_LEAD_FLAGS    60          // banderas 0x7E antes de la trama (50 ms a 9600 bd); se reducen si no cabe en un bloque
    #define FSK_QUEUE_SIZE      4

    // La radio solo la toca quien tiene este cerrojo: loop() o una de las dos tareas de recepcion (bloques FSK, nivel CW)
    static SemaphoreHandle_t    radioLock   = nullptr;

    // ---- APRS FSK 9600: los bloques los lee una tarea despertada por la interrupcion de la radio, no loop(). En recepcion
    // continua el chip empieza el bloque siguiente el solo, sobre el mismo buffer: hay que leer el anterior en menos de lo
    // que tarda en llegar un byte (0,8 ms a 9600 bd), y loop() no lo garantiza. Si el chip no rearmase (se nota porque
    // dejan de llegar bloques), la tarea pasa a rearmar ella tras cada bloque, que sigue siendo mas rapido que desde loop().
    struct FskFrame { char tnc2[AX25G3::MAX_FRAME + 120]; int rssi; };
    static AX25G3::Decoder      fskDecoder;
    static QueueHandle_t        fskFrames   = nullptr;
    static volatile bool        fskRun      = false;
    static volatile bool        fskRearm    = false;        // false = se confia en la recepcion continua del chip
    static volatile uint32_t    fskLastBlockMs = 0;
    static volatile int         fskBlockRssi = 0;

    static void fskOnFrame(const uint8_t* frame, size_t len, void*) {
        static FskFrame f;                                  // solo lo usa la tarea
        if (AX25G3::frameToTnc2(frame, len, f.tnc2, sizeof(f.tnc2)) == 0) return;
        f.rssi = fskBlockRssi;
        xQueueSend(fskFrames, &f, 0);
    }

    static void fskTask(void*) {
        static uint8_t block[256];
        for (;;) {
            if (xSemaphoreTake(fskWake, pdMS_TO_TICKS(100)) != pdTRUE || !fskRun) continue;
            size_t n = 0;
            if (xSemaphoreTake(radioLock, pdMS_TO_TICKS(50)) != pdTRUE) continue;
            if (fskRun) {
                n = radio.getPacketLength();
                if (n == 0 || n > sizeof(block)) n = G3RUH_RX_LEN;
                if (radio.readData(block, n) != RADIOLIB_ERR_NONE) n = 0;
                else fskBlockRssi = (int)radio.getRSSI();
                if (fskRearm) { radio.fixedPacketLengthMode(G3RUH_RX_LEN); radio.startReceive(); }
                fskLastBlockMs = millis();
                // dentro del cerrojo: loop() reinicia el decodificador al cambiar de modo o tras emitir, y no puede pillarlo a medias
                if (n > 0) fskDecoder.feed(block, n, fskOnFrame, nullptr);
            }
            xSemaphoreGive(radioLock);
        }
    }
    #endif

    // ---- Balizas CW con locator: el chip en FSK estrecho (4,8 kHz) y el nivel de senal instantaneo cada 4 ms. La
    // manipulacion sale de ese nivel (CWMorse::Envelope) y de ahi las letras. El muestreo va en una tarea aparte porque
    // loop() no garantiza el ritmo; la radio solo la toca quien tiene el cerrojo.
    #if RADIO_HAS_FSK
    static QueueHandle_t        cwChars     = nullptr;
    static volatile bool        cwRun       = false;
    static volatile float       cwLevel     = -150.0f, cwSnr = 0.0f;
    static volatile uint8_t     cwWpm       = 0;
    static String               cwText;
    static CwSpot::Dedupe       cwSeen;

    static void cwTask(void*) {
        CWMorse::Envelope env;
        CWMorse::Decoder  dec;
        bool running = false, keyed = false;
        for (;;) {
            if (!cwRun) { running = false; vTaskDelay(pdMS_TO_TICKS(20)); continue; }
            if (!running) {                                     // empieza una escucha: todo de cero
                env.begin();
                dec.begin((uint8_t)constrain(Config.cwRx.wpm, (int)CWMorse::WPM_MIN, (int)CWMorse::WPM_MAX), true);
                keyed = false;
                running = true;
            }
            float level = -150.0f;
            bool got = false;
            if (xSemaphoreTake(radioLock, pdMS_TO_TICKS(2)) == pdTRUE) {
                if (cwRun) { level = radio.getRSSI(false); got = true; }
                xSemaphoreGive(radioLock);
            }
            if (got) {
                const uint32_t now = millis();
                const bool k = env.update(level);
                if (k != keyed) { keyed = k; if (k) dec.keyDown(now); else dec.keyUp(now); }
                const char c = dec.tick(now);
                if (c) xQueueSend(cwChars, &c, 0);
                cwLevel = env.level();
                cwSnr   = env.valid() ? env.peak() - env.noise() : 0.0f;
                cwWpm   = dec.wpm();
            }
            vTaskDelay(pdMS_TO_TICKS(4));
        }
    }

    static void cwStart() {
        if (radioLock == nullptr) radioLock = xSemaphoreCreateMutex();
        if (cwChars == nullptr) {
            cwChars = xQueueCreate(64, sizeof(char));
            xTaskCreate(cwTask, "cwrx", 4096, nullptr, 3, nullptr);
        }
        cwText = "";
        xQueueReset(cwChars);
        cwRun = true;
    }

    static void fskStart() {
        if (radioLock == nullptr) radioLock = xSemaphoreCreateMutex();
        if (fskFrames == nullptr) {
            fskFrames = xQueueCreate(FSK_QUEUE_SIZE, sizeof(FskFrame));
            fskWake   = xSemaphoreCreateBinary();
            xTaskCreate(fskTask, "fskrx", 8192, nullptr, 4, nullptr);
        }
        xSemaphoreTake(fskWake, 0);                             // sin avisos atrasados de antes
        fskLastBlockMs = millis();
        fskRun = true;
    }

    // Tras esto ninguna de las dos tareas toca la radio (lo que llaman cwStop() las rutas de emision y de cambio de modo)
    static void cwStop() {
        if ((!cwRun && !fskRun) || radioLock == nullptr) return;
        cwRun  = false;
        fskRun = false;
        xSemaphoreTake(radioLock, portMAX_DELAY);
        xSemaphoreGive(radioLock);
    }

    // Letras decodificadas -> texto -> baliza con indicativo y locator -> lista de la WebUI, mapa, PSK Reporter y APRS-IS
    static void cwPoll() {
        char c;
        bool word = false;
        while (xQueueReceive(cwChars, &c, 0) == pdTRUE) {
            cwText += c;
            if (c == ' ') word = true;
        }
        if (cwText.length() > 160) cwText = cwText.substring(cwText.length() - 120);
        if (!word) return;
        CwSpot::Spot spot;
        if (!CwSpot::find(cwText.c_str(), spot)) return;
        cwText = "";                                            // lo ya anunciado no se vuelve a leer
        if (!cwSeen.accept(spot.call, millis())) return;
        const int level = (int)lroundf(cwLevel), snrDb = (int)lroundf(cwSnr), wpm = cwWpm;
        int hh = 0, mm = 0, ss = 0;
        const bool timed = Utils::utcNow(hh, mm, ss);
        const String object = String(CwSpot::object(spot, hh, mm, ss, Config.cwRx.freq, level, wpm).c_str());
        const String line   = Config.callsign + ">" APRS_TOCALL ":" + object;
        Utils::println("<--- CW beacon       : " + String(spot.call.c_str()) + " " + String(spot.locator.c_str()) + " (" + String(level) + " dBm, SNR " + String(snrDb) + " dB, " + String(wpm) + " wpm)");
        fmtCount[3]++;
        if (Config.digi.ecoMode == 0) {
            if (receivedPackets.size() >= 10) receivedPackets.erase(receivedPackets.begin());
            ReceivedPacket r;
            r.rxDate    = NTP_Utils::getFormatedDate();
            r.rxTime    = NTP_Utils::getFormatedTime();
            r.packet    = sanitizeForWeb(line);
            r.RSSI      = level;
            r.freqError = 0;
            r.SNR       = snrDb;
            r.format    = "cw";
            receivedPackets.push_back(r);
            MAP_Utils::upsert(String("CW-") + spot.call.c_str(), spot.lat, spot.lon, "", "/m", level, snrDb);
        }
        PSK_Reporter::addSpot(String(spot.call.c_str()), String(spot.locator.c_str()), (uint32_t)Config.cwRx.freq, snrDb, "CW");
        if (timed && Config.igate.gateCw && Config.aprs_is.active && passcodeValid && !backupDigiMode) {
            APRS_IS_Utils::upload(Config.callsign + ">" APRS_TOCALL ",TCPIP*:" + object);     // objeto propio de la estacion: no viene de un paquete de radio
        }
    }
    #endif

    static void startRx() {
        #if RADIO_HAS_FSK
        cwStop();
        if (cwModem) { radio.startReceive(); cwStart(); return; }
        if (fskMode) { radio.fixedPacketLengthMode(G3RUH_RX_LEN); radio.startReceive(); fskStart(); return; }
        #endif
        radio.startReceive();
    }

    // Carga un perfil en el chip. Si cambia el modem (LoRa <-> FSK) o es el arranque, lo reinicia entero
    static int applyRf(const Rf& rf, bool force = false) {
        const float mhz = (float)rf.freqHz / 1000000.0f;
        int state = RADIOLIB_ERR_NONE;
        #if RADIO_HAS_FSK
        cwStop();                                                   // desde aqui la radio es de quien llama
        if (rf.cw) {
            state = RLCompat::beginFsk(radio, mhz, 4.8f, 2.4f, 4.8f, 10, 16, BOARD_TCXO_V);    // FSK estrecho: solo interesa el nivel de senal
            if (state != RADIOLIB_ERR_NONE) return state;
            applyBoardRadioSettings();
            radio.setFrequency(correctedHz(rf.freqHz));
            fskMode      = true;
            cwModem      = true;
            modemStarted = true;
            return state;
        }
        #endif
        if (rf.fsk) {
            #if RADIO_HAS_FSK
            const int  baud  = rf.baud   ? rf.baud   : Config.fsk.bitRate;
            const long devHz = rf.devHz  ? rf.devHz  : Config.fsk.deviation;
            const long bwHz  = rf.rxBwHz ? rf.rxBwHz : Config.fsk.rxBw;
            static long loadedDev = 0, loadedBw = 0;
            if (force || !modemStarted || !fskMode || cwModem || baud != fskBaudNow || devHz != loadedDev || bwHz != loadedBw) {
                state = RLCompat::beginFsk(radio, mhz, baud / 1000.0f, devHz / 1000.0f, bwHz / 1000.0f, 10, 16, BOARD_TCXO_V);
                if (state != RADIOLIB_ERR_NONE) return state;
                uint8_t noSync[1] = { 0 };
                radio.setSyncWord(noSync, 0);                       // sin sincronismo ni preambulo: todos los bits van al decodificador
                radio.setPreambleLength(0);
                radio.setCRC(0);
                radio.setWhitening(false);
                radio.setDataShaping(RADIOLIB_SHAPING_0_5);         // GFSK BT 0,5, como G3RUH
                applyBoardRadioSettings();
                fskMode      = true;
                cwModem      = false;
                modemStarted = true;
                fskBaudNow   = baud; loadedDev = devHz; loadedBw = bwHz;
            }
            radio.setFrequency(correctedHz(rf.freqHz));             // begin() recibe MHz en coma flotante: se fija en Hz ya corregida
            fskDecoder.reset();
            if (fskFrames != nullptr) xQueueReset(fskFrames);
            #else
            state = RADIOLIB_ERR_UNSUPPORTED;
            #endif
            return state;
        }
        if (force || !modemStarted || fskMode) {
            // RadioLib 8.0: begin() con struct de configuracion; la tension del TCXO va en su campo (0 V = cristal)
            state = RLCompat::beginLoRaDefault(radio, mhz, BOARD_TCXO_V);
            if (state != RADIOLIB_ERR_NONE) return state;
            radio.setCRC(true);
            applyBoardRadioSettings();
            fskMode      = false;
            cwModem      = false;
            modemStarted = true;
        }
        radio.setFrequency(correctedHz(rf.freqHz));
        radio.setSpreadingFactor(rf.sf);
        radio.setCodingRate(rf.cr4);
        radio.setBandwidth((uint32_t)rf.bwHz);
        return state;
    }

    int         currentMode()    { return curMode; }
    int         mainMode()       { return plan.mainId; }
    int         scanCount()      { return RxModes::activeCount(plan); }
    uint32_t    formatCount(int f) { return (f >= 0 && f < 5) ? fmtCount[f] : 0; }
    bool        lastRxOnMain()   { return lastRxMode == plan.mainId; }
    bool        lastRxGated() {                                     // lo recibido en ese modo se sube a APRS-IS
        if (lastRxMode == RxModes::FSK) return Config.igate.gateFsk;
        if (lastRxMode == RxModes::AIS) return Config.igate.gateAis;
        if (lastRxMode == SAT_MODE)     return Config.sat.gate;
        return true;
    }

    // Escaneo: cumplido el tiempo del modo actual, la radio pasa al siguiente. Lo que llegue por los demas mientras tanto se pierde
    static void scanTick() {
        if (satOn) return;                                          // durante un paso de satelite la radio no se mueve
        const uint32_t dwell = scheduler.dwellMs();
        if (dwell == 0 || millis() - dwellStartMs < dwell) return;
        if (operationDone && !transmitFlag) return;                 // hay un paquete recibido sin leer: primero se lee
        const int next = scheduler.advance();
        dwellStartMs = millis();
        if (next == curMode) return;
        #if RADIO_HAS_FSK
        cwStop();
        #endif
        radio.standby();
        const int state = applyRf(rxRf(next));
        if (state != RADIOLIB_ERR_NONE) {
            Utils::println("Receive mode " + String(RxModes::name(next)) + " failed! State: " + String(state));
            applyRf(rxRf(curMode), true);                           // se queda en el que estaba
        } else {
            curMode = next;
        }
        operationDone = false;
        transmitFlag  = false;
        startRx();
    }

    void setup() {
        #ifdef RADIO_VCC_PIN        // LoRa module power switch (QRP Labs LightGateway, T-Beam 1W)
            pinMode(RADIO_VCC_PIN, OUTPUT);
            digitalWrite(RADIO_VCC_PIN, HIGH);
        #endif
        #if defined (LIGHTGATEWAY_1_0) || defined(LIGHTGATEWAY_PLUS_1_0)
            loraSPI.begin(RADIO_SCLK_PIN, RADIO_MISO_PIN, RADIO_MOSI_PIN, RADIO_CS_PIN);
        #else
            SPI.begin(RADIO_SCLK_PIN, RADIO_MISO_PIN, RADIO_MOSI_PIN);
        #endif
        #ifdef RADIO_ANT_SW_PIN     // RAK3312 antenna switch needs power
            pinMode(RADIO_ANT_SW_PIN, OUTPUT);
            digitalWrite(RADIO_ANT_SW_PIN, RADIO_ANT_SW_ON_STATE);
        #endif
        #if (defined(RADIO_RXEN) && defined(RADIO_TXEN))    // before begin() so RF switch is driven from start (Ebyte E22/E32 1W, QRP Labs LightGateway)
            radio.setRfSwitchPins(RADIO_RXEN, RADIO_TXEN);
        #elif defined(RADIO_RXEN)                           // T-Beam 1W: RXEN = LNA only, DIO2 drives the PA
            radio.setRfSwitchPins(RADIO_RXEN, RADIOLIB_NC);
        #endif
        #if defined(HELTEC_WIRELESS_TRACKER_V2)
            // Front-end KCT8103L (U10): habilitar el chip (CSD) y fijar el camino de RX con LNA (CPS); CTX conmuta
            // TX/RX via RadioLib. Polaridades best-effort (hoja de datos del KCT8103L no publica): confirmar en banco.
            // Si hay RX pero NO TX -> CTX invertido: usar setRfSwitchPins(RADIO_FEM_CTX, RADIOLIB_NC). Si no hay ni RX
            // ni TX -> revisar la polaridad de CSD/CPS (CSD a LOW o CPS a HIGH) o el pin de CTX (GPIO5 sin confirmar).
            pinMode(RADIO_FEM_CSD, OUTPUT); digitalWrite(RADIO_FEM_CSD, HIGH);
            pinMode(RADIO_FEM_CPS, OUTPUT); digitalWrite(RADIO_FEM_CPS, LOW);
            radio.setRfSwitchPins(RADIOLIB_NC, RADIO_FEM_CTX);
        #endif
        loadPlan();
        int state = applyRf(rxRf(curMode), true);
        if (state != RADIOLIB_ERR_NONE && curMode != RxModes::LORA1) {
            Utils::println("Receive mode " + String(RxModes::name(curMode)) + " failed (state " + String(state) + "): falling back to APRS LoRa");
            plan = RxModes::defaults();
            scheduler.start(plan);
            curMode = scheduler.current();
            state = applyRf(rxRf(curMode), true);
        }
        if (state != RADIOLIB_ERR_NONE) {
            Utils::println("Starting LoRa failed! State: " + String(state));
            while (true);
        }
        #if defined(HAS_SX1262) || defined(HAS_SX1268) || defined(HAS_LLCC68)
            radio.setDio1Action(setFlag);
        #endif
        #if defined(HAS_SX1278) || defined(HAS_SX1276)
            radio.setDio0Action(setFlag, RISING);
        #endif
        if (Config.loramodule.freqCorrPpm != 0.0) Utils::println("LoRa frequency correction: " + String(Config.loramodule.freqCorrPpm, 3) + " ppm");
        if (RxModes::activeCount(plan) > 1) Utils::println("Receive modes: scanning " + String(RxModes::activeCount(plan)) + " modes, main " + String(RxModes::name(plan.mainId)));
        else                                Utils::println("Receive mode: " + String(RxModes::name(curMode)) + " (fixed)");
        dwellStartMs = millis();

        if (Config.loramodule.txActive) {               // aviso del plan de banda (no bloquea: las normas de cada pais mandan)
            const int region = iaruRegion();
            const int warn   = IARU_Plan::txWarning(region, Config.loramodule.txFreq);
            if (warn != IARU_Plan::WARN_OK) {
                Utils::println("IARU Region " + String(region) + ": TX frequency " + String(Config.loramodule.txFreq) + " Hz " +
                               (warn == IARU_Plan::WARN_OUTSIDE ? "is outside the amateur band" : (warn == IARU_Plan::WARN_BEACON ? "is in a beacon segment" : "is in the satellite segment")));
            }
        }

        Utils::println("init : LoRa Module    ...     done!");
    }

    // Las placas se instalan en cualquier parte del mundo: el plan de banda es el de la region IARU de la estacion
    int iaruRegion() {
        if (Config.loramodule.iaruRegion >= 1 && Config.loramodule.iaruRegion <= 3) return Config.loramodule.iaruRegion;
        const double la = Config.beacon.latitude, lo = Config.beacon.longitude;
        if ((la > -0.001 && la < 0.001 && lo > -0.001 && lo < 0.001) || la < -90 || la > 90) return 1;      // sin posicion
        return IARU_Plan::regionAt((float)la, (float)lo);
    }

    // Correccion global del oscilador (ppm), igual en RX y TX: con ppm > 0 la frecuencia programada sube
    // (el oscilador real iba por debajo del nominal). Misma convencion que el tracker APRS LoRa+.
    uint32_t correctedHz(long hz) {
        return FreqCorr::correctedHz(hz, Config.loramodule.freqCorrPpm);        // toda frecuencia que va al chip pasa por aqui, en cualquier modo
    }

    // ---- Portadora de calibracion: sin modular, en la frecuencia de emision ya corregida. Se pide desde la WebUI y la
    // arranca y la para el bucle principal; mientras dura no se recibe ni se emite nada mas.
    namespace {
        volatile int    carrierSeconds = 0;         // pedida desde el servidor web (otra tarea)
        bool            carrierOn      = false;
        uint32_t        carrierEndMs   = 0;
    }

    bool carrierSupported() {
        #if defined(HAS_SX1262) || defined(HAS_SX1268) || defined(HAS_LLCC68)
            return true;
        #else
            return false;                           // SX127x: en modo LoRa no da portadora continua
        #endif
    }

    bool carrierActive() { return carrierOn || carrierSeconds > 0; }

    int requestCarrier(int seconds) {
        if (!carrierSupported()) return 1;
        if (!Config.loramodule.txActive || !Utils::callsignVerified()) return 2;
        if (carrierActive()) return 3;
        carrierSeconds = constrain(seconds, 1, 30);
        return 0;
    }

    void carrierLoop() {
        #if defined(HAS_SX1262) || defined(HAS_SX1268) || defined(HAS_LLCC68)
            if (!carrierOn && carrierSeconds > 0) {
                const int seconds = carrierSeconds;
                #if RADIO_HAS_FSK
                cwStop();
                #endif
                radio.standby();
                const long carrierHz = txRf(false).freqHz;          // la frecuencia de emision del modo principal
                radio.setFrequency(correctedHz(carrierHz));
                const int state = radio.transmitDirect();
                if (state != RADIOLIB_ERR_NONE) {
                    Utils::println("Carrier failed! State: " + String(state));
                    carrierSeconds = 0;
                    changeFreqRx();
                    startRx();
                    return;
                }
                carrierOn    = true;
                carrierEndMs = millis() + (uint32_t)seconds * 1000UL;
                Utils::println("Carrier on " + String(correctedHz(carrierHz)) + " Hz for " + String(seconds) + " s");
            } else if (carrierOn && (int32_t)(millis() - carrierEndMs) >= 0) {
                radio.standby();
                changeFreqRx();
                startRx();
                dwellStartMs   = millis();
                carrierOn      = false;
                carrierSeconds = 0;
                Utils::println("Carrier off");
            }
        #endif
    }

    void changeFreqTx() { applyRf(txRf(false)); }
    void changeFreqRx() { applyRf(listenRf()); }

    static bool channelBusy() {
        #if RADIO_HAS_FSK
        if (fskMode) {
            radio.startReceive();                               // el RSSI instantaneo solo vale con el receptor en marcha
            delay(6);                                           // asentamiento del AGC
            return radio.getRSSI(false) > (float)Config.loramodule.cadFskRssi;
        }
        #endif
        return radio.scanChannel() != RADIOLIB_CHANNEL_FREE;    // false=channel free | true=RADIOLIB_LORA_DETECTED or CAD failed
    }

    bool doCAD() {      // CAD (Channel Activity Detection); en FSK, portadora por encima del umbral
        return channelBusy();
    }

    bool doDIFS() {
        for (uint8_t i = DIFS_SLOTS; i > 0; i--) {
            if (doCAD()) return false;
        }
        return true;
    }

    bool cadTimedOut() {
        return millis() - cadStartTime > CAD_MAX_WAIT_MS;
    }

    void waitForDIFS() {
        while (!doDIFS()) {
            if (cadTimedOut()) return;
            Serial.println("CAD/DIFS failed, retry...");
        }
    }

    void doBEB() {
        int backoffCounter = random(1, backoffMax + 1);
        while (backoffCounter > 0) {
            if (cadTimedOut()) return;
            if (doCAD()) {
                waitForDIFS();  // busy channel: freeze backoff and restart DIFS
            } else {
                backoffCounter--;
            }
        }
    }

    void sendNewPacket(const String& newPacket) {
        if (!Config.loramodule.txActive) return;
        if (!Utils::callsignVerified()) return;     // indicativo sin validar: solo recepcion
        if (carrierActive()) return;                // portadora de calibracion en el aire
        #ifdef FAN_CTRL_PIN
            if (THERMAL_Utils::isTxBlocked()) {
                Utils::println("Thermal: Tx blocked (over-temperature), packet dropped: " + newPacket);
                return;
            }
        #endif

        if (!RxModes::isAprs(plan.mainId)) {        // estacion de solo escucha (solo CW): no hay modo en el que emitir
            Utils::println("No APRS receive mode enabled: packet not sent: " + newPacket);
            return;
        }
        #if RADIO_HAS_FSK
        cwStop();                                   // la radio es de loop() hasta que vuelva la escucha (startRx)
        #endif
        // Se emite en el modo principal: si la radio escucha otra cosa (escaneo o frecuencia cruzada), se cambia y se vuelve
        const Rf txProfile  = txRf(packetIsBeacon && Config.beacon.beaconFreq != 1);
        const bool retune   = !sameRf(txProfile, listenRf());
        if (retune) {
            #if RADIO_HAS_FSK
            cwStop();
            #endif
            radio.standby();
            if (applyRf(txProfile) != RADIOLIB_ERR_NONE) {
                Utils::println("Tx profile failed, packet dropped: " + newPacket);
                applyRf(listenRf(), true);
                operationDone = false; transmitFlag = false;
                startRx();
                return;
            }
        }

        #ifdef INTERNAL_LED_PIN
            if (Config.digi.ecoMode != 1) digitalWrite(INTERNAL_LED_PIN, HIGH);     // disabled in Ultra Eco Mode
        #endif

        bool cadDropped = false;
        if (Config.loramodule.cadActive) {
            cadStartTime = millis();
            waitForDIFS();  // DIFS (Distributed Inter-Frame Space)
            doBEB();        // BEB  (Binary Exponential Backoff)
            if (cadTimedOut()) {
                Utils::println("CAD timeout, packet dropped: " + newPacket);
                cadDropped = true;
            }
        }

        if (!cadDropped) {
            #ifdef FAN_CTRL_PIN
                THERMAL_Utils::onTxStart();
            #endif
            int state;
            #if RADIO_HAS_FSK
            if (fskMode) {
                // TNC2 -> trama AX.25 UI -> bits en el aire (banderas, HDLC, FCS, NRZI y aleatorizador G3RUH). Si con FX.25 o
                // IL2P no cabe en un bloque de 255 bytes, sale como AX.25 normal
                uint8_t frame[AX25G3::MAX_FRAME], air[256];
                const size_t fl = AX25G3::tnc2ToFrame(newPacket.c_str(), frame, sizeof(frame));
                size_t n = 0;
                if (fl) {
                    if (Config.fsk.il2p)        n = AX25G3::g3ruhEncodeIl2p(frame, fl, air, sizeof(air), G3RUH_LEAD_FLAGS);
                    else if (Config.fsk.fx25)   n = AX25G3::g3ruhEncodeFx25(frame, fl, air, sizeof(air), G3RUH_LEAD_FLAGS, 16);
                    if (n == 0)                 n = AX25G3::g3ruhEncode(frame, fl, air, sizeof(air), G3RUH_LEAD_FLAGS);
                }
                if (n == 0) {
                    state = RADIOLIB_ERR_PACKET_TOO_LONG;           // no es una trama AX.25 valida o no cabe
                } else {
                    radio.fixedPacketLengthMode((uint8_t)n);
                    state = radio.transmit(air, n);
                }
                fskDecoder.reset();
            } else
            #endif
            state = radio.transmit("\x3c\xff\x01" + newPacket);
            #ifdef FAN_CTRL_PIN
                THERMAL_Utils::onTxEnd();
            #endif
            transmitFlag = true;
            if (state == RADIOLIB_ERR_NONE) {
                if (Config.syslog.active && networkManager->isConnected()) {
                    SYSLOG_Utils::logLoRaTx(newPacket);
                }
                Utils::print(fskMode ? "---> FSK Packet Tx  : " : "---> LoRa Packet Tx : ");
                Utils::println(newPacket);
            } else {
                Utils::print(F("failed, code "));
                Utils::println(String(state));
            }
        }
        #ifdef INTERNAL_LED_PIN
            if (Config.digi.ecoMode != 1) digitalWrite(INTERNAL_LED_PIN, LOW);      // disabled in Ultra Eco Mode
        #endif
        if (retune) applyRf(listenRf());
        if (cadDropped) { operationDone = false; transmitFlag = false; startRx(); }   // no Tx end IRQ will restart Rx
    }

    String receivePacketFromSleep() {
        String packet = "";
        int state = radio.readData(packet);
        lastRawFrame = (state == RADIOLIB_ERR_NONE && packet.length() > 3) ? std::string(packet.c_str() + 3) : std::string();
        if (state == RADIOLIB_ERR_NONE && packet != "") {
            String sender = packet.substring(3, packet.indexOf(">"));
            if (packet.substring(0,3) == "\x3c\xff\x01" && !STATION_Utils::isBlacklisted(sender)) {
                Utils::println("<--- LoRa Packet Rx : " + packet.substring(3));
                lastAprsPacket = APRSPacketLib::processReceivedPacket(packet.substring(3), 0, 0, 0);   // processLoRaPacket() relies on it (RSSI/SNR/FreqErr not used in UEM)
            } else {
                packet = "";    // not a LoRa-APRS packet, or blacklisted
            }
        } else {
            packet = "";
        }
        return packet;
    }

    // Un paquete APRS ya recibido (con la cabecera LoRa APRS de 3 bytes delante): lista negra, registro, lista de la WebUI y mapa
    static bool acceptPacket(String& packet, int mode, bool withQuality) {
        String sender = packet.substring(3, packet.indexOf(">"));
        if (packet.substring(0,3) != "\x3c\xff\x01" || STATION_Utils::isBlacklisted(sender)) return false;     // avoid processing BlackListed stations
        const char* label = mode == SAT_MODE ? "<--- SAT Packet Rx  (RSSI:" : mode == RxModes::FSK ? "<--- FSK Packet Rx  (RSSI:" : (mode == RxModes::AIS ? "<--- AIS LoRa Rx    (RSSI:" : "<--- LoRa Packet Rx (RSSI:");
        if (withQuality) Utils::println(String(label) + String(rssi) + " | SNR:" + String(snr) + " | FreqErr:" + String(freqError) + ") : " + packet.substring(3));
        else             Utils::println(String(label) + String(rssi) + ") : " + packet.substring(3));

        lastAprsPacket = APRSPacketLib::processReceivedPacket(packet.substring(3), rssi, snr, freqError);
        lastRxMode     = mode;
        fmtCount[mode == SAT_MODE ? 4 : mode == RxModes::FSK ? 1 : (mode == RxModes::AIS ? 2 : 0)]++;
        if (Config.digi.ecoMode == 0) {
            if (receivedPackets.size() >= 10) {
                receivedPackets.erase(receivedPackets.begin());
            }
            ReceivedPacket receivedPacket;
            receivedPacket.rxDate   = NTP_Utils::getFormatedDate();
            receivedPacket.rxTime   = NTP_Utils::getFormatedTime();
            receivedPacket.packet   = sanitizeForWeb(packet.substring(3));
            receivedPacket.RSSI     = rssi;
            receivedPacket.freqError = freqError;
            receivedPacket.SNR      = snr;
            receivedPacket.format   = mode == SAT_MODE ? "sat" : RxModes::format(mode);
            receivedPackets.push_back(receivedPacket);

            if (lastAprsPacket.type == 0 || lastAprsPacket.type == 4) {   // 0 = GPS, 4 = Mic-E (only ones with position)
                MAP_Utils::upsert(lastAprsPacket.sender, lastAprsPacket.latitude, lastAprsPacket.longitude, lastAprsPacket.path, lastAprsPacket.overlay + lastAprsPacket.symbol, lastAprsPacket.rssi, lastAprsPacket.snr);
            }
        }

        if (Config.syslog.active && networkManager->isConnected()) {
            SYSLOG_Utils::logLoRaRx(lastAprsPacket, packet, rssi, snr, freqError); // RX
        }
        return true;
    }

    String receivePacket() {
        String packet = "";
        if (carrierActive()) return packet;         // portadora de calibracion: la radio no esta en recepcion
        scanTick();

        #if RADIO_HAS_FSK
        if (cwModem) {                              // escucha CW: no hay paquetes, solo letras que llegan de la tarea de muestreo
            if (operationDone) {                    // fin de una emision: vuelve la escucha
                operationDone = false;
                if (transmitFlag) { transmitFlag = false; startRx(); }
            }
            cwPoll();
            return packet;
        }
        if (fskMode) {
            if (operationDone) {                    // los bloques los lee la tarea; aqui solo importa el fin de una emision
                operationDone = false;
                if (transmitFlag) { transmitFlag = false; startRx(); }
            }
            // tres bloques sin llegar (un bloque son 255 bytes a la velocidad elegida): el chip no sigue solo
            const uint32_t blockMs = (uint32_t)G3RUH_RX_LEN * 8000UL / (uint32_t)max(fskBaudNow, 1200);
            if (fskRun && millis() - fskLastBlockMs > 3 * blockMs + 200) {
                if (!fskRearm) { fskRearm = true; Utils::println("FSK: the radio does not restart by itself, re-arming after each block"); }
                startRx();
            }
            static FskFrame f;
            while (fskFrames != nullptr && xQueueReceive(fskFrames, &f, 0) == pdTRUE) {
                const String tnc2 = String(f.tnc2);
                rssi = f.rssi; snr = 0; freqError = 0;              // en FSK el chip no da SNR ni error de frecuencia
                packet = String("\x3c\xff\x01") + tnc2;             // la cabecera LoRa APRS que espera el resto del firmware
                lastRawFrame.assign(tnc2.c_str(), tnc2.length());
                if (acceptPacket(packet, satOn ? SAT_MODE : (int)RxModes::FSK, false)) return packet;
                packet = "";
            }
            return packet;
        }
        #endif

        if (operationDone) {
            operationDone = false;
            if (transmitFlag) {
                startRx();
                transmitFlag = false;
            } else {
                // Se lee en bytes: la trama se guarda tal cual llego (lastRawFrame) para subirla a APRS-IS sin tocarla,
                // con sus bytes no ASCII o nulos. "packet" es la vista de texto que usa el resto del firmware. (EA7JRS)
                static uint8_t rawBuf[256];
                size_t rawLen = radio.getPacketLength();
                if (rawLen > sizeof(rawBuf)) rawLen = sizeof(rawBuf);
                int state = radio.readData(rawBuf, rawLen);
                lastRawFrame.clear();
                if (state == RADIOLIB_ERR_NONE) {
                    packet.reserve(rawLen + 1);
                    for (size_t i = 0; i < rawLen && rawBuf[i] != 0; i++) packet += (char)rawBuf[i];
                    if (rawLen > 3) lastRawFrame.assign((const char*)rawBuf + 3, rawLen - 3);
                    if (packet != "") {
                        rssi        = radio.getRSSI();
                        snr         = radio.getSNR();
                        freqError   = radio.getFrequencyError();
                        if (!acceptPacket(packet, curMode, true)) packet = "";
                        return packet;
                    }
                } else if (state == RADIOLIB_ERR_CRC_MISMATCH) {
                    rssi        = radio.getRSSI();
                    snr         = radio.getSNR();
                    freqError   = radio.getFrequencyError();
                    Utils::println(F("CRC error!"));
                    if (Config.syslog.active && networkManager->isConnected()) {
                        SYSLOG_Utils::logCRCError(packet, rssi, snr, freqError);
                    }
                    packet = "";
                } else {
                    Utils::print(F("failed, code "));
                    Utils::println(String(state));
                    packet = "";
                }
            }
        }
        return packet;
    }

    // ---- Satelites (sat_gate.cpp): durante un paso la radio escucha la bajada FSK del satelite, con la frecuencia que
    // toca por Doppler, y despues vuelve a lo suyo. Las emisiones del modo principal siguen saliendo.
    bool satAvailable() { return RADIO_HAS_FSK && Config.digi.ecoMode != 1; }
    bool satActive()    { return satOn; }

    bool satBegin(long hz, int baud) {
        #if RADIO_HAS_FSK
        if (satOn || carrierActive()) return false;
        Rf r = { true, hz, 0, 0, 0 };
        r.baud   = baud;
        r.devHz  = max(1000L, (long)baud * 3L / 10L);               // GFSK / GMSK de satelite: desviacion ~0,3 x velocidad
        r.rxBwHz = 19500L;
        cwStop();
        radio.standby();
        if (applyRf(r) != RADIOLIB_ERR_NONE) {
            applyRf(rxRf(curMode), true);
            operationDone = false; transmitFlag = false;
            startRx();
            return false;
        }
        satRf = r;
        satOn = true;
        operationDone = false; transmitFlag = false;
        startRx();
        return true;
        #else
        (void)hz; (void)baud;
        return false;
        #endif
    }

    bool satTune(long hz) {
        #if RADIO_HAS_FSK
        if (!satOn || carrierActive()) return false;
        cwStop();
        radio.standby();
        satRf.freqHz = hz;
        applyRf(satRf);
        operationDone = false; transmitFlag = false;
        startRx();
        return true;
        #else
        (void)hz;
        return false;
        #endif
    }

    void satEnd() {
        #if RADIO_HAS_FSK
        if (!satOn) return;
        satOn = false;
        cwStop();
        radio.standby();
        applyRf(rxRf(curMode), true);
        dwellStartMs  = millis();
        operationDone = false; transmitFlag = false;
        startRx();
        #endif
    }

    void wakeRadio() {
        startRx();
    }

    void sleepRadio() {
        radio.sleep();
        #ifdef RADIO_ANT_SW_PIN
            digitalWrite(RADIO_ANT_SW_PIN, !RADIO_ANT_SW_ON_STATE);
        #endif
    }

}
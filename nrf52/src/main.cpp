/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 *
 * APRS LoRa+ iGate is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
 * later version. See <https://www.gnu.org/licenses/>.
 *
 * APRS LoRa+ Digi: digipeater APRS LoRa autonomo para la FakeTec y otras placas nRF52840 + SX1262 / SX1268.
 * Sin WiFi ni Internet: se configura por el puerto serie USB (115200) con ordenes de texto ("help").
 * Las reglas (digipeater, baliza, validacion del indicativo, plan de banda) estan en lib/aprs_gate/digi_node.
 *
 * Desatendido: vigilancia por hardware (WDT del nRF52, 60 s), reinicio de la radio si lleva mucho sin oir nada o si deja de
 * contestar, y el procesador dormido entre paquetes (lo despierta DIO1 de la radio). La radio sigue siempre en recepcion.
 */
#include <Arduino.h>
#include <Adafruit_TinyUSB.h>
#include <SPI.h>
#include <RadioLib.h>
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
#include <string>
#include "radiolib_compat.h"
#include "freq_corr.h"
#include "aprs_tocall.h"
#include "digi_node.h"
#include "version.h"

using namespace Adafruit_LittleFS_Namespace;

#define CONFIG_FILE         "/digi.cfg"
#define CAD_MAX_WAIT_MS     10000UL         // canal ocupado: se espera como mucho esto y el paquete se descarta
#define MAX_FRAME           255
#define WDT_SECONDS         60UL            // lo mas largo sin pasar por loop(): espera de canal (10 s) + un paquete largo en SF12
#define RADIO_RETRY_MS      30000UL         // radio que no contesta: se reintenta cada 30 s...
#define RADIO_GIVEUP_MS     600000UL        // ...y a los 10 min se reinicia el equipo
#define SLEEP_MAX_MS        2000UL          // dormido, el bucle se despierta como mucho cada 2 s (baliza, vigilancia, USB)

static Module   loraModule(LORA_CS, LORA_DIO1, LORA_RESET, LORA_BUSY);
static SX1262   radio62(&loraModule);       // 868 / 915 MHz (HT-RA62, RA-01SH) y tambien 433 con E22-400
static SX1268   radio68(&loraModule);       // 433 MHz (RA-01S, E22-400M22S)
static bool     isSx1268    = false;
static bool     radioOk     = false;
#define RADIO(call) (isSx1268 ? radio68.call : radio62.call)

static DigiNode::Config cfg;
static DigiNode::Engine engine;

static volatile bool    radioFlag   = false;
static bool             receiving   = false;
static bool             carrierOn   = false;
static uint32_t         carrierEnd  = 0;
static uint32_t         ledOffAt    = 0;
static std::string      consoleLine;

static SemaphoreHandle_t wakeSem     = nullptr;
static uint32_t         resetReason  = 0;
static uint32_t         lastRadioMs  = 0;          // ultimo paquete (o reinicio de la radio)
static uint32_t         radioDownMs  = 0;          // desde cuando no contesta la radio
static uint32_t         radioTryMs   = 0;
static uint32_t         radioRestarts = 0;

static void onDio1() {
    radioFlag = true;
    if (wakeSem) {
        BaseType_t woken = pdFALSE;
        xSemaphoreGiveFromISR(wakeSem, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

// ---- vigilancia (WDT) -----------------------------------------------------------------------------------------------
// Una vez en marcha no se puede parar hasta el siguiente reinicio; sigue contando con el procesador dormido.
static void wdtStart() {
    if (NRF_WDT->RUNSTATUS) return;
    NRF_WDT->CONFIG = (WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos) | (WDT_CONFIG_HALT_Pause << WDT_CONFIG_HALT_Pos);
    NRF_WDT->CRV    = 32768UL * WDT_SECONDS - 1;
    NRF_WDT->RREN   = WDT_RREN_RR0_Msk;
    NRF_WDT->TASKS_START = 1;
}
static void wdtFeed() { if (NRF_WDT->RUNSTATUS) NRF_WDT->RR[0] = WDT_RR_RR_Reload; }

static const char* resetText(uint32_t r) {
    if (r & POWER_RESETREAS_DOG_Msk)      return "watchdog";
    if (r & POWER_RESETREAS_LOCKUP_Msk)   return "CPU lockup";
    if (r & POWER_RESETREAS_SREQ_Msk)     return "software";
    if (r & POWER_RESETREAS_RESETPIN_Msk) return "reset button";
    return "power on";
}

static void led(bool on) { digitalWrite(PIN_LED1, on ? LED_STATE_ON : !LED_STATE_ON); }
static bool usbHost() { return TinyUSBDevice.mounted(); }
static bool saving() { return cfg.sleep && !usbHost(); }           // con USB no se ahorra nada y la consola tiene que responder
static void blink(uint32_t ms) { if (saving()) return; led(true); ledOffAt = millis() + ms; }

// ---- ajustes en la memoria interna ----------------------------------------------------------------------------------
static void loadConfig() {
    File f(InternalFS);
    if (!f.open(CONFIG_FILE, FILE_O_READ)) return;
    std::string text;
    char buf[64];
    int n;
    while ((n = f.read(buf, sizeof(buf))) > 0) text.append(buf, (size_t)n);
    f.close();
    DigiNode::load(cfg, text);
}

static bool saveConfig() {
    const std::string text = DigiNode::serialize(cfg);
    InternalFS.remove(CONFIG_FILE);
    File f(InternalFS);
    if (!f.open(CONFIG_FILE, FILE_O_WRITE)) return false;
    const size_t written = f.write((const uint8_t*)text.data(), text.size());
    f.close();
    return written == text.size();
}

// ---- radio ----------------------------------------------------------------------------------------------------------
// La tension del TCXO va en el campo de configuracion de RadioLib antes de begin(); si el modulo lleva cristal (RA-01S),
// RadioLib lo detecta al arrancar y pasa el solo a cristal.
template <class T> static int16_t beginChip(T& r, float tcxoV) {
    r.tcxoVoltage = RLCompat::tcxoVoltage(tcxoV);
    return RLCompat::beginLoRaDefault(r, (float)cfg.freqHz / 1e6f, 0.0f);
}

static void startReceive() {
    radioFlag = false;
    RADIO(startReceive());
    receiving = true;
}

static bool setupRadio() {
    radioOk = false;
    receiving = false;
    // El chip puede ser SX1268 (433 MHz: RA-01S, E22-400M22S) o SX1262 (868 / 915 MHz: HT-RA62, RA-01SH): por la frecuencia
    // se prueba primero el que toca y, si no contesta, el otro
    const bool first68 = cfg.freqHz < 600000000L;
    int16_t state = RADIOLIB_ERR_UNKNOWN;
    for (int attempt = 0; attempt < 2 && state != RADIOLIB_ERR_NONE; attempt++) {
        isSx1268 = (attempt == 0) == first68;
        state = isSx1268 ? beginChip(radio68, (float)cfg.tcxoV) : beginChip(radio62, (float)cfg.tcxoV);
    }
    if (state != RADIOLIB_ERR_NONE) {
        Serial.print("ERROR radio not found, state "); Serial.println(state);
        return false;
    }
    Serial.print("Radio: "); Serial.print(isSx1268 ? "SX1268" : "SX1262");
    Serial.println((isSx1268 ? radio68.tcxoVoltage : radio62.tcxoVoltage) != VoltageNone ? ", TCXO" : ", crystal");
    RADIO(setDio2AsRfSwitch(true));
    RADIO(setRfSwitchPins(LORA_RXEN, RADIOLIB_NC));
    RADIO(setFrequency(FreqCorr::correctedHz(cfg.freqHz, cfg.ppm)));
    RADIO(setSpreadingFactor((uint8_t)cfg.sf));
    RADIO(setCodingRate((uint8_t)cfg.cr));
    RADIO(setBandwidth((uint32_t)cfg.bwHz));
    RADIO(setCRC(true));
    state = RADIO(setOutputPower((int8_t)cfg.power));
    if (state != RADIOLIB_ERR_NONE) { Serial.print("WARN output power not accepted, state "); Serial.println(state); }
    RADIO(setCurrentLimit(140));
    RADIO(setRxBoostedGainMode(true));
    RADIO(setDio1Action(onDio1));
    radioOk = true;
    lastRadioMs = millis();
    radioDownMs = 0;
    startReceive();
    return true;
}

// Escucha antes de emitir (CAD) con espera aleatoria; false = el canal no quedo libre a tiempo
static bool channelFree() {
    if (!cfg.cad) return true;
    const uint32_t start = millis();
    while (millis() - start < CAD_MAX_WAIT_MS) {
        wdtFeed();
        if (RADIO(scanChannel()) == RADIOLIB_CHANNEL_FREE) return true;
        delay(100 + random(0, 400));
    }
    return false;
}

static bool transmit(const std::string& tnc2) {
    if (!radioOk || carrierOn || tnc2.empty() || tnc2.size() + 3 > MAX_FRAME) return false;
    if (!DigiNode::mayTransmit(cfg)) return false;                  // indicativo sin validar: solo recepcion
    uint8_t frame[MAX_FRAME];
    frame[0] = '<'; frame[1] = 0xFF; frame[2] = 0x01;               // cabecera de los paquetes APRS LoRa
    memcpy(frame + 3, tnc2.data(), tnc2.size());
    receiving = false;
    const bool isFree = channelFree();
    bool sent = false;
    wdtFeed();
    if (isFree) {
        led(true);
        sent = RADIO(transmit(frame, tnc2.size() + 3)) == RADIOLIB_ERR_NONE;
        led(false);
    }
    startReceive();
    Serial.print(sent ? "TX " : (isFree ? "TX FAILED " : "TX DROPPED (channel busy) "));
    Serial.println(tnc2.c_str());
    return sent;
}

static void receive() {
    radioFlag = false;
    if (!receiving) return;
    uint8_t frame[MAX_FRAME + 1];
    const size_t length = RADIO(getPacketLength());
    const int16_t state = RADIO(readData(frame, length > MAX_FRAME ? MAX_FRAME : length));
    const float rssi = RADIO(getRSSI()), snr = RADIO(getSNR());
    lastRadioMs = millis();
    startReceive();
    if (state != RADIOLIB_ERR_NONE || length < 4 || length > MAX_FRAME) return;
    if (frame[0] != '<' || frame[1] != 0xFF || frame[2] != 0x01) return;       // no es APRS LoRa
    const std::string tnc2((const char*)frame + 3, length - 3);
    blink(60);
    Serial.print("RX "); Serial.print(tnc2.c_str());
    Serial.print("  ("); Serial.print(rssi, 0); Serial.print(" dBm, SNR "); Serial.print(snr, 1); Serial.println(" dB)");
    const char* why = "";
    const std::string out = engine.onPacket(cfg, tnc2, millis(), &why);
    if (out.empty()) { Serial.print("   not repeated: "); Serial.println(why); return; }
    delay(100 + random(0, 300));                                    // no pisar a otro digipeater que haya oido lo mismo
    transmit(out);
}

static void sendBeacon() {
    const std::string packet = DigiNode::beacon(cfg, APRS_TOCALL);
    if (packet.empty()) return;
    transmit(packet);
    engine.beaconSent(millis());                                    // se emita o no: el siguiente intento, en su intervalo
}

static void carrierStart(int seconds) {
    if (!radioOk || carrierOn) return;
    receiving = false;
    RADIO(standby());
    if (RADIO(transmitDirect()) != RADIOLIB_ERR_NONE) { Serial.println("ERROR carrier failed"); startReceive(); return; }
    carrierOn  = true;
    carrierEnd = millis() + (uint32_t)seconds * 1000UL;
    led(true);
}

static void carrierStop() {
    RADIO(standby());
    carrierOn = false;
    led(false);
    setupRadio();                                                   // vuelve al modem LoRa con todos sus ajustes
    Serial.println("Carrier off");
}

// ---- consola por USB ------------------------------------------------------------------------------------------------
static void runLine(const std::string& line) {
    if (line == "APRS-INFO?") {                                     // lo pregunta el instalador web del ecosistema
        Serial.print("APRS-LoRa-Plus: device=gateway board=" DIGI_BOARD " version=" DIGI_VERSION " chip=nrf52840 ota=0\r\n");
        return;
    }
    DigiNode::Action action;
    const std::string answer = DigiNode::command(cfg, engine, line, action, DIGI_VERSION);
    for (char ch : answer) { if (ch == '\n') Serial.write('\r'); Serial.write(ch); }
    if (action.save) Serial.println(saveConfig() ? "   stored in the internal memory" : "ERROR could not write the internal memory");
    if (action.state) {
        const uint32_t up = millis() / 1000UL;
        Serial.print("uptime="); Serial.print(up / 86400UL); Serial.print("d ");
        Serial.print((up % 86400UL) / 3600UL); Serial.print("h "); Serial.print((up % 3600UL) / 60UL); Serial.print("m");
        Serial.print(" last-reset="); Serial.print(resetText(resetReason));
        Serial.print(" watchdog="); Serial.print(NRF_WDT->RUNSTATUS ? "on" : "off");
        Serial.print(" sleep="); Serial.print(cfg.sleep ? (usbHost() ? "on (awake while USB is connected)" : "on") : "off");
        Serial.print(" radio="); Serial.print(radioOk ? "ok" : "NOT ANSWERING");
        Serial.print(" radio-restarts="); Serial.println(radioRestarts);
    }
    if (action.radio && !carrierOn) setupRadio();
    if (action.beaconNow) sendBeacon();
    if (action.carrierS > 0) carrierStart(action.carrierS);
    if (action.reboot) { Serial.flush(); delay(200); NVIC_SystemReset(); }
}

static void console() {
    while (Serial.available() > 0) {
        const char ch = (char)Serial.read();
        if (ch == '\r' || ch == '\n') {
            if (!consoleLine.empty()) { Serial.println(); runLine(consoleLine); consoleLine.clear(); Serial.print("> "); }
        } else if (ch == 0x08 || ch == 0x7F) {
            if (!consoleLine.empty()) { consoleLine.pop_back(); Serial.print("\b \b"); }
        } else if ((unsigned char)ch >= 0x20 && (unsigned char)ch < 0x7F && consoleLine.size() < 120) {
            consoleLine.push_back(ch);
            Serial.write(ch);
        }
    }
}

void setup() {
    Serial.begin(115200);
    const uint32_t start = millis();
    while (!Serial && millis() - start < 3000) delay(10);           // sin ordenador conectado arranca igual
    Serial.println();
    Serial.println("APRS LoRa+ Digi " DIGI_VERSION " (" DIGI_BOARD ") - (c) 2026 Manuel - EA7JRS - GPL-3.0");
    resetReason = readResetReason();
    wakeSem = xSemaphoreCreateBinary();
    InternalFS.begin();
    loadConfig();
    if (cfg.wdt) wdtStart();
    Serial.print("Last reset: "); Serial.println(resetText(resetReason));
    randomSeed(NRF_FICR->DEVICEADDR[0] ^ micros());
    SPI.begin();
    setupRadio();
    DigiNode::Action none;
    const std::string status = DigiNode::command(cfg, engine, "status", none, DIGI_VERSION);
    for (char ch : status) { if (ch == '\n') Serial.write('\r'); Serial.write(ch); }
    Serial.println("Type help for the commands.");
    Serial.print("> ");
}

// Radio que no contesta o que lleva demasiado sin oir nada: se vuelve a configurar; si no vuelve, se reinicia el equipo
static void radioWatch(uint32_t now) {
    if (!radioOk) {
        if (radioDownMs == 0) { radioDownMs = now ? now : 1; radioTryMs = now; }
        if (now - radioDownMs >= RADIO_GIVEUP_MS) { Serial.println("Radio lost for 10 min: restarting"); Serial.flush(); delay(100); NVIC_SystemReset(); }
        if (now - radioTryMs >= RADIO_RETRY_MS) { radioTryMs = now; radioRestarts++; setupRadio(); }
        return;
    }
    if (cfg.rxwdMin > 0 && now - lastRadioMs >= (uint32_t)cfg.rxwdMin * 60000UL) {
        Serial.println("Nothing heard for a long time: restarting the radio");
        radioRestarts++;
        setupRadio();
        lastRadioMs = now;                                          // falle o no, el siguiente intento va por su cuenta
    }
}

// Con el ahorro activo el bucle se bloquea hasta que la radio avisa (DIO1) o pasa el tiempo; FreeRTOS duerme el procesador
static void idle() {
    if (!cfg.sleep) return;
    if (usbHost()) { delay(5); return; }
    xSemaphoreTake(wakeSem, pdMS_TO_TICKS(SLEEP_MAX_MS));
}

void loop() {
    wdtFeed();
    console();
    const uint32_t now = millis();
    if (ledOffAt != 0 && (int32_t)(now - ledOffAt) >= 0 && !carrierOn) { led(false); ledOffAt = 0; }
    if (carrierOn) {
        if ((int32_t)(now - carrierEnd) >= 0) carrierStop();
        return;
    }
    radioWatch(now);
    if (!radioOk) { idle(); return; }
    if (radioFlag) receive();
    if (engine.beaconDue(cfg, now)) sendBeacon();
    if (!radioFlag) idle();
}

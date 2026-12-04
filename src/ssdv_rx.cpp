/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Recepcion de imagenes SSDV por LoRa. Ver ssdv_rx.h
 */
#include <RadioLib.h>
#include "ssdv_rx.h"

namespace SSDV_Rx {

    static SSDVClient*          client      = nullptr;
    static uint8_t*             rxBuf       = nullptr;      // JPEG en reconstruccion
    static size_t               rxCap       = 0;
    static uint8_t*             pkt         = nullptr;
    static uint8_t*             lastImg     = nullptr;      // ultima imagen completa, del tamano justo
    static size_t               lastLen     = 0;
    static uint32_t             gen         = 0;
    static SemaphoreHandle_t    lock        = nullptr;      // la WebUI lee la imagen desde otro hilo
    static uint16_t             nImages     = 0, nPackets = 0;
    static uint16_t             curId       = 0xFFFF;
    static uint32_t             lastPktAt   = 0;
    static char                 lastCall[RADIOLIB_SSDV_CALLSIGN_MAX_LEN + 1] = "";
    static uint8_t              lastId      = 0;
    static uint16_t             lastW       = 0, lastH = 0;

    static uint8_t* bigAlloc(size_t n) {
        #if defined(BOARD_HAS_PSRAM) || defined(CONFIG_SPIRAM)
            if (ESP.getPsramSize() > 0) { uint8_t* p = (uint8_t*)ps_malloc(n); if (p) return p; }
        #endif
        return (uint8_t*)malloc(n);
    }

    bool begin(PhysicalLayer* phy) {
        if (client) { client->resetDecoder(); nPackets = 0; curId = 0xFFFF; return true; }
        if (!lock) lock = xSemaphoreCreateMutex();
        if (!pkt)  pkt = (uint8_t*)malloc(RADIOLIB_SSDV_PACKET_LEN);
        if (!rxBuf) {
            rxCap = ESP.getPsramSize() > 0 ? 120 * 1024 : 40 * 1024;
            rxBuf = bigAlloc(rxCap);
        }
        if (!lock || !pkt || !rxBuf) return false;
        client = new SSDVClient(phy, false);            // LoRa: paquetes sin Reed-Solomon (la FEC la pone LoRa)
        client->begin("IGATE");                         // solo hace falta para emitir; aqui no se emite
        if (client->beginDecoder(rxBuf, rxCap) != RADIOLIB_ERR_NONE) { delete client; client = nullptr; return false; }
        nPackets = 0; curId = 0xFFFF;
        return true;
    }

    bool onPacket() {
        if (!client) return false;
        if (client->read(pkt) != RADIOLIB_ERR_NONE || SSDVClient::isValidPacket(pkt, nullptr) != RADIOLIB_ERR_NONE) return false;
        SSDVPacketInfo_t info;
        SSDVClient::parseHeader(pkt, &info);
        lastPktAt = millis() ? millis() : 1;
        if (info.imageId != curId) { curId = info.imageId; nPackets = 0; client->resetDecoder(); }
        nPackets++;
        if (client->feedPacket(pkt) != RADIOLIB_SSDV_EOI) return false;
        uint8_t* jp = nullptr; size_t jl = 0;
        bool done = false;
        if (client->getJpeg(&jp, &jl) == RADIOLIB_ERR_NONE && jl > 0) {
            uint8_t* copy = bigAlloc(jl);
            if (copy) {
                memcpy(copy, jp, jl);
                xSemaphoreTake(lock, portMAX_DELAY);
                if (lastImg) free(lastImg);
                lastImg = copy; lastLen = jl; gen++;
                xSemaphoreGive(lock);
                strncpy(lastCall, info.callsign, sizeof(lastCall) - 1); lastCall[sizeof(lastCall) - 1] = '\0';
                lastId = info.imageId; lastW = info.width; lastH = info.height;
                nImages++;
                done = true;
            }
        }
        client->resetDecoder();
        curId = 0xFFFF;
        return done;
    }

    uint32_t    lastPacketMs()  { return lastPktAt; }
    uint16_t    images()        { return nImages; }
    uint16_t    packets()       { return nPackets; }
    String      callsign()      { return String(lastCall); }
    uint8_t     imageId()       { return lastId; }
    uint16_t    width()         { return lastW; }
    uint16_t    height()        { return lastH; }
    size_t      imageLen()      { return lastLen; }
    uint32_t    generation()    { return gen; }

    size_t read(uint32_t g, size_t offset, uint8_t* out, size_t max) {
        if (!lock) return 0;
        size_t n = 0;
        xSemaphoreTake(lock, portMAX_DELAY);
        if (g == gen && lastImg && offset < lastLen) {
            n = lastLen - offset;
            if (n > max) n = max;
            memcpy(out, lastImg + offset, n);
        }
        xSemaphoreGive(lock);
        return n;
    }

}

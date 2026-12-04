/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Informacion y actualizacion del firmware (ver fw_update.h). Mismo metodo que el tracker APRS LoRa+.
 */
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "configuration.h"
#include "fw_update.h"
#include "display.h"

extern Configuration    Config;
extern String           versionNumber;
extern uint32_t         lastScreenOn;

// Identidad del firmware dentro del binario: al subir una imagen se busca esta marca para rechazar la de otra placa.
// Un prefijo sin nombre detras se ignora, asi que otras copias del prefijo en el codigo no molestan.
#define BOARD_MARKER_PREFIX "APRS-LoRa-Plus-iGate-board="
extern const char kBoardMarker[];
const char kBoardMarker[] = BOARD_MARKER_PREFIX APRS_BOARD_ID;

namespace FW_Update {

    String boardId() { return String(kBoardMarker + (sizeof(BOARD_MARKER_PREFIX) - 1)); }

    static const esp_partition_t* targetPartition() {
        const esp_partition_t* run  = esp_ota_get_running_partition();
        const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
        if (!run || !next || next == run || next->address == run->address) return nullptr;     // una sola copia: no hay donde escribir
        if (next->size < 0x100000) return nullptr;
        return next;
    }

    bool slotAvailable() { return targetPartition() != nullptr; }

    struct UploadState {
        bool                    started, failed, done;
        esp_ota_handle_t        handle;
        const esp_partition_t*  part;
        size_t                  written;
        char                    error[96];
        char                    prefix[32];             // busqueda de la identidad de la placa dentro de la imagen
        size_t                  prefixLen, matchPos;
        bool                    collecting, idDone;
        char                    id[56];
        size_t                  idLen;
    };
    static UploadState      up;
    static volatile bool    busy = false;

    bool inProgress() { return busy; }

    static void reboot(uint32_t afterMs) {
        static uint32_t ms;
        ms = afterMs;
        xTaskCreate([](void* p) {
            vTaskDelay(pdMS_TO_TICKS(*(uint32_t*)p));
            ESP.restart();
        }, "fwreboot", 3072, &ms, 1, nullptr);
    }

    static void uploadFail(const char* msg) {
        if (up.failed) return;
        up.failed = true;
        snprintf(up.error, sizeof(up.error), "%s", msg);
        if (up.started && !up.done) esp_ota_abort(up.handle);
        busy = false;
    }

    static void scanForBoardId(const uint8_t* data, size_t len) {
        for (size_t i = 0; i < len && !up.idDone; i++) {
            const uint8_t b = data[i];
            if (up.collecting) {
                if (b == 0) {
                    if (up.idLen == 0) { up.collecting = false; up.matchPos = 0; }      // prefijo sin nombre: se sigue buscando
                    else up.idDone = true;
                }
                else if (up.idLen < sizeof(up.id) - 1) up.id[up.idLen++] = (char)b;
                else up.idDone = true;
            } else if (b == (uint8_t)up.prefix[up.matchPos]) {
                if (++up.matchPos == up.prefixLen) { up.collecting = true; up.idLen = 0; }
            } else {
                up.matchPos = (b == (uint8_t)up.prefix[0]) ? 1 : 0;
            }
        }
    }

    // La subida pide las mismas credenciales que la WebUI (y, si estan puestas, las de actualizacion)
    static bool authorised(AsyncWebServerRequest* request) {
        if (Config.webadmin.active && !request->authenticate(Config.webadmin.username.c_str(), Config.webadmin.password.c_str())) return false;
        if (Config.ota.username != "" && Config.ota.password != "" && !Config.webadmin.active &&
            !request->authenticate(Config.ota.username.c_str(), Config.ota.password.c_str())) return false;
        return true;
    }

    static void onUploadChunk(AsyncWebServerRequest* request, const String& filename, size_t index, uint8_t* data, size_t len, bool final) {
        (void)filename;
        if (index == 0) {
            memset(&up, 0, sizeof(up));
            snprintf(up.prefix, sizeof(up.prefix), "%s", BOARD_MARKER_PREFIX);
            up.prefixLen = strlen(up.prefix);
            if (!authorised(request))                   uploadFail("Not authorised");
            else if (busy)                              uploadFail("Another update is in progress");
            else if (!(up.part = targetPartition()))    uploadFail("This board has no second firmware slot: use the USB installer");
            else if (esp_ota_begin(up.part, OTA_WITH_SEQUENTIAL_WRITES, &up.handle) != ESP_OK) uploadFail("Could not prepare the flash");
            else {
                up.started = true;
                busy = true;
                displayToggle(true);
                lastScreenOn = millis();
                displayShow("", "", "  Firmware update", "", "  receiving...", "", "", 0);
            }
        }
        if (!up.failed && len > 0) {
            scanForBoardId(data, len);
            if (esp_ota_write(up.handle, data, len) != ESP_OK) uploadFail("The file is not a valid firmware for this chip");
            else up.written += len;
        }
        if (final && !up.failed) {
            if (up.written < 100000)                        uploadFail("The file is too small to be a firmware");
            else if (esp_ota_end(up.handle) != ESP_OK)      { up.done = true; uploadFail("The firmware image is not valid"); }
            else {
                up.done = true;
                if (!up.idDone)                             uploadFail("This file does not say which board it is for (build it from this project)");
                else if (strcmp(up.id, APRS_BOARD_ID) != 0) {
                    char m[96];
                    snprintf(m, sizeof(m), "This firmware is for another board: %s", up.id);
                    uploadFail(m);
                }
                else if (esp_ota_set_boot_partition(up.part) != ESP_OK) uploadFail("Could not activate the new firmware");
            }
        }
    }

    static void onUploadDone(AsyncWebServerRequest* request) {
        JsonDocument doc;
        const bool ok = up.started && !up.failed && up.done;
        doc["ok"] = ok;
        if (!ok) doc["error"] = up.failed ? up.error : "No file received";
        String out;
        serializeJson(doc, out);
        AsyncWebServerResponse* r = request->beginResponse(ok ? 200 : 400, "application/json", out);
        r->addHeader("Cache-Control", "no-store");
        request->send(r);
        if (ok) {
            displayShow("", "", "  Firmware update", "", "  done, rebooting", "", "", 0);
            reboot(1500);
        } else {
            busy = false;
        }
    }

    bool imageBegin(String& error) {
        if (busy) { error = "Another update is in progress"; return false; }
        memset(&up, 0, sizeof(up));
        snprintf(up.prefix, sizeof(up.prefix), "%s", BOARD_MARKER_PREFIX);
        up.prefixLen = strlen(up.prefix);
        if (!(up.part = targetPartition()))    uploadFail("This board has no second firmware slot: use the USB installer");
        else if (esp_ota_begin(up.part, OTA_WITH_SEQUENTIAL_WRITES, &up.handle) != ESP_OK) uploadFail("Could not prepare the flash");
        else {
            up.started = true;
            busy = true;
            displayToggle(true);
            lastScreenOn = millis();
            displayShow("", "", "  Firmware update", "", "  downloading...", "", "", 0);
        }
        if (up.failed) error = up.error;
        return !up.failed;
    }

    bool imageWrite(const uint8_t* data, size_t len, String& error) {
        if (!up.started || up.failed) { error = up.failed ? up.error : "Update not started"; return false; }
        scanForBoardId(data, len);
        if (esp_ota_write(up.handle, data, len) != ESP_OK) uploadFail("The file is not a valid firmware for this chip");
        else up.written += len;
        if (up.failed) error = up.error;
        return !up.failed;
    }

    bool imageFinish(String& error) {
        if (!up.started || up.failed) { error = up.failed ? up.error : "Update not started"; return false; }
        if (up.written < 100000)                        uploadFail("The file is too small to be a firmware");
        else if (esp_ota_end(up.handle) != ESP_OK)      { up.done = true; uploadFail("The firmware image is not valid"); }
        else {
            up.done = true;
            if (!up.idDone)                             uploadFail("This file does not say which board it is for");
            else if (strcmp(up.id, APRS_BOARD_ID) != 0) uploadFail("This firmware is for another board");
            else if (esp_ota_set_boot_partition(up.part) != ESP_OK) uploadFail("Could not activate the new firmware");
        }
        if (up.failed) error = up.error;
        return !up.failed;
    }

    void imageAbort() { uploadFail("Cancelled"); }

    void rebootSoon(uint32_t afterMs) {
        displayShow("", "", "  Firmware update", "", "  done, rebooting", "", "", 0);
        reboot(afterMs);
    }

    String infoJson() {
        JsonDocument doc;
        doc["name"]         = "APRS LoRa+ iGate";
        doc["version"]      = versionNumber;
        doc["board"]        = boardId();
        doc["chip"]         = ESP.getChipModel();
        doc["chipRev"]      = (int)ESP.getChipRevision();
        doc["flashSize"]    = (uint32_t)ESP.getFlashChipSize();
        doc["sketchSize"]   = (uint32_t)ESP.getSketchSize();
        doc["ota"]          = slotAvailable();
        String out;
        serializeJson(doc, out);
        return out;
    }

    void printBanner() {
        // Formato comun del ecosistema: el instalador web lo lee para reconocer el equipo, la placa y la version instalada
        Serial.printf("APRS-LoRa-Plus: device=gateway board=%s version=%s chip=%s ota=%d\n", APRS_BOARD_ID, versionNumber.c_str(), ESP.getChipModel(), slotAvailable() ? 1 : 0);
    }

    void serialPoll() {
        if (Config.tnc.enableSerial) return;                // el puerto serie es del TNC KISS / TNC2
        static char line[16];
        static uint8_t n = 0;
        while (Serial.available() > 0) {
            const int c = Serial.read();
            if (c == '\n' || c == '\r') {
                line[n] = 0;
                if (n > 0 && strcmp(line, "APRS-INFO?") == 0) printBanner();
                n = 0;
            } else if (n < sizeof(line) - 1) {
                line[n++] = (char)c;
            } else {
                n = 0;                                      // demasiado larga: no es para nosotros
            }
        }
    }

    void registerRoutes(AsyncWebServer& server) {
        server.on("/api/info", HTTP_GET, [](AsyncWebServerRequest* request) {
            AsyncWebServerResponse* r = request->beginResponse(200, "application/json", infoJson());
            r->addHeader("Cache-Control", "no-store");
            request->send(r);
        });
        server.on("/api/update", HTTP_POST, onUploadDone, onUploadChunk);
    }

}

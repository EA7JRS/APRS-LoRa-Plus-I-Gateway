/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Validacion del indicativo y actualizacion del firmware con la conexion del propio equipo. Ver online_tasks.h
 */
#include <WiFi.h>
#include <esp_arduino_version.h>
// La lista de autoridades de certificacion que trae la plataforma se usa desde el core 4 (useBuiltinCACertBundle). Las
// placas que siguen en una plataforma anterior (T-Deck) no llevan esta parte: validan y actualizan desde el navegador.
#if ESP_ARDUINO_VERSION_MAJOR >= 4
    #define ONLINE_HTTPS 1
    #include <HTTPClient.h>
    #include <NetworkClientSecure.h>
#else
    #define ONLINE_HTTPS 0
#endif
#include <time.h>
#include <vector>
#include "configuration.h"
#include "health_utils.h"
#include "network_manager.h"
#include "station_check.h"
#include "online_tasks.h"
#include "fw_update.h"
#include "utils.h"

extern Configuration        Config;
extern NetManager*          networkManager;
extern String               versionNumber;
extern bool                 ntpSynced;

namespace Online {

    static const char* const SITE = "https://ea7jrs.github.io/APRS-LoRa-Plus/gateway/";

    static constexpr uint32_t CHECK_EVERY_MS    = 6UL * 3600UL * 1000UL;
    static constexpr uint32_t FIRST_CHECK_MS    = 3UL * 60UL * 1000UL;      // tras arrancar, con la red ya asentada
    static constexpr uint32_t RETRY_INSTALL_MS  = 3600UL * 1000UL;          // tras un fallo, no antes de una hora

    // ---- estado que ve la WebUI
    enum { IDLE = 0, PENDING = 1, DONE = 2, FAILED = 3 };
    static volatile int     valState = IDLE;
    static int              valResult = 0;          // StationCheck::Result, o 4 = sin conexion / error HTTP
    static int              valHttp = 0;
    static String           valCall;
    static uint32_t         valId = 0;

    static volatile bool    wantCheck = false, wantInstall = false;
    static int              updState = IDLE;        // de la instalacion
    static String           updError, latest;
    static bool             latestOta = false;
    static uint32_t         lastCheckMs = 0, lastInstallFailMs = 0;
    static bool             checkedOnce = false;
    static int              updPercent = 0;

    bool available() { return ONLINE_HTTPS; }

    static bool online() { return networkManager != nullptr && networkManager->isConnected() && WiFi.status() == WL_CONNECTED; }

    #if ONLINE_HTTPS
    static void prepare(HTTPClient& http, NetworkClientSecure& client) {
        client.useBuiltinCACertBundle();            // el certificado del servidor se comprueba: sin eso no se instala nada
        http.setConnectTimeout(8000);
        http.setTimeout(8000);
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        http.setUserAgent(String("APRSLoRaPlus-iGate/") + versionNumber);
    }

    // Texto pequeno (JSON). Devuelve el codigo HTTP, o negativo si no hubo conexion
    static int getText(const String& url, String& out, size_t maxLen) {
        NetworkClientSecure client;
        HTTPClient http;
        prepare(http, client);
        if (!http.begin(client, url)) return -1;
        const int code = http.GET();
        if (code == HTTP_CODE_OK) {
            const int size = http.getSize();
            if (size > 0 && (size_t)size > maxLen) { http.end(); return -2; }
            out = http.getString();
            if (out.length() > maxLen) { out = ""; http.end(); return -2; }
        }
        http.end();
        return code;
    }
    #endif

    int fetchStream(const String& url, const std::function<bool(const uint8_t*, size_t)>& sink, size_t maxBytes) {
        #if ONLINE_HTTPS
        if (!online()) return -1;
        NetworkClientSecure client;
        HTTPClient http;
        prepare(http, client);
        if (!http.begin(client, url)) return -1;
        const int code = http.GET();
        if (code != HTTP_CODE_OK) { http.end(); return code; }
        const int total = http.getSize();                   // -1 si el servidor no lo dice
        NetworkClient* stream = http.getStreamPtr();
        static uint8_t buf[1024];
        size_t got = 0;
        uint32_t lastData = millis();
        bool good = true;
        while (total < 0 || got < (size_t)total) {
            const int n = stream->available() ? stream->read(buf, sizeof(buf)) : 0;
            if (n > 0) {
                got += (size_t)n;
                if (got > maxBytes || !sink(buf, (size_t)n)) { good = false; break; }
                lastData = millis();
            } else {
                if (!stream->connected() && !stream->available()) { good = total < 0; break; }     // sin longitud, el cierre es el final
                if (millis() - lastData > 15000) { good = false; break; }
                delay(5);
            }
            yield();
            Health::feedWatchdog();             // descarga larga dentro del bucle principal
        }
        http.end();
        return good ? HTTP_CODE_OK : -3;
        #else
        (void)url; (void)sink; (void)maxBytes;
        return -1;
        #endif
    }

    // ---- validacion del indicativo ------------------------------------------------------------------------------------
    void requestValidation(const String& callsign, uint32_t dmrId) {
        if (valState == PENDING) return;
        valCall  = callsign;
        valId    = dmrId;
        valState = PENDING;
    }

    static void runValidation() {
        const std::string base = StationCheck::amateurBase(valCall.c_str());
        valHttp = 0;
        if (base.empty() || !StationCheck::dmrIdValid(valId)) { valResult = StationCheck::BAD_ANSWER; valState = FAILED; return; }
        #if ONLINE_HTTPS
        if (!online()) { valResult = 4; valState = FAILED; return; }
        String body;
        const int code = getText(String("https://database.radioid.net/api/dmr/user/?callsign=") + base.c_str(), body, 16384);
        valHttp = code;
        if (code != HTTP_CODE_OK) { valResult = 4; valState = FAILED; return; }
        JsonDocument filter;
        filter["results"][0]["callsign"] = true;
        filter["results"][0]["id"]       = true;
        JsonDocument doc;
        if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) || !doc["results"].is<JsonArray>()) {
            valResult = StationCheck::BAD_ANSWER; valState = FAILED; return;
        }
        std::vector<StationCheck::RadioIdEntry> list;
        for (JsonObject e : doc["results"].as<JsonArray>()) list.push_back({ std::string((const char*)(e["callsign"] | "")), (uint32_t)(e["id"] | 0) });
        valResult = StationCheck::checkId(list, base, valId);
        if (valResult == StationCheck::VALID) {
            Config.validation.callsign  = base.c_str();     // queda guardada: no caduca ni se vuelve a consultar
            Config.validation.dmrId     = valId;
            Config.writeFile();
            Utils::println("Callsign validated at radioid.net: " + String(base.c_str()) + " / " + String(valId));
            valState = DONE;
        } else {
            valState = FAILED;
        }
        #else
        valResult = 4; valState = FAILED;
        #endif
    }

    // ---- actualizacion --------------------------------------------------------------------------------------------------
    void requestUpdateCheck()   { wantCheck = true; }
    void requestInstall()       { wantInstall = true; }

    static bool checkLatest() {
        #if ONLINE_HTTPS
        if (!online()) return false;
        String body;
        if (getText(String(SITE) + "latest.json", body, 32768) != HTTP_CODE_OK) return false;
        const String board = FW_Update::boardId();
        JsonDocument filter;
        filter["boards"][board]["version"] = true;
        filter["boards"][board]["ota"]     = true;
        JsonDocument doc;
        if (deserializeJson(doc, body, DeserializationOption::Filter(filter))) return false;
        latest      = String((const char*)(doc["boards"][board]["version"] | ""));
        latestOta   = doc["boards"][board]["ota"] | false;
        checkedOnce = true;
        return true;
        #else
        return false;
        #endif
    }

    static void install() {
        #if ONLINE_HTTPS
        updError = ""; updPercent = 0;
        if (!online())                                  { updError = "No Internet connection"; updState = FAILED; return; }
        if (!FW_Update::slotAvailable())                { updError = "This board has no second firmware slot: use the USB installer"; updState = FAILED; return; }
        if (!StationCheck::newerVersion(latest.c_str(), versionNumber.c_str())) { updError = "No newer version published for this board"; updState = FAILED; return; }
        updState = PENDING;
        NetworkClientSecure client;
        HTTPClient http;
        prepare(http, client);
        http.setTimeout(15000);
        if (!http.begin(client, String(SITE) + "firmware/" + FW_Update::boardId() + "/firmware.bin")) { updError = "Could not start the download"; updState = FAILED; return; }
        const int code = http.GET();
        const int total = http.getSize();
        if (code != HTTP_CODE_OK || total < 100000)     { http.end(); updError = "Download failed (HTTP " + String(code) + ")"; updState = FAILED; return; }
        String error;
        if (!FW_Update::imageBegin(error))              { http.end(); updError = error; updState = FAILED; return; }
        Utils::println("Firmware update: downloading " + latest + " (" + String(total) + " bytes)");
        NetworkClient* stream = http.getStreamPtr();
        static uint8_t buf[2048];
        int got = 0;
        uint32_t lastData = millis();
        bool good = true;
        while (got < total) {
            const int n = stream->available() ? stream->read(buf, min((int)sizeof(buf), total - got)) : 0;
            if (n > 0) {
                if (!FW_Update::imageWrite(buf, (size_t)n, error)) { good = false; break; }
                got += n;
                updPercent = (int)((int64_t)got * 100 / total);
                lastData = millis();
            } else {
                if (!stream->connected() && !stream->available())   { error = "Connection lost during the download"; good = false; break; }
                if (millis() - lastData > 20000)                    { error = "Download stalled"; good = false; break; }
                delay(5);
            }
            yield();
            Health::feedWatchdog();             // descarga larga dentro del bucle principal
        }
        http.end();
        if (good && got == total) good = FW_Update::imageFinish(error);
        else if (good)            { error = "Incomplete download"; good = false; }
        if (!good) {
            FW_Update::imageAbort();
            updError = error;
            updState = FAILED;
            Utils::println("Firmware update failed: " + error);
            return;
        }
        updState = DONE;
        Utils::println("Firmware update: installed " + latest + ", rebooting");
        FW_Update::rebootSoon(2500);
        #else
        updError = "Not available in this build"; updState = FAILED;
        #endif
    }

    static bool insideWindow() {
        if (!ntpSynced) return false;                   // sin hora no hay franja: no se instala a ciegas
        const time_t t = time(nullptr);
        struct tm local;
        if (t < 1704067200 || localtime_r(&t, &local) == nullptr) return false;
        return StationCheck::inWindow(local.tm_hour, Config.update.windowFrom, Config.update.windowTo);
    }

    void loop() {
        if (FW_Update::inProgress() || updState == DONE) return;
        if (valState == PENDING) { runValidation(); return; }

        const uint32_t now = millis();
        const bool periodic = (Config.update.notify || Config.update.automatic) && available() &&
                              ((lastCheckMs == 0 && now > FIRST_CHECK_MS) || (lastCheckMs != 0 && now - lastCheckMs > CHECK_EVERY_MS));
        if (wantCheck || periodic) {
            wantCheck   = false;
            lastCheckMs = now ? now : 1;
            checkLatest();
            return;
        }
        if (wantInstall) {
            wantInstall = false;
            if (!checkedOnce) checkLatest();
            install();
            if (updState == FAILED) lastInstallFailMs = millis();
            return;
        }
        if (Config.update.automatic && checkedOnce && latestOta && StationCheck::newerVersion(latest.c_str(), versionNumber.c_str()) &&
            (lastInstallFailMs == 0 || now - lastInstallFailMs > RETRY_INSTALL_MS) && insideWindow()) {
            install();
            if (updState == FAILED) lastInstallFailMs = millis() ? millis() : 1;
        }
    }

    void fillStatus(JsonDocument& doc) {
        doc["validation"]["state"]      = (int)valState;
        doc["validation"]["r"]          = valResult;
        doc["validation"]["http"]       = valHttp;
        doc["validation"]["callsign"]   = Config.validation.callsign;
        doc["validation"]["dmrId"]      = Config.validation.dmrId;
        doc["update"]["latest"]         = latest;
        doc["update"]["ota"]            = latestOta;
        doc["update"]["checked"]        = checkedOnce;
        doc["update"]["state"]          = updState;
        doc["update"]["pct"]            = updPercent;
        doc["update"]["error"]          = updError;
    }

}

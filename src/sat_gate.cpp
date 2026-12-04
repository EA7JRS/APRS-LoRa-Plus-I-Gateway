/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Recepcion de digipeaters de satelite en 70 cm. Ver sat_gate.h
 */
#include <ArduinoJson.h>
#include <SPIFFS.h>
#include <time.h>
#include <math.h>
#include "configuration.h"
#include "sat_gate.h"
#include "lora_utils.h"
#include "online_tasks.h"
#include "fw_update.h"
#include "utils.h"

extern Configuration    Config;

#if defined(HAS_SAT_RX)
#include "sat_core.h"
#include "sat_pick.h"

namespace SAT_Gate {

    static const char* const DATA_URL  = "https://raw.githubusercontent.com/EA7JRS/APRS-LoRa-Plus/satdata/sats.txt";
    static const char* const FILE_PATH = "/sat_rx.txt";

    static constexpr int      MAX_TARGETS       = 8;
    static constexpr long     RETUNE_HZ         = 1000;             // la radio se resintoniza cuando el Doppler se aleja esto
    static constexpr double   MAX_TLE_AGE_DAYS  = 3.0;              // datos mas viejos: se piden otros
    static constexpr uint32_t RETRY_MS          = 3600UL * 1000UL;  // tras un intento, no antes de una hora
    static constexpr uint32_t REFRESH_MS        = 24UL * 3600UL * 1000UL;

    struct Target {
        int                 norad;
        char                name[25];
        long                downHz;
        int                 baud;
        SatCore::Sat        sat;
        SatCore::Look       look;
        bool                lookOk;
        SatCore::PassSearch search;
        bool                searching;
        SatCore::Pass       next;
        bool                hasNext;
    };

    static Target*  targets     = nullptr;
    static int      count       = 0;
    static bool     loaded      = false;
    static int      active      = -1;           // satelite que se esta escuchando
    static long     tunedHz     = 0;
    static uint32_t lastTryMs   = 0, lastOkMs = 0, lastTickMs = 0, lastSearchMs = 0;
    static int      rr          = 0;
    static uint32_t passes      = 0;
    static String   lastError;
    static String   loadedFollow, loadedIgnore;

    bool available() { return true; }

    static bool timeOk(double& now) {
        const time_t t = time(nullptr);
        if (t < 1704067200) return false;       // sin hora no hay orbita que valga
        now = (double)t;
        return true;
    }

    static bool observer(SatCore::Observer& obs) {
        if (Config.beacon.latitude == 0.0 && Config.beacon.longitude == 0.0) return false;
        obs.latDeg = Config.beacon.latitude; obs.lonDeg = Config.beacon.longitude; obs.altM = 0;
        return true;
    }

    // Texto con bloques del archivo de datos -> tabla de satelites que se pueden escuchar
    static int parseInto(const char* text, size_t len) {
        if (!targets) { targets = (Target*)calloc(MAX_TARGETS, sizeof(Target)); if (!targets) return 0; }
        int n = 0;
        size_t off = 0;
        SatCore::Block* b = new SatCore::Block();
        while (off < len && n < MAX_TARGETS) {
            const size_t used = SatCore::parseBlock(text + off, len - off, *b);
            if (used == 0) break;
            off += used;
            if (b->txCount < 1 || !SatPick::receivable(b->tx[0])) continue;
            Target& t = targets[n];
            memset(&t, 0, sizeof(t));
            if (!SatCore::parseTle(b->name, b->line1, b->line2, t.sat)) continue;
            t.norad  = b->noradId;
            snprintf(t.name, sizeof(t.name), "%s", b->name);
            t.downHz = (long)b->tx[0].dnLo;
            t.baud   = b->tx[0].baud;
            n++;
        }
        delete b;
        return n;
    }

    static void load() {
        loaded = true;
        count  = 0;
        File f = SPIFFS.open(FILE_PATH, "r");
        if (!f) return;
        const size_t size = f.size();
        if (size > 0 && size < 6000) {
            char* text = (char*)malloc(size + 1);
            if (text) {
                const size_t n = f.readBytes(text, size);
                text[n] = '\0';
                count = parseInto(text, n);
                free(text);
            }
        }
        f.close();
        if (count) Utils::println("Satellites: " + String(count) + " to listen to");
    }

    // Descarga el archivo completo (unos 60 kB) sin guardarlo: lo lee bloque a bloque y se queda con los que se escuchan
    static void download() {
        lastTryMs = millis() ? millis() : 1;
        lastError = "";
        String keep;                                    // bloques reducidos, en el formato del archivo
        int found = 0;
        char* blk = (char*)malloc(1400);
        SatCore::Block* b = new SatCore::Block();
        if (!blk || !b) { free(blk); delete b; lastError = "Out of memory"; return; }
        size_t blkLen = 0;
        String line;
        const String follow = Config.sat.follow, ignore = Config.sat.ignore;
        auto flush = [&]() {
            if (blkLen == 0) return;
            blk[blkLen] = '\0';
            if (found < MAX_TARGETS && SatCore::parseBlock(blk, blkLen, *b) > 0) {
                const int tx = SatPick::pick(*b, follow.c_str(), ignore.c_str());
                if (tx >= 0) {
                    char out[420];
                    const int n = SatPick::formatBlock(*b, tx, out, sizeof(out));
                    if (n > 0 && n < (int)sizeof(out)) { keep += out; found++; }
                }
            }
            blkLen = 0;
        };
        auto onLine = [&]() {
            if (line.startsWith("S|")) flush();
            if (line.length() > 0 && line[0] != '#' && blkLen + line.length() + 2 < 1400) {
                memcpy(blk + blkLen, line.c_str(), line.length());
                blkLen += line.length();
                blk[blkLen++] = '\n';
            }
            line = "";
        };
        const int code = Online::fetchStream(DATA_URL, [&](const uint8_t* d, size_t n) {
            for (size_t i = 0; i < n; i++) {
                const char c = (char)d[i];
                if (c == '\n') onLine();
                else if (c != '\r' && line.length() < 200) line += c;
            }
            return true;
        }, 400000);
        if (code == 200) { if (line.length()) onLine(); flush(); }
        free(blk);
        delete b;
        if (code != 200)        { lastError = "Download failed (" + String(code) + ")"; return; }
        if (found == 0)         { lastError = "No satellite to listen to in the data file"; return; }
        File f = SPIFFS.open(FILE_PATH, "w");
        if (!f)                 { lastError = "Could not store the satellite data"; return; }
        f.print(keep);
        f.close();
        lastOkMs     = millis() ? millis() : 1;
        loadedFollow = follow; loadedIgnore = ignore;
        Utils::println("Satellites: data updated, " + String(found) + " satellites");
        load();
    }

    static bool dataStale(double now) {
        if (count == 0) return true;
        if (loadedFollow != Config.sat.follow || loadedIgnore != Config.sat.ignore) return true;    // cambio la lista: otra seleccion
        double newest = 1e9;
        for (int i = 0; i < count; i++) newest = min(newest, SatCore::tleAgeDays(targets[i].sat, now));
        return newest > MAX_TLE_AGE_DAYS;
    }

    static void endPass(const char* why) {
        if (active < 0) return;
        Utils::println("Satellite pass ended (" + String(why) + "): " + String(targets[active].name));
        LoRa_Utils::satEnd();
        targets[active].hasNext = false;                // a buscar el siguiente paso
        active = -1;
    }

    void loop() {
        if (!Config.sat.active || !LoRa_Utils::satAvailable()) { endPass("disabled"); return; }
        if (FW_Update::inProgress()) return;
        if (!loaded) { loadedFollow = Config.sat.follow; loadedIgnore = Config.sat.ignore; load(); }
        double now = 0;
        SatCore::Observer obs;
        if (!timeOk(now) || !observer(obs)) { endPass("no time or position"); return; }

        const uint32_t ms = millis();
        if (active < 0 && Online::available() && ms > 120000UL && dataStale(now) && (lastTryMs == 0 || ms - lastTryMs > RETRY_MS)) { download(); return; }
        if (active < 0 && Online::available() && lastOkMs != 0 && ms - lastOkMs > REFRESH_MS && ms - lastTryMs > RETRY_MS) { download(); return; }
        if (count == 0) return;

        if (active >= 0) {                              // paso en curso: Doppler cada segundo
            if (ms - lastTickMs < 1000) return;
            lastTickMs = ms;
            Target& t = targets[active];
            t.lookOk = SatCore::look(t.sat, obs, now, t.look);
            if (!t.lookOk || t.look.elDeg < (double)Config.sat.minElevation - 1.0) { endPass("below the horizon limit"); return; }
            if (!LoRa_Utils::satActive()) { active = -1; return; }      // la radio se fue (portadora de calibracion...)
            const long want = (long)llround(SatCore::dopplerDown((double)t.downHz, t.look.rangeRateKmS));
            if (labs(want - tunedHz) >= RETUNE_HZ && LoRa_Utils::satTune(want)) tunedHz = want;
            return;
        }

        if (ms - lastTickMs >= 2000) {                  // sin paso: un satelite cada 2 s, por turno
            lastTickMs = ms;
            rr = (rr + 1) % count;
            Target& t = targets[rr];
            t.lookOk = SatCore::look(t.sat, obs, now, t.look);
            if (t.lookOk && t.look.elDeg >= (double)Config.sat.minElevation) {
                const long want = (long)llround(SatCore::dopplerDown((double)t.downHz, t.look.rangeRateKmS));
                if (LoRa_Utils::satBegin(want, t.baud)) {
                    active = rr; tunedHz = want; passes++;
                    Utils::println("Satellite pass: listening to " + String(t.name) + " on " + String(want) + " Hz, elevation " + String(t.look.elDeg, 1));
                    return;
                }
            }
        }

        if (ms - lastSearchMs >= 250) {                 // proximo paso de cada satelite, a trozos para no parar loop()
            lastSearchMs = ms;
            for (int i = 0; i < count; i++) {
                Target& t = targets[i];
                if (t.hasNext && t.next.losUnix > now) continue;
                if (!t.searching) { SatCore::passSearchStart(t.search, now, 2.0 * 86400.0, (double)Config.sat.minElevation); t.searching = true; t.hasNext = false; }
                const int phase = SatCore::passSearchAdvance(t.search, t.sat, obs, 40);
                if (phase == 2) { t.next = t.search.pass; t.hasNext = true; t.searching = false; }
                else if (phase >= 3) { t.searching = false; t.next.losUnix = now + 6 * 3600.0; t.next.aosUnix = 0; t.hasNext = true; }   // nada en 2 dias: se reintenta en 6 h
                break;                                  // uno por vuelta
            }
        }
    }

    String statusJson() {
        JsonDocument doc;
        double now = 0;
        SatCore::Observer obs;
        doc["on"]       = Config.sat.active;
        doc["time"]     = timeOk(now);
        doc["pos"]      = observer(obs);
        doc["passes"]   = passes;
        doc["frames"]   = LoRa_Utils::formatCount(4);
        if (lastError.length()) doc["error"] = lastError;
        if (active >= 0) {
            doc["active"]["name"]   = targets[active].name;
            doc["active"]["el"]     = round(targets[active].look.elDeg * 10) / 10.0;
            doc["active"]["az"]     = (int)lround(targets[active].look.azDeg);
            doc["active"]["hz"]     = tunedHz;
            doc["active"]["dop"]    = tunedHz - targets[active].downHz;
        }
        JsonArray arr = doc["sats"].to<JsonArray>();
        for (int i = 0; i < count; i++) {
            const Target& t = targets[i];
            JsonObject o = arr.add<JsonObject>();
            o["name"]   = t.name;
            o["norad"]  = t.norad;
            o["kHz"]    = t.downHz / 1000;
            if (now > 0) o["tle"] = round(SatCore::tleAgeDays(t.sat, now) * 10) / 10.0;
            if (t.lookOk) o["el"] = round(t.look.elDeg * 10) / 10.0;
            if (t.hasNext && t.next.aosUnix > 0 && now > 0) {
                o["aos"]    = (long)llround(t.next.aosUnix - now);      // segundos hasta que sale (negativo = ya esta arriba)
                o["dur"]    = (long)llround(t.next.losUnix - t.next.aosUnix);
                o["max"]    = (int)lround(t.next.maxElDeg);
            }
        }
        String out;
        serializeJson(doc, out);
        return out;
    }

}

#else   // placas sin recepcion por satelite

namespace SAT_Gate {
    bool    available()     { return false; }
    void    loop()          {}
    String  statusJson()    { return "{}"; }
}

#endif

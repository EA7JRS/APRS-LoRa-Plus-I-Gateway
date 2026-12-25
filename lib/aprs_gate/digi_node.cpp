/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 *
 * APRS LoRa+ iGate is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
 * later version. See <https://www.gnu.org/licenses/>.
 */
#include "digi_node.h"
#include "aprs_is.h"
#include "iaru_plan.h"
#include "aprs_rules.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

namespace DigiNode {

    namespace {
        std::string trim(const std::string& s) {
            size_t a = 0, b = s.size();
            while (a < b && isspace((unsigned char)s[a])) a++;
            while (b > a && isspace((unsigned char)s[b - 1])) b--;
            return s.substr(a, b - a);
        }
        std::string lower(std::string s) { for (char& ch : s) ch = (char)tolower((unsigned char)ch); return s; }
        std::string num(double v, int decimals) { char b[40]; snprintf(b, sizeof(b), "%.*f", decimals, v); return b; }
        std::string num(long v) { char b[24]; snprintf(b, sizeof(b), "%ld", v); return b; }

        bool parseLong(const std::string& s, long& out) {
            if (s.empty()) return false;
            char* end = nullptr;
            const long v = strtol(s.c_str(), &end, 10);
            if (end == s.c_str() || *end != '\0') return false;
            out = v; return true;
        }
        bool parseDouble(const std::string& s, double& out) {
            if (s.empty()) return false;
            std::string t = s;
            for (char& ch : t) if (ch == ',') ch = '.';             // coma decimal
            char* end = nullptr;
            const double v = strtod(t.c_str(), &end);
            if (end == t.c_str() || *end != '\0' || !isfinite(v)) return false;
            out = v; return true;
        }
        bool parseBool(const std::string& s, bool& out) {
            const std::string t = lower(s);
            if (t == "1" || t == "on" || t == "yes" || t == "true" || t == "si") { out = true; return true; }
            if (t == "0" || t == "off" || t == "no" || t == "false") { out = false; return true; }
            return false;
        }
        // Indicativo: 3 a 6 letras y cifras (al menos una de cada) y SSID opcional de 0 a 15; ni NOCALL ni N0CALL.
        // La regla comun a todos los equipos (aprs_rules.c, de aprs-core); aqui, ya en mayusculas y sin nada alrededor.
        bool callFormat(const std::string& call) {
            for (char ch : call) if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-')) return false;
            return aprs_call_check(call.c_str(), APRS_SSID_AX25) == APRS_CALL_OK;
        }
        bool pathElement(const std::string& t) {            // alias o indicativo con SSID; en WIDEn-N, N <= n
            if (t.empty() || t.size() > 9) return false;
            const size_t dash = t.find('-');
            const std::string base = t.substr(0, dash);
            if (base.empty() || base.size() > 6) return false;
            for (char ch : base) if (!((ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))) return false;
            if (dash != std::string::npos) {
                long ssid;
                if (!parseLong(t.substr(dash + 1), ssid) || ssid < 0 || ssid > 15) return false;
                if (base.size() == 5 && base.compare(0, 4, "WIDE") == 0 && isdigit((unsigned char)base[4]) && ssid > base[4] - '0') return false;
            }
            return true;
        }
        bool pathOk(const std::string& path) {
            if (path.empty()) return true;
            size_t start = 0;
            int count = 0;
            while (start <= path.size()) {
                size_t end = path.find(',', start);
                if (end == std::string::npos) end = path.size();
                if (!pathElement(path.substr(start, end - start))) return false;
                if (++count > 8) return false;
                start = end + 1;
            }
            return true;
        }
        // La ruta de la baliza: bien escrita (lo de arriba) y que funcione segun la regla comun: ni RELAY, WIDE o TRACE del
        // paradigma antiguo, ni WIDE2 sin saltos, ni elementos de APRS-IS (TCPIP, qAR)
        bool beaconPathOk(const std::string& path) {
            if (!pathOk(path)) return false;
            aprs_path_t r;
            aprs_path_check(path.c_str(), APRS_MEDIUM_LORA, &r);
            return r.level != APRS_PATH_BAD;
        }
        bool printable(const std::string& s) {
            for (char ch : s) if ((unsigned char)ch < 0x20 || (unsigned char)ch > 0x7E) return false;
            return true;
        }
    }

    std::string serialize(const Config& c) {
        std::string o;
        auto put = [&](const char* k, const std::string& v) { o += k; o += '='; o += v; o += '\n'; };
        put("callsign", c.callsign);
        put("validated", c.validated);
        put("dmrid", num((long)c.dmrId));
        put("lat", num(c.lat, 8));
        put("lon", num(c.lon, 8));
        put("comment", c.comment);
        put("path", c.beaconPath);
        put("beacon", num((long)c.beaconMin));
        put("symbol", c.symAuto ? "auto" : c.symbol);
        put("freq", num(c.freqHz));
        put("sf", num((long)c.sf));
        put("cr", num((long)c.cr));
        put("bw", num(c.bwHz));
        put("power", num((long)c.power));
        put("ppm", num(c.ppm, 3));
        put("tcxo", num(c.tcxoV, 1));
        put("region", num((long)c.region));
        put("mode", num((long)c.mode));
        put("maxn", num((long)c.maxN));
        put("direct", c.directOnly ? "1" : "0");
        put("trap", c.trapExcess ? "1" : "0");
        put("aliases", c.aliases);
        put("dupe", num((long)c.dupeSec));
        put("limit", num((long)c.perMinute));
        put("cad", c.cad ? "1" : "0");
        put("wdt", c.wdt ? "1" : "0");
        put("rxwd", num((long)c.rxwdMin));
        put("sleep", c.sleep ? "1" : "0");
        return o;
    }

    bool set(Config& c, const std::string& keyIn, const std::string& valueIn, std::string& error) {
        const std::string key = lower(trim(keyIn));
        std::string value = trim(valueIn);
        long n = 0; double d = 0; bool b = false;
        error.clear();
        auto range = [&](long lo, long hi) {
            if (!parseLong(value, n) || n < lo || n > hi) { error = "value must be a number from " + num(lo) + " to " + num(hi); return false; }
            return true;
        };
        if (key == "callsign") {
            value = AprsGate::upper(value);
            if (!callFormat(value)) { error = "not a callsign: 3 to 6 letters and digits and an optional SSID from -0 to -15"; return false; }
            c.callsign = value;
        } else if (key == "validated") {
            value = AprsGate::upper(value);
            if (!value.empty() && !callFormat(value)) { error = "not a callsign"; return false; }
            c.validated = value.substr(0, value.find('-'));
        } else if (key == "dmrid") {
            if (!range(0, 99999999L)) return false;
            c.dmrId = (uint32_t)n;
        } else if (key == "lat") {
            if (!parseDouble(value, d) || d < -90 || d > 90) { error = "latitude in decimal degrees, -90 to 90 (south negative)"; return false; }
            c.lat = d;
        } else if (key == "lon") {
            if (!parseDouble(value, d) || d < -180 || d > 180) { error = "longitude in decimal degrees, -180 to 180 (west negative)"; return false; }
            c.lon = d;
        } else if (key == "comment") {
            if (value.size() > 43 || !printable(value)) { error = "comment: up to 43 printable ASCII characters"; return false; }
            c.comment = value;
        } else if (key == "path") {
            value = AprsGate::upper(value);
            if (!beaconPathOk(value)) { error = "path: WIDE2-1 or callsigns separated by commas, or empty (in WIDEn-N, N from 1 to n; RELAY, WIDE and TRACE are no longer repeated)"; return false; }
            c.beaconPath = value;
        } else if (key == "beacon") {
            if (!range(0, 1440)) return false;
            if (n != 0 && n < 10) { error = "beacon interval: 0 (off) or 10 to 1440 minutes"; return false; }
            c.beaconMin = (int)n;
        } else if (key == "symbol") {
            if (lower(value) == "auto") { c.symAuto = true; }
            else {
                if (value.size() != 2 || !printable(value)) { error = "symbol: auto, or table / overlay plus symbol (two characters, e.g. L#)"; return false; }
                const char t = value[0];
                if (!(t == '/' || t == '\\' || (t >= 'A' && t <= 'Z') || (t >= '0' && t <= '9'))) { error = "symbol table must be /, \\, a capital letter or a digit"; return false; }
                c.symAuto = false; c.symbol = value;
            }
        } else if (key == "freq") {
            if (!parseDouble(value, d)) { error = "frequency in Hz or MHz"; return false; }
            if (d < 2000.0) d *= 1e6;                                                   // dada en MHz
            if (d < 150e6 || d > 960e6) { error = "frequency outside the SX126x range (150 to 960 MHz)"; return false; }
            c.freqHz = lround(d);
        } else if (key == "sf") {
            if (!range(7, 12)) return false;
            c.sf = (int)n;
        } else if (key == "cr") {
            if (!range(5, 8)) return false;
            c.cr = (int)n;
        } else if (key == "bw") {
            if (!parseLong(value, n) || !(n == 62500 || n == 125000 || n == 250000 || n == 500000)) { error = "bandwidth: 62500, 125000, 250000 or 500000 Hz"; return false; }
            c.bwHz = n;
        } else if (key == "power") {
            if (!range(-9, 22)) return false;
            c.power = (int)n;
        } else if (key == "ppm") {
            if (!parseDouble(value, d) || d < -50 || d > 50) { error = "ppm: -50 to 50"; return false; }
            c.ppm = d;
        } else if (key == "tcxo") {
            if (!parseDouble(value, d) || d < 0 || d > 3.3) { error = "tcxo voltage: 0 (crystal) or 1.6 to 3.3"; return false; }
            c.tcxoV = d;
        } else if (key == "region") {
            if (!range(0, 3)) return false;
            c.region = (int)n;
        } else if (key == "mode") {
            if (!range(0, 3)) return false;
            c.mode = (int)n;
        } else if (key == "maxn") {
            if (!range(1, 7)) return false;
            c.maxN = (int)n;
        } else if (key == "direct") {
            if (!parseBool(value, b)) { error = "on or off"; return false; }
            c.directOnly = b;
        } else if (key == "trap") {
            if (!parseBool(value, b)) { error = "on or off"; return false; }
            c.trapExcess = b;
        } else if (key == "aliases") {
            value = AprsGate::upper(value);
            if (!pathOk(value)) { error = "aliases: names of up to 6 letters and digits separated by commas"; return false; }
            c.aliases = value;
        } else if (key == "dupe") {
            if (!range(5, 300)) return false;
            c.dupeSec = (int)n;
        } else if (key == "limit") {
            if (!range(0, 120)) return false;
            c.perMinute = (int)n;
        } else if (key == "cad") {
            if (!parseBool(value, b)) { error = "on or off"; return false; }
            c.cad = b;
        } else if (key == "wdt") {
            if (!parseBool(value, b)) { error = "on or off"; return false; }
            c.wdt = b;
        } else if (key == "rxwd") {
            if (!parseLong(value, n) || (n != 0 && (n < 10 || n > 1440))) { error = "rxwd: 0 (never) or 10 to 1440 minutes"; return false; }
            c.rxwdMin = (int)n;
        } else if (key == "sleep") {
            if (!parseBool(value, b)) { error = "on or off"; return false; }
            c.sleep = b;
        } else {
            error = "unknown setting";
            return false;
        }
        return true;
    }

    void load(Config& c, const std::string& text) {
        size_t start = 0;
        std::string error;
        while (start < text.size()) {
            size_t end = text.find('\n', start);
            if (end == std::string::npos) end = text.size();
            const std::string line = text.substr(start, end - start);
            const size_t eq = line.find('=');
            if (eq != std::string::npos && !line.empty() && line[0] != '#') set(c, line.substr(0, eq), line.substr(eq + 1), error);
            start = end + 1;
        }
    }

    bool hasPosition(const Config& c) { return !(fabs(c.lat) < 0.001 && fabs(c.lon) < 0.001); }

    int region(const Config& c) {
        if (c.region >= 1 && c.region <= 3) return c.region;
        return hasPosition(c) ? IARU_Plan::regionAt((float)c.lat, (float)c.lon) : 1;
    }

    bool callsignOk(const Config& c) { return callFormat(c.callsign); }
    bool validated(const Config& c)  { return AprsIs::callsignValidated(c.callsign, c.validated, c.dmrId); }
    bool mayTransmit(const Config& c) { return callsignOk(c) && validated(c); }

    std::vector<std::string> problems(const Config& c) {
        std::vector<std::string> out;
        if (!callsignOk(c)) out.push_back("ERROR callsign is NOCALL or not valid: the node only receives");
        else if (!validated(c)) out.push_back("ERROR callsign not validated with DMR ID / CCS7: the node only receives (set validated and dmrid, or use the web configurator)");
        if (!hasPosition(c) && c.beaconMin > 0) out.push_back("WARN no position (lat / lon): no beacon is sent");
        const int r = region(c);
        const int warn = IARU_Plan::txWarning(r, c.freqHz);
        if (warn == IARU_Plan::WARN_OUTSIDE) out.push_back("WARN frequency outside the amateur band of IARU Region " + num((long)r) + " (national rules prevail)");
        else if (warn == IARU_Plan::WARN_BEACON) out.push_back("WARN frequency inside a beacon segment: do not transmit there");
        else if (warn == IARU_Plan::WARN_SATELLITE) out.push_back("WARN frequency inside the 435-438 MHz satellite segment");
        if (c.region >= 1 && c.region <= 3 && hasPosition(c) && IARU_Plan::regionAt((float)c.lat, (float)c.lon) != c.region)
            out.push_back("WARN the position is in another IARU region than the one selected");
        if (c.mode == AprsGate::DIGI_OFF) out.push_back("WARN digipeater mode is 0 (off)");
        if (c.maxN > 2) out.push_back("WARN WIDEn-N above 2 loads a slow LoRa channel");
        aprs_path_t path;
        aprs_path_check(c.beaconPath.c_str(), APRS_MEDIUM_LORA, &path);
        if (path.level == APRS_PATH_BAD) out.push_back("WARN the beacon path does not work: no digipeater repeats it");
        else if (path.level == APRS_PATH_WARN) out.push_back("WARN the beacon path asks for " + num((long)path.hops) + " hops: a fixed LoRa station needs WIDE2-1 or none");
        if (c.beaconMin > 0 && c.beaconMin < 15) out.push_back("WARN a fixed station should not beacon more often than every 15 minutes");
        return out;
    }

    std::string autoSymbol(const Config& c) {
        if (c.mode == AprsGate::DIGI_FILLIN) return "1#";               // relleno WIDE1-1
        return c.trapExcess ? "L#" : "/#";                              // digipeater WIDEn-N limitado / digipeater generico
    }
    std::string symbolInUse(const Config& c) { return c.symAuto || c.symbol.size() != 2 ? autoSymbol(c) : c.symbol; }

    std::string positionField(double lat, double lon, char table, char symbol) {
        const char ns = lat < 0 ? 'S' : 'N', ew = lon < 0 ? 'W' : 'E';
        lat = fabs(lat); lon = fabs(lon);
        long latHund = lround(lat * 6000.0), lonHund = lround(lon * 6000.0);            // centesimas de minuto
        if (latHund > 90L * 6000L) latHund = 90L * 6000L;
        if (lonHund > 180L * 6000L) lonHund = 180L * 6000L;
        char b[32];
        snprintf(b, sizeof(b), "%02ld%02ld.%02ld%c%c%03ld%02ld.%02ld%c%c",
                 latHund / 6000, (latHund % 6000) / 100, latHund % 100, ns, table,
                 lonHund / 6000, (lonHund % 6000) / 100, lonHund % 100, ew, symbol);
        return b;
    }

    std::string beacon(const Config& c, const std::string& tocall) {
        if (!callsignOk(c) || !hasPosition(c)) return "";
        const std::string sym = symbolInUse(c);
        std::string p = c.callsign + ">" + tocall;
        if (!c.beaconPath.empty()) p += "," + c.beaconPath;
        p += ":!" + positionField(c.lat, c.lon, sym[0], sym[1]) + c.comment;
        return p;
    }

    AprsGate::DigiConfig digiConfig(const Config& c) {
        AprsGate::DigiConfig d;
        d.mycall     = c.callsign;
        d.mode       = c.mode;
        d.maxN       = c.maxN;
        d.directOnly = c.directOnly;
        d.trapExcess = c.trapExcess;
        size_t start = 0;
        while (start < c.aliases.size()) {
            size_t end = c.aliases.find(',', start);
            if (end == std::string::npos) end = c.aliases.size();
            if (end > start) d.aliases.push_back(c.aliases.substr(start, end - start));
            start = end + 1;
        }
        return d;
    }

    std::string Engine::onPacket(const Config& c, const std::string& tnc2, uint32_t nowMs, const char** why) {
        const char* dummy;
        if (!why) why = &dummy;
        stats.rx++;
        const AprsGate::Packet in = AprsGate::parse(tnc2);
        if (!in.valid) { stats.invalid++; *why = "not a valid packet"; return ""; }
        if (!mayTransmit(c)) { *why = "callsign not validated: receive only"; return ""; }
        std::string out;
        const AprsGate::DigiResult r = AprsGate::digipeat(in, digiConfig(c), out);
        if (r != AprsGate::DIGI_REPEAT) { stats.notForMe++; *why = AprsGate::digiResultText(r); return ""; }
        if (dupes.check(AprsGate::dupeKey(in), nowMs, (uint32_t)c.dupeSec * 1000UL)) { stats.dupes++; *why = "duplicate"; return ""; }
        if (!limiter.allow(nowMs, c.perMinute)) { stats.limited++; *why = "over the per-minute limit"; return ""; }
        stats.repeated++;
        *why = "repeated";
        return out;
    }

    bool Engine::beaconDue(const Config& c, uint32_t nowMs) const {
        if (c.beaconMin <= 0 || !hasPosition(c) || !mayTransmit(c)) return false;
        if (!beaconEver) return nowMs >= 15000UL;                       // la primera, a los 15 s de arrancar
        return nowMs - lastBeaconMs >= (uint32_t)c.beaconMin * 60000UL;
    }

    std::string command(Config& c, Engine& e, const std::string& lineIn, Action& action, const char* version) {
        const std::string line = trim(lineIn);
        if (line.empty()) return "";
        const size_t sp = line.find_first_of(" \t");
        const std::string cmd = lower(line.substr(0, sp));
        const std::string rest = sp == std::string::npos ? "" : trim(line.substr(sp + 1));
        std::string o;
        auto status = [&]() {
            const std::vector<std::string> p = problems(c);
            if (p.empty()) o += "OK ready to digipeat\n";
            for (const std::string& s : p) { o += s; o += '\n'; }
        };
        if (cmd == "help" || cmd == "?") {
            o = "APRS LoRa+ Digi commands:\n"
                "  show                 settings and what needs attention\n"
                "  set <name> <value>   change a setting (see the names with show)\n"
                "  save                 store the settings and restart the radio\n"
                "  status               counters and state\n"
                "  beacon               send the position beacon now\n"
                "  carrier [seconds]    unmodulated carrier for frequency calibration (1 to 30 s)\n"
                "  factory              back to the factory settings\n"
                "  reboot               restart\n"
                "Settings: callsign validated dmrid lat lon comment path beacon symbol freq sf cr bw power ppm tcxo region\n"
                "          mode (0 off, 1 fill-in WIDE1-1, 2 WIDEn-N, 3 own callsign and aliases only) maxn direct trap aliases dupe limit cad\n"
                "          wdt (watchdog, takes effect after reboot) rxwd (minutes of silence before the radio is restarted, 0 never) sleep (CPU sleeps between packets)\n";
        } else if (cmd == "show") {
            o = serialize(c);
            o += "# symbol in use: " + symbolInUse(c) + ", IARU region in use: " + num((long)region(c)) + "\n";
            status();
        } else if (cmd == "set") {
            const size_t sp2 = rest.find_first_of(" \t=");
            const std::string key = rest.substr(0, sp2);
            const std::string value = sp2 == std::string::npos ? "" : trim(rest.substr(sp2 + 1));
            std::string error;
            if (key.empty()) o = "ERROR usage: set <name> <value>\n";
            else if (set(c, key, value, error)) o = "OK " + lower(key) + " set (not stored yet: save)\n";
            else o = "ERROR " + error + "\n";
        } else if (cmd == "save") {
            action.save = true; action.radio = true;
            o = "OK settings stored\n";
            status();
        } else if (cmd == "status") {
            o = std::string("APRS LoRa+ Digi ") + version + " " + c.callsign + "\n";
            o += "rx=" + num((long)e.stats.rx) + " repeated=" + num((long)e.stats.repeated) + " duplicates=" + num((long)e.stats.dupes) +
                 " limited=" + num((long)e.stats.limited) + " not-for-me=" + num((long)e.stats.notForMe) + " invalid=" + num((long)e.stats.invalid) +
                 " beacons=" + num((long)e.stats.beacons) + "\n";
            action.state = true;
            status();
        } else if (cmd == "beacon") {
            if (!mayTransmit(c)) o = "ERROR callsign not validated: the node only receives\n";
            else if (!hasPosition(c)) o = "ERROR no position: set lat and lon\n";
            else { action.beaconNow = true; o = "OK beacon queued\n"; }
        } else if (cmd == "carrier") {
            long s = 10;
            if (!rest.empty() && (!parseLong(rest, s) || s < 1 || s > 30)) o = "ERROR seconds from 1 to 30\n";
            else if (!mayTransmit(c)) o = "ERROR callsign not validated: the node only receives\n";
            else { action.carrierS = (int)s; o = "OK carrier for " + num(s) + " s on " + num(c.freqHz) + " Hz (plus the ppm correction)\n"; }
        } else if (cmd == "factory") {
            c = Config();
            action.factory = true; action.save = true; action.radio = true;
            o = "OK factory settings stored\n";
        } else if (cmd == "reboot") {
            action.reboot = true;
            o = "OK restarting\n";
        } else {
            o = "ERROR unknown command (help)\n";
        }
        return o;
    }
}

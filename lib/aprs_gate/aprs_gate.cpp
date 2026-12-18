/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Motor de digipeater e iGate APRS (ver aprs_gate.h).
 */
#include "aprs_gate.h"
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

namespace AprsGate {

    static const size_t MAX_PATH = 8;           // AX.25: 8 repetidores como mucho

    std::string upper(const std::string& s) {
        std::string r(s);
        for (size_t i = 0; i < r.size(); i++) r[i] = (char)toupper((unsigned char)r[i]);
        return r;
    }

    static std::string bare(const std::string& e) {         // elemento de ruta sin el "*"
        return (!e.empty() && e[e.size() - 1] == '*') ? e.substr(0, e.size() - 1) : e;
    }
    static bool starred(const std::string& e) { return !e.empty() && e[e.size() - 1] == '*'; }

    static bool validAddress(const std::string& a) {
        if (a.empty() || a.size() > 9) return false;
        for (size_t i = 0; i < a.size(); i++) {
            const unsigned char c = (unsigned char)a[i];
            if (!isalnum(c) && c != '-') return false;
        }
        return true;
    }

    Packet parse(const std::string& tnc2) {
        Packet p;
        const size_t gt = tnc2.find('>');
        const size_t colon = tnc2.find(':');
        if (gt == std::string::npos || colon == std::string::npos || gt == 0 || colon < gt + 2) return p;
        p.src = tnc2.substr(0, gt);                   // el paquete se conserva tal cual: las comparaciones son las que ignoran mayusculas
        const std::string header = tnc2.substr(gt + 1, colon - gt - 1);
        p.info = tnc2.substr(colon + 1);
        size_t start = 0;
        bool first = true;
        while (start <= header.size()) {
            size_t comma = header.find(',', start);
            if (comma == std::string::npos) comma = header.size();
            const std::string tok = header.substr(start, comma - start);
            if (tok.empty()) return p;
            if (first) { p.dst = tok; first = false; }
            else p.path.push_back(tok);
            start = comma + 1;
        }
        if (!validAddress(p.src) || !validAddress(p.dst) || p.info.empty()) return p;
        for (size_t i = 0; i < p.path.size(); i++) if (!validAddress(bare(p.path[i]))) return p;
        p.valid = true;
        return p;
    }

    int Packet::firstUnused() const {
        int last = -1;
        for (size_t i = 0; i < path.size(); i++) if (starred(path[i])) last = (int)i;
        return last + 1;
    }
    int Packet::usedHops() const { return firstUnused(); }

    bool Packet::pathHas(const char* token) const {
        for (size_t i = 0; i < path.size(); i++) if (upper(bare(path[i])) == token) return true;
        return false;
    }

    std::string Packet::str() const {
        std::string r = src + ">" + dst;
        for (size_t i = 0; i < path.size(); i++) { r += ","; r += path[i]; }
        r += ":";
        r += info;
        return r;
    }

    uint32_t dupeKey(const Packet& p) {
        std::string info = p.info;
        while (!info.empty() && (info[info.size() - 1] == ' ' || info[info.size() - 1] == '\r' || info[info.size() - 1] == '\n')) info.erase(info.size() - 1);
        uint32_t h = 2166136261u;                           // FNV-1a
        // Origen, destino sin SSID e informacion; la ruta no cuenta (algoritmo de digipeater de WB2OSZ, 5.3)
        const std::string parts[3] = { upper(p.src), upper(p.dst.substr(0, p.dst.find('-'))), info };
        for (int k = 0; k < 3; k++) {
            for (size_t i = 0; i < parts[k].size(); i++) { h ^= (uint8_t)parts[k][i]; h *= 16777619u; }
            h ^= 0xFF; h *= 16777619u;
        }
        return h ? h : 1;
    }

    // ---- digipeater ---------------------------------------------------------------------------------------------------

    // "WIDE2-1" con base "WIDE" -> n = 2, N = 1. Devuelve false si el elemento no es base + digito (+ -digito)
    static bool splitNN(const std::string& e, const std::string& base, int& n, int& N) {
        if (e.size() < base.size() + 1 || e.compare(0, base.size(), base) != 0) return false;
        const std::string rest = e.substr(base.size());
        if (!isdigit((unsigned char)rest[0])) return false;
        n = rest[0] - '0';
        if (rest.size() == 1) { N = 0; return true; }       // WIDE2 (sin SSID): ya gastado
        if (rest[1] != '-' || rest.size() < 3 || rest.size() > 4) return false;
        for (size_t i = 2; i < rest.size(); i++) if (!isdigit((unsigned char)rest[i])) return false;
        N = atoi(rest.c_str() + 2);
        return true;
    }

    const char* digiResultText(DigiResult r) {
        switch (r) {
            case DIGI_REPEAT:       return "repeat";
            case DIGI_NO_OFF:       return "digi off";
            case DIGI_NO_OWN:       return "own packet";
            case DIGI_NO_PATH:      return "path used up";
            case DIGI_NO_MODE:      return "not for this mode";
            case DIGI_NO_NOTDIRECT: return "not heard direct";
            case DIGI_NO_EXCESS:    return "excessive path";
            default:                return "invalid";
        }
    }

    DigiResult digipeat(const Packet& in, const DigiConfig& cfg, std::string& out) {
        out.clear();
        if (cfg.mode == DIGI_OFF) return DIGI_NO_OFF;
        if (!in.valid || cfg.mycall.empty()) return DIGI_NO_INVALID;
        const std::string me = upper(cfg.mycall);
        auto isMe = [&](const std::string& call) {          // el indicativo con el que se firma o cualquier otro propio
            const std::string u = upper(call);
            if (u == me) return true;
            for (size_t k = 0; k < cfg.owncalls.size(); k++) if (!cfg.owncalls[k].empty() && u == upper(cfg.owncalls[k])) return true;
            return false;
        };
        if (isMe(in.src)) return DIGI_NO_OWN;
        const int idx = in.firstUnused();
        for (int i = 0; i < idx; i++) if (isMe(bare(in.path[i]))) return DIGI_NO_OWN;               // ya paso por aqui
        if (idx >= (int)in.path.size()) return DIGI_NO_PATH;

        Packet p = in;
        const std::string el = upper(p.path[idx]);
        bool substitute = isMe(el);                         // me nombran: se sustituye siempre
        for (size_t a = 0; a < cfg.aliases.size() && !substitute; a++) if (el == upper(cfg.aliases[a])) substitute = true;
        if (substitute) {
            p.path[idx] = me + "*";
        } else {
            if (cfg.mode == DIGI_OWNCALL) return DIGI_NO_MODE;
            int n = 0, N = 0;
            bool isNN = splitNN(el, "WIDE", n, N);
            for (size_t a = 0; a < cfg.aliases.size() && !isNN; a++) isNN = splitNN(el, upper(cfg.aliases[a]), n, N);
            if (!isNN) return DIGI_NO_PATH;
            if (N == 0) return DIGI_NO_PATH;                // WIDEn sin saltos: gastado
            const bool excess = (n < 1 || n > 7 || N > 7 || n > cfg.maxN || N > cfg.maxN);   // por encima del maximo configurado
            if (cfg.mode == DIGI_FILLIN) {
                if (!(n == 1 && N == 1)) return DIGI_NO_MODE;                           // relleno: solo WIDE1-1
                if (cfg.directOnly && idx != 0) return DIGI_NO_NOTDIRECT;
                p.path[idx] = me + "*";
            } else if (excess) {
                if (!cfg.trapExcess) return DIGI_NO_EXCESS;
                p.path.resize(idx + 1);                                                  // un salto y la ruta queda gastada
                p.path[idx] = me + "*";
            } else if (N == 1) {
                p.path[idx] = me + "*";
            } else {
                char rest[24];
                snprintf(rest, sizeof(rest), "%d-%d", n, N - 1);
                const std::string base = el.substr(0, el.size() - (N > 9 ? 4 : 3));     // "WIDE" o el alias
                p.path[idx] = base + rest;
                if (p.path.size() < MAX_PATH) p.path.insert(p.path.begin() + idx, me + "*");   // sin sitio: solo se descuenta
            }
        }
        // solo el ultimo elemento gastado lleva "*"
        const int last = p.firstUnused() - 1;
        for (int i = 0; i < last; i++) p.path[i] = bare(p.path[i]);
        out = p.str();
        return DIGI_REPEAT;
    }

    DigiResult crossDigipeat(const Packet& in, const DigiConfig& cfg, std::string& out) {
        const DigiResult r = digipeat(in, cfg, out);
        if (r == DIGI_REPEAT) return r;
        if (r != DIGI_NO_PATH && r != DIGI_NO_MODE && r != DIGI_NO_NOTDIRECT) return r;     // apagado, propio, no valido o ruta abusiva
        if (cfg.mode == DIGI_OWNCALL) return r;                                             // solo si lo nombran
        Packet p = in;
        const int used = p.firstUnused();
        if (used >= (int)MAX_PATH) return DIGI_NO_PATH;                                     // no cabe la firma
        p.path.resize(used);
        for (int i = 0; i < used; i++) p.path[i] = bare(p.path[i]);
        p.path.push_back(upper(cfg.mycall) + "*");
        out = p.str();
        return DIGI_REPEAT;
    }

    // ---- duplicados ---------------------------------------------------------------------------------------------------

    bool DupeCache::seen(uint32_t key, uint32_t nowMs, uint32_t windowMs) const {
        for (size_t i = 0; i < entries.size(); i++)
            if (entries[i].used && entries[i].key == key && (uint32_t)(nowMs - entries[i].t) < windowMs) return true;
        return false;
    }
    void DupeCache::add(uint32_t key, uint32_t nowMs) {
        if (entries.empty()) return;
        for (size_t i = 0; i < entries.size(); i++)
            if (entries[i].used && entries[i].key == key) { entries[i].t = nowMs; return; }
        entries[next].key = key; entries[next].t = nowMs; entries[next].used = true;
        next = (next + 1) % entries.size();
    }
    bool DupeCache::check(uint32_t key, uint32_t nowMs, uint32_t windowMs) {
        if (seen(key, nowMs, windowMs)) return true;
        add(key, nowMs);
        return false;
    }

    // ---- viscoso ------------------------------------------------------------------------------------------------------

    bool ViscousQueue::pending(uint32_t key) const {
        for (size_t i = 0; i < items.size(); i++) if (items[i].used && items[i].key == key) return true;
        return false;
    }
    bool ViscousQueue::hold(uint32_t key, const std::string& packet, uint32_t nowMs, uint32_t delayMs) {
        if (pending(key)) return true;
        for (size_t i = 0; i < items.size(); i++) {
            if (!items[i].used) { items[i].used = true; items[i].key = key; items[i].packet = packet; items[i].due = nowMs + delayMs; return true; }
        }
        return false;
    }
    bool ViscousQueue::cancel(uint32_t key) {
        for (size_t i = 0; i < items.size(); i++) {
            if (items[i].used && items[i].key == key) { items[i].used = false; items[i].packet.clear(); return true; }
        }
        return false;
    }
    bool ViscousQueue::pop(uint32_t nowMs, std::string& packet) {
        for (size_t i = 0; i < items.size(); i++) {
            if (items[i].used && (int32_t)(nowMs - items[i].due) >= 0) {
                packet = items[i].packet;
                items[i].used = false; items[i].packet.clear();
                return true;
            }
        }
        return false;
    }

    // ---- limites ------------------------------------------------------------------------------------------------------

    bool RateLimiter::allow(uint32_t nowMs, int perMinute) {
        if (perMinute <= 0) return true;
        int recent = 0;
        int freeSlot = -1, oldest = 0;
        for (size_t i = 0; i < times.size(); i++) {
            if (used[i] && (uint32_t)(nowMs - times[i]) < 60000u) recent++;
            else { used[i] = false; if (freeSlot < 0) freeSlot = (int)i; }
            if (used[i] && (uint32_t)(nowMs - times[i]) > (uint32_t)(nowMs - times[oldest])) oldest = (int)i;
        }
        if (recent >= perMinute) return false;
        if (freeSlot < 0) freeSlot = oldest;                // mas emisiones por minuto que casillas: se pisa la mas antigua
        times[freeSlot] = nowMs; used[freeSlot] = true;
        return true;
    }

    static uint32_t strHash(const std::string& s) {
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < s.size(); i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
        return h ? h : 1;
    }

    bool SourceLimiter::allow(const std::string& src, uint32_t nowMs, int perMinute) {
        if (perMinute <= 0 || entries.empty()) return true;
        const uint32_t h = strHash(upper(src));
        int freeSlot = -1, oldest = 0;
        for (size_t i = 0; i < entries.size(); i++) {
            Entry& e = entries[i];
            if (e.used && (uint32_t)(nowMs - e.windowStart) >= 60000u) e.used = false;
            if (e.used && e.hash == h) {
                if (e.count >= perMinute) return false;
                e.count++;
                return true;
            }
            if (!e.used && freeSlot < 0) freeSlot = (int)i;
            if (e.used && (uint32_t)(nowMs - e.windowStart) > (uint32_t)(nowMs - entries[oldest].windowStart)) oldest = (int)i;
        }
        Entry& e = entries[freeSlot >= 0 ? freeSlot : oldest];
        e.used = true; e.hash = h; e.windowStart = nowMs; e.count = 1;
        return true;
    }

    // ---- oidas --------------------------------------------------------------------------------------------------------

    void HeardTable::heard(const std::string& call, int hops, uint32_t nowMs) {
        if (entries.empty()) return;
        const std::string c = upper(call);
        int freeSlot = -1, oldest = 0;
        for (size_t i = 0; i < entries.size(); i++) {
            Entry& e = entries[i];
            if (e.used && e.call == c) {
                // se queda con la mejor escucha reciente: una en directo no la pisa una copia repetida que llega despues
                if (hops <= e.hops || (uint32_t)(nowMs - e.t) > 60000u) e.hops = hops;
                e.t = nowMs;
                return;
            }
            if (!e.used && freeSlot < 0) freeSlot = (int)i;
            if (e.used && (uint32_t)(nowMs - e.t) > (uint32_t)(nowMs - entries[oldest].t)) oldest = (int)i;
        }
        Entry& e = entries[freeSlot >= 0 ? freeSlot : oldest];
        e.used = true; e.call = c; e.t = nowMs; e.hops = hops;
    }
    bool HeardTable::recently(const std::string& call, uint32_t nowMs, uint32_t windowMs, int maxHops) const {
        const std::string c = upper(call);
        for (size_t i = 0; i < entries.size(); i++) {
            const Entry& e = entries[i];
            if (e.used && e.call == c) return (uint32_t)(nowMs - e.t) < windowMs && (maxHops < 0 || e.hops <= maxHops);
        }
        return false;
    }
    size_t HeardTable::count(uint32_t nowMs, uint32_t windowMs) const {
        size_t n = 0;
        for (size_t i = 0; i < entries.size(); i++) if (entries[i].used && (uint32_t)(nowMs - entries[i].t) < windowMs) n++;
        return n;
    }

    // ---- iGate --------------------------------------------------------------------------------------------------------

    const char* gateResultText(GateResult r) {
        switch (r) {
            case GATE_OK:           return "gated";
            case GATE_NO_PATH:      return "path forbids gating";
            case GATE_NO_QUERY:     return "generic query";
            case GATE_NO_OWN:       return "own packet";
            case GATE_NO_TYPE:      return "type not gated to RF";
            case GATE_NO_NOTHEARD:  return "addressee not heard on RF";
            case GATE_NO_LOCAL:     return "sender is on RF";
            case GATE_NO_RATE:      return "rate limit";
            default:                return "invalid";
        }
    }

    static bool forbidsGating(const Packet& p) {
        return p.pathHas("TCPIP") || p.pathHas("TCPXX") || p.pathHas("NOGATE") || p.pathHas("RFONLY");
    }

    GateResult rfToIs(const Packet& in, const std::string& mycall, bool txIgate, std::string& out) {
        out.clear();
        if (!in.valid) return GATE_NO_INVALID;
        Packet p = in;
        if (p.info[0] == '}') {                             // terceros: se sube el paquete interior, si no viene ya de Internet
            if (forbidsGating(p)) return GATE_NO_PATH;
            p = parse(p.info.substr(1));
            if (!p.valid) return GATE_NO_INVALID;
        }
        if (forbidsGating(p)) return GATE_NO_PATH;
        if (p.info[0] == '?') return GATE_NO_QUERY;
        const std::string me = upper(mycall);
        if (upper(p.src) == me) return GATE_NO_OWN;
        for (size_t i = 0; i < p.path.size(); i++) {        // no deberia venir con construccion q por radio
            const std::string e = upper(bare(p.path[i]));
            if (e.size() == 3 && e[0] == 'Q' && e[1] == 'A') return GATE_NO_PATH;
        }
        p.path.push_back(txIgate ? "qAR" : "qAO");
        p.path.push_back(me);
        out = p.str();
        return GATE_OK;
    }

    std::string messageAddressee(const Packet& p) {
        if (!p.valid || p.info.size() < 11 || p.info[0] != ':' || p.info[10] != ':') return "";
        std::string a = p.info.substr(1, 9);
        while (!a.empty() && a[a.size() - 1] == ' ') a.erase(a.size() - 1);
        return upper(a);
    }

    int micEStatus(const Packet& in) {
        if (!in.valid) return -1;
        if (in.info[0] == '}') return micEStatus(parse(in.info.substr(1)));
        const char t = in.info[0];
        if (t != '`' && t != '\'' && t != 0x1c && t != 0x1d) return -1;
        std::string d = in.dst;
        const size_t dash = d.find('-');
        if (dash != std::string::npos) d.erase(dash);
        if (d.size() != 6 || in.info.size() < 9) return -1;
        int bits = 0;
        bool custom = false, standard = false;
        for (int i = 0; i < 6; i++) {
            const char c = d[i];
            const bool digit = (c >= '0' && c <= '9');
            if (i < 3) {                                    // A, B, C: digito o L = 0; P..Z = 1 (estandar); A..K = 1 (personalizado)
                if (digit || c == 'L') bits <<= 1;
                else if (c >= 'P' && c <= 'Z') { bits = (bits << 1) | 1; standard = true; }
                else if (c >= 'A' && c <= 'K') { bits = (bits << 1) | 1; custom = true; }
                else return -1;
            } else if (!(digit || c == 'L' || (c >= 'P' && c <= 'Z'))) return -1;
        }
        if (custom && standard) return 9;                   // mezcla de estandar y personalizado: tipo desconocido
        if (custom) return bits == 0 ? 0 : 8;               // 000 es Emergency tambien en los personalizados
        return bits;                                        // 000 = Emergency ... 111 = Off Duty
    }

    const char* micEStatusText(int status) {
        static const char* const names[10] = { "Emergency", "Priority", "Special", "Committed", "Returning", "In Service", "En Route", "Off Duty", "Custom", "Unknown" };
        return (status >= 0 && status <= 9) ? names[status] : "";
    }

    bool stampPosition(std::string& packet, int hour, int minute, int second) {
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return false;
        const size_t colon = packet.find(':');
        if (colon == std::string::npos || colon + 1 >= packet.size()) return false;
        char& dti = packet[colon + 1];
        if (dti == '=') dti = '@';              // con mensajeria
        else if (dti == '!') dti = '/';         // sin mensajeria
        else return false;
        char stamp[8];
        snprintf(stamp, sizeof(stamp), "%02d%02d%02dh", hour, minute, second);
        packet.insert(colon + 2, stamp);
        return true;
    }

    std::string plainPosition(double lat, double lon, char symbolTable, char symbol, int ambiguity) {
        if (!(lat >= -90.0 && lat <= 90.0) || !(lon >= -180.0 && lon <= 180.0)) return "";
        long latC = lround(fabs(lat) * 6000.0), lonC = lround(fabs(lon) * 6000.0);     // centesimas de minuto: 59,996' no sale "60.00"
        if (latC > 90L * 6000L)  latC = 90L * 6000L;
        if (lonC > 180L * 6000L) lonC = 180L * 6000L;
        char la[10], lo[11];
        snprintf(la, sizeof(la), "%02ld%02ld.%02ld", latC / 6000, (latC % 6000) / 100, latC % 100);
        snprintf(lo, sizeof(lo), "%03ld%02ld.%02ld", lonC / 6000, (lonC % 6000) / 100, lonC % 100);
        if (ambiguity < 0) ambiguity = 0;
        if (ambiguity > 4) ambiguity = 4;
        static const int latDigit[4] = { 6, 5, 3, 2 }, lonDigit[4] = { 7, 6, 4, 3 };     // de la ultima cifra hacia atras, sin el punto
        for (int i = 0; i < ambiguity; i++) { la[latDigit[i]] = ' '; lo[lonDigit[i]] = ' '; }
        std::string out(la);
        out += lat < 0 ? 'S' : 'N';
        out += symbolTable;
        out += lo;
        out += lon < 0 ? 'W' : 'E';
        out += symbol;
        return out;
    }

    bool compressedToPlain(std::string& packet, int ambiguity) {
        const size_t colon = packet.find(':');
        if (colon == std::string::npos || packet.size() < colon + 2 + 13) return false;
        const char dti = packet[colon + 1];
        if (dti != '=' && dti != '!') return false;
        const char* c = packet.c_str() + colon + 2;         // tabla, YYYY, XXXX, simbolo, cs, T
        char table = c[0];
        const bool tableOk = table == '/' || table == '\\' || (table >= 'A' && table <= 'Z') || (table >= 'a' && table <= 'j');
        if (!tableOk) return false;                         // una cifra aqui es una posicion ya sin comprimir
        for (int i = 1; i <= 8; i++) if (c[i] < 33 || c[i] > 123) return false;
        if (table >= 'a' && table <= 'j') table = (char)('0' + (table - 'a'));      // en comprimido las cifras de superposicion viajan como a-j
        double y = 0, x = 0;
        for (int i = 1; i <= 4; i++) y = y * 91.0 + (c[i] - 33);
        for (int i = 5; i <= 8; i++) x = x * 91.0 + (c[i] - 33);
        const std::string plain = plainPosition(90.0 - y / 380926.0, -180.0 + x / 190463.0, table, c[9], ambiguity);
        if (plain.empty()) return false;
        packet.replace(colon + 2, 13, plain);
        return true;
    }

    bool timeBeaconDue(int mode, int cfgHour, int cfgMinute, int hour, int minute, int second, int& lastSlot) {
        if (mode != 1 && mode != 2) return false;
        if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) return false;
        const int slot = hour * 60 + minute;
        if (slot != lastSlot && lastSlot >= 0 && !(minute == cfgMinute && (mode == 1 || hour == cfgHour))) lastSlot = -1;   // otro minuto: listo para el siguiente
        if (minute != cfgMinute || (mode == 2 && hour != cfgHour)) return false;
        if (second > 9 || slot == lastSlot) return false;
        lastSlot = slot;
        return true;
    }

    const char* regionalServer(double lat, double lon) {
        if ((lat > -0.001 && lat < 0.001 && lon > -0.001 && lon < 0.001) || lat < -90 || lat > 90 || lon < -180 || lon > 180) return "rotate.aprs2.net";
        if (lat < 30 && (lon >= 160 || lon < -140) && !(lat > 15 && lon < -140 && lon > -165)) return "aunz.aprs2.net";  // Pacifico (Hawai queda en Norteamerica)
        if (lon < -32) return lat >= 13 ? "noam.aprs2.net" : "soam.aprs2.net";
        if (lon < 40) return "euro.aprs2.net";                                  // Europa, Africa, Canarias y Azores
        if (lon < 55 && lat < 12) return "euro.aprs2.net";                      // Africa oriental y Madagascar
        if (lon >= 110 && lat < -10) return "aunz.aprs2.net";                   // Australia
        return "asia.aprs2.net";
    }

    GateResult isToRf(const Packet& in, const IsToRfConfig& cfg, const HeardTable& heard, uint32_t nowMs, std::string& out) {
        out.clear();
        if (!in.valid) return GATE_NO_INVALID;
        const std::string me = upper(cfg.mycall);
        if (upper(in.src) == me) return GATE_NO_OWN;
        if (in.pathHas("TCPXX") || in.pathHas("NOGATE") || in.pathHas("RFONLY") || in.pathHas("QAX")) return GATE_NO_PATH;
        const std::string to = messageAddressee(in);
        if (!to.empty()) {
            if (!cfg.messages) return GATE_NO_TYPE;
            if (to == me) return GATE_NO_OWN;                                           // para mi: no se retransmite
            if (!heard.recently(to, nowMs, cfg.heardMs, cfg.maxHops)) return GATE_NO_NOTHEARD;
            if (heard.recently(in.src, nowMs, cfg.heardMs, -1)) return GATE_NO_LOCAL;   // el remitente esta en radio
        } else {
            const char t = in.info[0];
            const bool posOrObj = (t == '!' || t == '=' || t == '/' || t == '@' || t == ';' || t == ')' || t == '`' || t == '\'');
            if (!cfg.objects || !posOrObj) return GATE_NO_TYPE;
            if (heard.recently(in.src, nowMs, cfg.heardMs, -1)) return GATE_NO_LOCAL;
        }
        out = me + ">" + upper(cfg.tocall);
        if (!cfg.path.empty()) { out += ","; out += upper(cfg.path); }
        out += ":}" + in.src + ">" + in.dst + ",TCPIP," + me + "*:" + in.info;
        return GATE_OK;
    }

}

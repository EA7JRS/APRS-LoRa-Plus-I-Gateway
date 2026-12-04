/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Lector de los datagramas UDP de WSJT-X. Ver wsjtx_udp.h
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "wsjtx_udp.h"

namespace WsjtxUdp {

    // ---- flujo de Qt (QDataStream): enteros en big-endian; texto = longitud de 32 bits + bytes (0xFFFFFFFF = nulo)
    struct In {
        const uint8_t* p; size_t n, i = 0; bool bad = false;
        In(const uint8_t* d, size_t l) : p(d), n(l) {}
        bool need(size_t k) { if (bad || n - i < k) { bad = true; return false; } return true; }
        uint8_t  u8()  { if (!need(1)) return 0; return p[i++]; }
        uint32_t u32() { if (!need(4)) return 0; uint32_t v = ((uint32_t)p[i] << 24) | ((uint32_t)p[i+1] << 16) | ((uint32_t)p[i+2] << 8) | p[i+3]; i += 4; return v; }
        uint64_t u64() { const uint64_t hi = u32(); return (hi << 32) | u32(); }
        void     skip(size_t k) { if (need(k)) i += k; }
        std::string utf8() {
            const uint32_t l = u32();
            if (bad || l == 0xFFFFFFFFu) return "";
            if (l > 512 || !need(l)) { bad = true; return ""; }
            std::string s((const char*)p + i, l); i += l; return s;
        }
    };

    static std::vector<std::string> words(const std::string& s) {
        std::vector<std::string> w; std::string cur;
        for (char c : s) {
            if (c == ' ' || c == '\t' || c == ',' || c == ';') { if (!cur.empty()) { w.push_back(cur); cur.clear(); } }
            else cur += (char)toupper((unsigned char)c);
        }
        if (!cur.empty()) w.push_back(cur);
        return w;
    }

    bool isLocator4(const std::string& s) {
        return s.size() == 4 && s != "RR73" && s[0] >= 'A' && s[0] <= 'R' && s[1] >= 'A' && s[1] <= 'R' && isdigit((unsigned char)s[2]) && isdigit((unsigned char)s[3]);
    }

    static bool isLocator6(const std::string& s) {
        return s.size() == 6 && isLocator4(s.substr(0, 4)) && s[4] >= 'A' && s[4] <= 'X' && s[5] >= 'A' && s[5] <= 'X';
    }

    bool looksLikeCall(const std::string& in) {
        std::string s = in;
        if (s.size() >= 2 && s.front() == '<' && s.back() == '>') s = s.substr(1, s.size() - 2);    // indicativo con hash: <EA7JRS>
        if (s.size() < 3 || s.size() > 11 || isLocator4(s)) return false;
        bool digit = false, alpha = false;
        for (char c : s) {
            if (isdigit((unsigned char)c)) digit = true;
            else if (isupper((unsigned char)c)) alpha = true;
            else if (c != '/') return false;
        }
        return digit && alpha;
    }

    static std::string bare(const std::string& s) {
        return (s.size() >= 2 && s.front() == '<' && s.back() == '>') ? s.substr(1, s.size() - 2) : s;
    }

    bool parseMessage(const std::string& message, std::string& call, std::string& locator, int& powerDbm) {
        const std::vector<std::string> w = words(message);
        powerDbm = -1;
        if (w.size() < 2) return false;
        size_t li = w.size();                                   // el locator es la ultima palabra, o la penultima si detras va la potencia (WSPR / FST4W)
        if (isLocator4(w.back()) || isLocator6(w.back())) li = w.size() - 1;
        else if (w.size() >= 3 && (isLocator4(w[w.size() - 2]) || isLocator6(w[w.size() - 2]))) {
            char* end = nullptr;
            const long dbm = strtol(w.back().c_str(), &end, 10);
            if (*end != '\0' || dbm < 0 || dbm > 60) return false;
            powerDbm = (int)dbm;
            li = w.size() - 2;
        }
        if (li == w.size() || li == 0) return false;
        if (!looksLikeCall(w[li - 1])) return false;            // quien emite va justo antes de su locator
        call = bare(w[li - 1]);
        locator = w[li];
        return true;
    }

    static std::string base(const std::string& call) {
        // "EA7JRS/P" -> "EA7JRS"; "F/EA7JRS" -> "EA7JRS" (la parte mas larga)
        std::string best, cur;
        for (size_t i = 0; i <= call.size(); i++) {
            if (i == call.size() || call[i] == '/' || call[i] == '-') { if (cur.size() > best.size()) best = cur; cur.clear(); if (i < call.size() && call[i] == '-') break; }
            else cur += (char)toupper((unsigned char)call[i]);
        }
        return best;
    }

    bool inList(const std::string& call, const std::string& list) {
        const std::string b = base(call);
        if (b.empty()) return false;
        for (const std::string& w : words(list)) if (base(w) == b) return true;
        return false;
    }

    static std::string modeOf(const std::string& marker, const std::string& statusMode) {
        if (marker == "~") return "FT8";
        if (marker == "+") return "FT4";
        if (marker == "`") return statusMode == "FST4" ? "FST4" : "FST4W";
        if (!statusMode.empty()) return statusMode;
        return "WSJT";
    }

    bool Reader::feed(const uint8_t* data, size_t len, Spot& out) {
        In in(data, len);
        if (in.u32() != 0xADBCCBDAu) return false;
        const uint32_t schema = in.u32();
        if (in.bad || schema < 2 || schema > 3) return false;
        const uint32_t type = in.u32();
        in.utf8();                                              // id del programa
        if (in.bad) return false;
        count++;
        if (type == 1) {                                        // Status
            const uint64_t f = in.u64();
            const std::string m = in.utf8();
            if (!in.bad) { dial = f; statusMode = m; }
            return false;
        }
        if (type == 2) {                                        // Decode
            const bool isNew = in.u8() != 0;
            const uint32_t t = in.u32();
            const int32_t snr = (int32_t)in.u32();
            in.skip(8);                                         // delta de tiempo (double)
            const uint32_t df = in.u32();
            const std::string marker = in.utf8();
            const std::string message = in.utf8();
            if (in.bad || !isNew) return false;
            Spot s;
            if (!parseMessage(message, s.call, s.locator, s.powerDbm)) return false;
            s.mode = modeOf(marker, statusMode);
            if (s.powerDbm >= 0 && s.mode == "WSJT") s.mode = "FST4W";
            s.snr = snr; s.msOfDay = t;
            s.freqHz = dial ? dial + df : 0;
            out = s;
            return true;
        }
        if (type == 10) {                                       // WSPRDecode
            const bool isNew = in.u8() != 0;
            const uint32_t t = in.u32();
            const int32_t snr = (int32_t)in.u32();
            in.skip(8);
            const uint64_t f = in.u64();
            in.u32();                                           // deriva
            const std::string call = in.utf8();
            const std::string grid = in.utf8();
            const int32_t dbm = (int32_t)in.u32();
            if (in.bad || !isNew) return false;
            std::string g; for (char c : grid) g += (char)toupper((unsigned char)c);
            std::string c2; for (char c : call) c2 += (char)toupper((unsigned char)c);
            if (!(isLocator4(g) || isLocator6(g)) || !looksLikeCall(c2)) return false;
            Spot s;
            s.call = bare(c2); s.locator = g; s.mode = "WSPR"; s.snr = snr; s.freqHz = f; s.powerDbm = dbm; s.msOfDay = t;
            out = s;
            return true;
        }
        return false;
    }

}

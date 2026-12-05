/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Validacion del indicativo y reglas de la actualizacion automatica. Ver station_check.h
 */
#include <ctype.h>
#include <stdlib.h>
#include "station_check.h"

namespace StationCheck {

    static std::string trimUpper(const std::string& s) {
        size_t a = 0, b = s.size();
        while (a < b && isspace((unsigned char)s[a])) a++;
        while (b > a && isspace((unsigned char)s[b - 1])) b--;
        std::string out = s.substr(a, b - a);
        for (char& c : out) c = (char)toupper((unsigned char)c);
        return out;
    }

    // ^([A-Z]{1,2}|[0-9][A-Z]|[A-Z][0-9])[0-9][A-Z0-9]{0,3}[A-Z]$  (la misma expresion que la WebUI y la app)
    static bool matchFrom(const std::string& b, size_t prefixLen) {
        if (b.size() < prefixLen + 2) return false;
        if (!isdigit((unsigned char)b[prefixLen])) return false;            // la cifra del distrito
        const size_t rest = b.size() - prefixLen - 1;                       // lo que queda: 0 a 3 alfanumericos y una letra final
        if (rest < 1 || rest > 4) return false;
        if (!isupper((unsigned char)b.back())) return false;
        for (size_t i = prefixLen + 1; i + 1 < b.size(); i++) if (!isalnum((unsigned char)b[i])) return false;
        return true;
    }

    std::string amateurBase(const std::string& callsign) {
        std::string b = trimUpper(callsign);
        const size_t dash = b.find('-');
        if (dash != std::string::npos) b = b.substr(0, dash);
        if (b == "N0CALL" || b == "NOCALL" || b.size() < 3) return "";
        for (char c : b) if (!isalnum((unsigned char)c)) return "";
        const bool l0 = isupper((unsigned char)b[0]), d0 = isdigit((unsigned char)b[0]);
        const bool l1 = isupper((unsigned char)b[1]), d1 = isdigit((unsigned char)b[1]);
        bool good = false;
        if (l0)                 good = good || matchFrom(b, 1);             // una letra
        if (l0 && l1)           good = good || matchFrom(b, 2);             // dos letras
        if (d0 && l1)           good = good || matchFrom(b, 2);             // cifra + letra
        if (l0 && d1)           good = good || matchFrom(b, 2);             // letra + cifra
        return good ? b : "";
    }

    bool dmrIdValid(uint32_t id) { return id >= 1000000u && id <= 9999999u; }

    Result checkId(const std::vector<RadioIdEntry>& results, const std::string& base, uint32_t id) {
        bool listed = false;
        for (const RadioIdEntry& e : results) {
            if (e.id == 0 || trimUpper(e.callsign) != base) continue;
            listed = true;
            if (e.id == id) return VALID;
        }
        return listed ? NOT_THEIRS : NOT_LISTED;
    }

    bool newerVersion(const std::string& candidate, const std::string& current) {
        if (candidate.empty()) return false;
        const char* a = candidate.c_str();
        const char* b = current.c_str();
        for (int i = 0; i < 3; i++) {
            char* ea; char* eb;
            const long x = strtol(a, &ea, 10), y = strtol(b, &eb, 10);
            if (x != y) return x > y;
            a = (*ea == '.') ? ea + 1 : ea;
            b = (*eb == '.') ? eb + 1 : eb;
        }
        return false;
    }

    bool inWindow(int hour, int from, int to) {
        if (hour < 0 || hour > 23 || from == to) return false;
        if (from < to) return hour >= from && hour < to;
        return hour >= from || hour < to;                                   // cruza la medianoche
    }

    std::string defaultComment(const std::string& version) { return "APRS LoRa+ iGate v" + version; }

    std::string refreshComment(const std::string& stored, const std::string& version) {
        static const std::string base = "APRS LoRa+ iGate";
        if (stored == "LoRa APRS" || stored == base) return defaultComment(version);
        if (stored.size() > base.size() + 2 && stored.compare(0, base.size() + 2, base + " v") == 0) {
            const std::string v = stored.substr(base.size() + 2);
            bool digit = false;
            for (char c : v) { if (c >= '0' && c <= '9') digit = true; else if (c != '.') return stored; }
            if (digit) return defaultComment(version);
        }
        return stored;
    }

}

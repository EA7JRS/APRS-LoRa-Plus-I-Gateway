/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Trato con los servidores APRS-IS (ver aprs_is.h).
 */
#include "aprs_is.h"
#include "aprs_rules.h"
#include <ctype.h>
#include <stdlib.h>

namespace AprsIs {

    std::string firstLine(const std::string& raw) {
        const size_t end = raw.find_first_of("\r\n");
        return end == std::string::npos ? raw : raw.substr(0, end);
    }

    bool lineOk(const std::string& line) {
        return !line.empty() && line.size() <= MAX_LINE && line.find_first_of("\r\n") == std::string::npos;
    }

    // La regla comun a todos los equipos (aprs_rules.c, de aprs-core). Aqui va tal cual a la linea de acceso: sin
    // blancos alrededor ni un NUL en medio, que la regla pasaria por alto.
    bool validLogin(const std::string& call) {
        if (call.size() > 9 || call.find_first_of(std::string(" \t\0", 3)) != std::string::npos) return false;
        return aprs_call_check(call.c_str(), APRS_SSID_IS) == APRS_CALL_OK;
    }

    int passcode(const std::string& call) { return aprs_passcode(call.c_str()); }

    bool callsignValidated(const std::string& configured, const std::string& validated, uint32_t dmrId) {
        if (dmrId == 0 || validated.empty()) return false;
        std::string a, b;
        for (size_t i = 0; i < configured.size() && configured[i] != '-'; i++) a += (char)toupper((unsigned char)configured[i]);
        for (size_t i = 0; i < validated.size() && validated[i] != '-'; i++) b += (char)toupper((unsigned char)validated[i]);
        return a.size() >= 3 && a == b;
    }

    static std::string clean(const std::string& s) {        // un campo de la linea de acceso: sin espacios ni caracteres de control
        std::string r;
        for (size_t i = 0; i < s.size(); i++) { const unsigned char c = (unsigned char)s[i]; if (c > 32 && c < 127) r += (char)c; }
        return r;
    }

    std::string loginLine(const std::string& call, const std::string& pass, const std::string& software, const std::string& version, const std::string& filter) {
        std::string c;
        for (size_t i = 0; i < call.size(); i++) c += (char)toupper((unsigned char)call[i]);
        if (!validLogin(c)) return "";
        bool numeric = !pass.empty() && pass.size() <= 5;
        for (size_t i = 0; i < pass.size(); i++) if (!isdigit((unsigned char)pass[i])) numeric = false;
        std::string line = "user " + c + " pass " + (numeric ? pass : std::string("-1")) + " vers " + clean(software) + " " + clean(version);
        std::string f;                                      // el filtro si puede llevar espacios (varios filtros), pero no CR / LF
        for (size_t i = 0; i < filter.size(); i++) { const unsigned char ch = (unsigned char)filter[i]; if (ch >= 32 && ch < 127) f += (char)ch; }
        while (!f.empty() && f[0] == ' ') f.erase(0, 1);
        while (!f.empty() && f[f.size() - 1] == ' ') f.erase(f.size() - 1);
        if (!f.empty()) line += " filter " + f;
        return line;
    }

    LogResp parseLogresp(const std::string& line, const std::string& call, std::string* server) {
        if (line.compare(0, 10, "# logresp ") != 0) return LOGRESP_NONE;
        size_t p = 10;
        const size_t sp = line.find(' ', p);
        if (sp == std::string::npos) return LOGRESP_NONE;
        std::string who = line.substr(p, sp - p), me;
        for (size_t i = 0; i < who.size(); i++) who[i] = (char)toupper((unsigned char)who[i]);
        for (size_t i = 0; i < call.size(); i++) me += (char)toupper((unsigned char)call[i]);
        if (who != me) return LOGRESP_NONE;
        const std::string rest = line.substr(sp + 1);
        if (server) {
            const size_t s = rest.find("server ");
            if (s != std::string::npos) {
                std::string name = rest.substr(s + 7);
                const size_t e = name.find_first_of(" ,\r\n");
                *server = e == std::string::npos ? name : name.substr(0, e);
            }
        }
        if (rest.compare(0, 10, "unverified") == 0) return LOGRESP_UNVERIFIED;
        if (rest.compare(0, 8, "verified") == 0) return LOGRESP_VERIFIED;
        return LOGRESP_NONE;
    }

    void Backoff::failed(uint32_t nowMs) {
        up = false;
        delaySec = delaySec == 0 ? 5 : (delaySec >= 150 ? 300 : delaySec * 2);
        nextMs = nowMs + delaySec * 1000u;
        waiting = true;
    }

}

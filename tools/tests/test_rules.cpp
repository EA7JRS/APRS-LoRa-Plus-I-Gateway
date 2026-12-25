/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Reglas de configuracion comunes a todos los equipos (passcode, indicativo, ruta): tools/tests/vectors/rules.tsv es el
 * mismo archivo que vectors/rules.tsv de EA7JRS/aprs-core, y aprs_rules.c su misma copia. Aqui se pasa por la copia y por
 * las funciones del iGate que van sobre ella.
 *   gcc -std=c99 -c lib/aprs_gate/aprs_rules.c -o aprs_rules.o
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_rules.cpp lib/aprs_gate/aprs_is.cpp aprs_rules.o -o test_rules
 *   ./test_rules tools/tests/vectors/rules.tsv
 */
#include "aprs_is.h"
#include "aprs_rules.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

static int checks = 0, bad = 0;
static void fail(const std::string& what) { bad++; std::cout << "FALLO " << what << "\n"; }

int main(int argc, char** argv) {
    std::ifstream in(argc > 1 ? argv[1] : "tools/tests/vectors/rules.tsv");
    if (!in) { std::cout << "FALLO: no se puede abrir rules.tsv\n"; return 1; }
    static const char* CALL[] = { "ok", "empty", "nocall", "chars", "short", "long", "form", "ssid" };
    static const char* LEVEL[] = { "ok", "note", "warn", "bad" };
    static const char* REASON[] = { "none", "limit", "wide1", "big", "over", "syntax", "internet", "old", "nohop", "nover", "many" };
    std::string line;
    int cases = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        std::stringstream ss(line);
        for (std::string t; std::getline(ss, t, '\t');) f.push_back(t);
        if (f.size() != 4) { fail("linea mal formada: " + line); continue; }
        cases++;
        std::string text = f[2] == "-" ? "" : f[2];
        for (char& ch : text) if (ch == '_') ch = ' ';
        if (f[0] == "passcode") {
            checks += 2;
            if (aprs_passcode(text.c_str()) != std::stoi(f[3])) fail("passcode " + f[2]);
            if (AprsIs::passcode(text) != std::stoi(f[3])) fail("AprsIs::passcode " + f[2]);
        } else if (f[0] == "call") {
            const int kind = f[1] == "is" ? APRS_SSID_IS : APRS_SSID_AX25;
            const int got = aprs_call_check(text.c_str(), kind);
            checks++;
            if (got < 0 || got >= APRS_CALL_N || f[3] != CALL[got]) fail("call " + f[1] + " " + f[2] + ": " + (got >= 0 && got < APRS_CALL_N ? CALL[got] : "?") + ", no " + f[3]);
            if (kind == APRS_SSID_IS) {                     // el usuario de APRS-IS del iGate: lo mismo, salvo los blancos de alrededor
                const bool blanks = text.find_first_of(" \t") != std::string::npos;
                checks++;
                if (AprsIs::validLogin(text) != (f[3] == "ok" && !blanks)) fail("validLogin " + f[2]);
            }
        } else if (f[0] == "path") {
            aprs_path_t r;
            aprs_path_check(text.c_str(), f[1] == "lora" ? APRS_MEDIUM_LORA : APRS_MEDIUM_VHF, &r);
            std::stringstream want(f[3]);
            std::string w;
            want >> w;
            checks++;
            if (w != LEVEL[r.level]) fail("path " + f[1] + " " + f[2] + ": " + LEVEL[r.level] + ", no " + w);
            while (want >> w) {
                const std::string k = w.substr(0, w.find('=')), v = w.substr(w.find('=') + 1);
                const std::string got = k == "reason" ? REASON[r.reason] : k == "hops" ? std::to_string(r.hops) : k == "at" ? (r.at == APRS_PATH_WHOLE ? "all" : std::to_string(r.at)) : "?";
                checks++;
                if (got != v) fail("path " + f[1] + " " + f[2] + ": " + k + " " + got + ", no " + v);
            }
        } else fail("clase desconocida: " + f[0]);
    }
    if (cases < 117) fail("pocos casos: " + std::to_string(cases));
    std::cout << (bad ? std::to_string(bad) + " FALLOS" : std::to_string(cases) + " casos, " + std::to_string(checks) + " comprobaciones correctas") << "\n";
    return bad ? 1 : 0;
}

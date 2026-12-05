/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Validacion del indicativo y actualizacion automatica: los mismos casos que tools/tests/test_webui_valid.js
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_station_check.cpp lib/aprs_gate/station_check.cpp -o t && ./t
 */
#include <stdio.h>
#include "station_check.h"

using namespace StationCheck;
static int ok = 0, bad = 0;
#define CHECK(name, cond) do { if (cond) ok++; else { bad++; printf("FALLO %s\n", name); } } while (0)

int main() {
    CHECK("base", amateurBase("ea7jrs-10") == "EA7JRS");
    CHECK("espacios", amateurBase(" EA7JRS ") == "EA7JRS");
    CHECK("N0CALL", amateurBase("N0CALL-10") == "");
    CHECK("NOCALL", amateurBase("NOCALL") == "");
    CHECK("solo letras", amateurBase("IGATE") == "");
    CHECK("vacio", amateurBase("") == "");
    CHECK("2 cifras prefijo", amateurBase("3A2XX") == "3A2XX");
    CHECK("letra + cifra", amateurBase("S51AB-1") == "S51AB");
    CHECK("una letra", amateurBase("W1AW") == "W1AW");
    CHECK("acaba en cifra", amateurBase("EA7JR5") == "");
    CHECK("sufijo largo", amateurBase("EA7ABCDE") == "");
    CHECK("sufijo de 4", amateurBase("EA7ABCD") == "EA7ABCD");
    CHECK("con barra", amateurBase("EA7JRS/P") == "");
    CHECK("minimo", amateurBase("G1A") == "G1A");
    CHECK("corto", amateurBase("G1") == "");

    CHECK("id 7 cifras", dmrIdValid(2147001));
    CHECK("id corto", !dmrIdValid(214700));
    CHECK("id largo", !dmrIdValid(21470011));
    CHECK("id cero", !dmrIdValid(0));

    const std::vector<RadioIdEntry> r = { { "EA7JRS", 2147001 }, { "ea7jrs ", 2147002 }, { "EA7JRSX", 2147999 } };
    CHECK("primer id", checkId(r, "EA7JRS", 2147001) == VALID);
    CHECK("segundo id", checkId(r, "EA7JRS", 2147002) == VALID);
    CHECK("id de otro", checkId(r, "EA7JRS", 2147999) == NOT_THEIRS);
    CHECK("id que no existe", checkId(r, "EA7JRS", 1234567) == NOT_THEIRS);
    CHECK("indicativo que no esta", checkId(r, "EA7XYZ", 2147001) == NOT_LISTED);
    CHECK("sin resultados", checkId({}, "EA7JRS", 2147001) == NOT_LISTED);

    CHECK("mas nueva", newerVersion("5.5.5", "5.5.4"));
    CHECK("igual", !newerVersion("5.5.4", "5.5.4"));
    CHECK("mas vieja", !newerVersion("5.5.3", "5.5.4"));
    CHECK("dos cifras", newerVersion("5.5.10", "5.5.4"));
    CHECK("menor de dos cifras", !newerVersion("5.5.4", "5.5.10"));
    CHECK("mayor", newerVersion("6.0.0", "5.9.9"));
    CHECK("vacia", !newerVersion("", "5.5.4"));
    CHECK("corta", newerVersion("5.6", "5.5.4"));

    CHECK("franja dentro", inWindow(3, 3, 5) && inWindow(4, 3, 5));
    CHECK("franja fuera", !inWindow(5, 3, 5) && !inWindow(2, 3, 5));
    CHECK("franja de noche", inWindow(23, 22, 2) && inWindow(1, 22, 2) && !inWindow(2, 22, 2) && !inWindow(12, 22, 2));
    CHECK("sin franja", !inWindow(3, 3, 3));
    CHECK("hora mala", !inWindow(24, 0, 23) && !inWindow(-1, 0, 23));

    CHECK("comentario predefinido", defaultComment("5.5.5") == "APRS LoRa+ iGate v5.5.5");
    CHECK("de origen", refreshComment("LoRa APRS", "5.5.5") == "APRS LoRa+ iGate v5.5.5");
    CHECK("sin numero", refreshComment("APRS LoRa+ iGate", "5.5.5") == "APRS LoRa+ iGate v5.5.5");
    CHECK("de otra version", refreshComment("APRS LoRa+ iGate v5.5.4", "5.5.10") == "APRS LoRa+ iGate v5.5.10");
    CHECK("ya al dia", refreshComment("APRS LoRa+ iGate v5.5.5", "5.5.5") == "APRS LoRa+ iGate v5.5.5");
    CHECK("el del usuario no se toca", refreshComment("iGate de Cadiz", "5.5.5") == "iGate de Cadiz" && refreshComment("", "5.5.5") == "");
    CHECK("con texto detras no se toca", refreshComment("APRS LoRa+ iGate v5.5.4 Cadiz", "5.5.5") == "APRS LoRa+ iGate v5.5.4 Cadiz" && refreshComment("APRS LoRa+ iGate v", "5.5.5") == "APRS LoRa+ iGate v" && refreshComment("APRS LoRa+ iGate vX", "5.5.5") == "APRS LoRa+ iGate vX");

    printf(bad ? "%d FALLOS\n" : "%d comprobaciones correctas\n", bad ? bad : ok);
    return bad ? 1 : 0;
}

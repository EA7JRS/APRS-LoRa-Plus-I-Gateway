/* Copyright (C) 2026 Manuel - EA7JRS
 * This file is part of APRS LoRa+ iGate. Licensed under the GNU General Public License, version 3 or later.
 *
 * Pruebas en PC del trato con APRS-IS:
 *   g++ -std=c++17 -Wall -Wextra -I lib/aprs_gate tools/tests/test_is.cpp lib/aprs_gate/aprs_is.cpp lib/aprs_gate/aprs_gate.cpp -o /tmp/test_is && /tmp/test_is
 */
#include "aprs_is.h"
#include "aprs_gate.h"
#include <stdio.h>
using namespace AprsIs;

static int fails = 0, total = 0;
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }

int main() {
    // el paquete no se toca: espacios finales y bytes no ASCII se conservan; solo se corta en CR / LF
    const std::string raw = std::string("EA7KDU-9>363352,WIDE1-1:`(_f\x1cn\"Oj/]test  \r\ngarbage");
    ok("first line keeps spaces and 0x1C", firstLine(raw) == std::string("EA7KDU-9>363352,WIDE1-1:`(_f\x1cn\"Oj/]test  "));
    const std::string withNul = std::string("EA7KDU-9>APLJRT:>ab") + std::string(1, '\0') + "cd  ";
    ok("NUL byte kept", firstLine(withNul).size() == withNul.size());
    std::string up;
    ok("gate keeps NUL and trailing spaces", AprsGate::rfToIs(AprsGate::parse(firstLine(withNul)), "EA7JRS-10", true, up) == AprsGate::GATE_OK
        && up == std::string("EA7KDU-9>APLJRT,qAR,EA7JRS-10:>ab") + std::string(1, '\0') + "cd  ");
    ok("gate keeps 0x1C (Mic-E)", AprsGate::rfToIs(AprsGate::parse(firstLine(raw)), "EA7JRS-10", false, up) == AprsGate::GATE_OK
        && up == std::string("EA7KDU-9>363352,WIDE1-1,qAO,EA7JRS-10:`(_f\x1cn\"Oj/]test  "));
    ok("line ok", lineOk("A1A>B:x") && !lineOk("") && !lineOk("A1A>B:x\r") && !lineOk(std::string(511, 'x')) && lineOk(std::string(510, 'x')));

    // codigo de acceso (valores conocidos del algoritmo publico)
    ok("passcode N0CALL", passcode("N0CALL") == 13023);
    ok("passcode ignores ssid and case", passcode("n0call-10") == 13023);
    ok("passcode range", passcode("EA7JRS") >= 0 && passcode("EA7JRS") <= 32767);

    ok("passcode: blanks around and before the SSID do not count", passcode(" ea7jrs -10") == passcode("EA7JRS") && passcode("EA7JRS") == 21434);
    ok("login valid", validLogin("EA7JRS-10") && validLogin("EA7JRS") && validLogin("ea7jrs-1") && validLogin("EA7JRS-WX"));
    ok("login: not the factory callsign", !validLogin("N0CALL-1") && !validLogin("NOCALL") && loginLine("N0CALL-10", "13023", "X", "1", "") == "");
    ok("login: nothing around it, no NUL", !validLogin(" EA7JRS") && !validLogin("EA7JRS\t") && !validLogin(std::string("EA7JRS\0-1", 9)));
    ok("login invalid", !validLogin("EA7JRS-100") && !validLogin("EA7 JRS") && !validLogin("TOOLONGCALL") && !validLogin("EA") && !validLogin("ABCDEF") && !validLogin("EA7JRS-"));
    ok("login line", loginLine("ea7jrs-10", "12345", "APRS-LoRa-Plus-iGate", "5.5.3", "m/10") == "user EA7JRS-10 pass 12345 vers APRS-LoRa-Plus-iGate 5.5.3 filter m/10");
    ok("login no filter", loginLine("EA7JRS-10", "12345", "X", "1", "  ") == "user EA7JRS-10 pass 12345 vers X 1");
    ok("login bad pass -> read only", loginLine("EA7JRS-10", "XYZVW", "X", "1", "") == "user EA7JRS-10 pass -1 vers X 1");
    ok("login injection stripped", loginLine("EA7JRS-10", "12345", "X Y", "1\r\nuser HACK", "m/10\r\n#x") == "user EA7JRS-10 pass 12345 vers XY 1userHACK filter m/10#x");
    ok("login bad call", loginLine("NOCALL!", "1", "X", "1", "") == "");
    ok("login multi filter", loginLine("EA7JRS-10", "1", "X", "1", "m/10 b/EA7*") == "user EA7JRS-10 pass 1 vers X 1 filter m/10 b/EA7*");

    ok("validated same call, any ssid", callsignValidated("EA7JRS-10", "ea7jrs", 2147003) && callsignValidated("EA7JRS", "EA7JRS-9", 1));
    ok("not validated", !callsignValidated("EA7JRS-10", "EA7JRS", 0) && !callsignValidated("EA7JRS-10", "", 5) && !callsignValidated("EA7XXX-10", "EA7JRS", 5) && !callsignValidated("EA7JR", "EA7JRS", 5) && !callsignValidated("", "", 5));

    std::string srv;
    ok("logresp verified", parseLogresp("# logresp EA7JRS-10 verified, server T2SPAIN", "ea7jrs-10", &srv) == LOGRESP_VERIFIED && srv == "T2SPAIN");
    ok("logresp unverified", parseLogresp("# logresp EA7JRS-10 unverified, server T2SPAIN", "EA7JRS-10") == LOGRESP_UNVERIFIED);
    ok("logresp other call", parseLogresp("# logresp EA7XXX verified, server T2SPAIN", "EA7JRS-10") == LOGRESP_NONE);
    ok("logresp not a packet", parseLogresp("EA7XXX>APRS::EA7JRS-10:verified", "EA7JRS-10") == LOGRESP_NONE);
    ok("logresp banner", parseLogresp("# aprsc 2.1.19-g730c5c0", "EA7JRS-10") == LOGRESP_NONE);

    Backoff b;
    ok("backoff ready at start", b.ready(0));
    b.failed(1000);  ok("backoff 5 s", !b.ready(5999) && b.ready(6000) && b.currentDelaySec() == 5);
    b.failed(6000);  ok("backoff 10 s", !b.ready(15999) && b.ready(16000));
    for (int i = 0; i < 10; i++) b.failed(20000);
    ok("backoff capped at 300 s", b.currentDelaySec() == 300 && !b.ready(20000 + 299999) && b.ready(20000 + 300000));
    b.connected(400000); b.tick(400000 + 60000);
    ok("backoff not reset by a short connection", b.currentDelaySec() == 300);
    b.tick(400000 + 120000); b.failed(600000);
    ok("backoff reset after a stable connection", b.currentDelaySec() == 5);
    ok("link watchdog", !linkDead(100000, 20000) && linkDead(120000, 20000) && !linkDead(50, 0xFFFFFFF0u));

    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

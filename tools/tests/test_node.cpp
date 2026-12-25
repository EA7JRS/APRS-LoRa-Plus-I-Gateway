/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * Digipeater autonomo (lib/aprs_gate/digi_node): configuracion, consola, baliza y motor.
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_node.cpp lib/aprs_gate/[a-z]?*.cpp -o /tmp/tn && /tmp/tn
 */
#include <cstdio>
#include <cstring>
#include "digi_node.h"

using namespace DigiNode;

static int total = 0, fails = 0;
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }
static void eq(const char* what, const std::string& got, const char* want) { total++; if (got != want) { fails++; printf("FAIL %s: \"%s\", expected \"%s\"\n", what, got.c_str(), want); } }
static bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

static Config ready() {
    Config c; std::string e;
    set(c, "callsign", "ea7jrs-1", e); set(c, "validated", "EA7JRS", e); set(c, "dmrid", "2147003", e);
    set(c, "lat", "36.52981234", e); set(c, "lon", "-6.29271234", e);
    return c;
}

int main() {
    std::string e;
    // --- ajustes
    Config c;
    ok("factory: receive only", !mayTransmit(c) && !callsignOk(c));
    ok("set callsign", set(c, "callsign", "ea7jrs-1", e) && c.callsign == "EA7JRS-1");
    for (const char* bad : {"E7", "EA7JRSXX", "EA7-JRS", "EA7JRS-16", "EA7JRS-01", "1234", "ABCDE", "EA7 JRS"}) ok(bad, !set(c, "callsign", bad, e));
    for (const char* good : {"EA7JRS", "EA7JRS-15", "M0ABC-0", "4X1AB-1"}) ok(good, set(c, "callsign", good, e));
    set(c, "callsign", "EA7JRS-1", e);
    ok("not validated yet", callsignOk(c) && !mayTransmit(c));
    ok("validated strips the SSID", set(c, "validated", "ea7jrs-9", e) && c.validated == "EA7JRS");
    ok("still no id", !mayTransmit(c));
    ok("dmr id", set(c, "dmrid", "2147003", e) && mayTransmit(c));
    ok("another callsign is not the validated one", (set(c, "callsign", "EA7XXX-1", e), !mayTransmit(c)));
    set(c, "callsign", "EA7JRS-1", e);
    ok("lat range", !set(c, "lat", "91", e) && set(c, "lat", "36,5298", e) && c.lat > 36.52 && c.lat < 36.53);
    ok("lon range", !set(c, "lon", "-181", e) && set(c, "lon", "-6.2927", e));
    ok("freq in MHz", set(c, "freq", "433.775", e) && c.freqHz == 433775000L);
    ok("freq in Hz", set(c, "freq", "434855000", e) && c.freqHz == 434855000L);
    ok("freq out of the chip range", !set(c, "freq", "100", e) && !set(c, "freq", "1200000000", e));
    ok("sf", !set(c, "sf", "6", e) && !set(c, "sf", "13", e) && set(c, "sf", "9", e));
    ok("bw", !set(c, "bw", "100000", e) && set(c, "bw", "125000", e));
    ok("power", !set(c, "power", "23", e) && set(c, "power", "22", e));
    ok("ppm", !set(c, "ppm", "60", e) && set(c, "ppm", "-1.234", e));
    ok("path", set(c, "path", "wide2-1", e) && c.beaconPath == "WIDE2-1" && !set(c, "path", "WIDE2-3", e) && !set(c, "path", "TCP*", e) && set(c, "path", "", e));
    // la regla comun: lo que ningun digipeater repite no entra, y tampoco lo que es de APRS-IS
    ok("path: old paradigm and APRS-IS refused", !set(c, "path", "RELAY,WIDE", e) && !set(c, "path", "TRACE2-2", e) && !set(c, "path", "WIDE2", e) && !set(c, "path", "WIDE2-0", e)
        && !set(c, "path", "WIDE1-1,TCPIP", e) && !set(c, "path", "QAR", e) && !set(c, "path", "WIDE1-1,,WIDE2-1", e) && !set(c, "path", "WIDE1-1, WIDE2-1", e) && c.beaconPath.empty());
    auto said = [](const Config& x) { std::string all; for (auto& t : problems(x)) all += t + "\n"; return all; };
    ok("path: callsigns and long paths are accepted", set(c, "path", "EA7URC-3,WIDE2-1", e) && set(c, "path", "WIDE3-3", e) && has(said(c), "WARN the beacon path asks for 3 hops"));
    ok("path: a fine one says nothing", set(c, "path", "WIDE1-1,WIDE2-1", e) && !has(said(c), "beacon path") && set(c, "path", "", e));
    { Config n; ok("callsign: N0CALL is the factory one too", !set(n, "callsign", "N0CALL-1", e) && !set(n, "callsign", "NOCALL", e) && !set(n, "callsign", "EA7JRS-16", e) && !set(n, "callsign", "EA7JRS-01", e)
        && set(n, "callsign", "ea7jrs-0", e) && n.callsign == "EA7JRS-0" && callsignOk(n)); n.callsign = "N0CALL-1"; ok("N0CALL never transmits", !callsignOk(n)); }
    ok("beacon interval", !set(c, "beacon", "5", e) && set(c, "beacon", "0", e) && set(c, "beacon", "30", e));
    ok("symbol", set(c, "symbol", "/#", e) && !c.symAuto && !set(c, "symbol", "#", e) && !set(c, "symbol", "a#", e) && set(c, "symbol", "auto", e) && c.symAuto);
    ok("comment length", !set(c, "comment", std::string(44, 'x'), e) && set(c, "comment", "Digi Cadiz", e));
    ok("watchdog and sleep on by default", c.wdt && c.sleep && c.rxwdMin == 60);
    ok("wdt, sleep", set(c, "wdt", "off", e) && !c.wdt && set(c, "sleep", "0", e) && !c.sleep && !set(c, "sleep", "deep", e));
    ok("rxwd", set(c, "rxwd", "0", e) && c.rxwdMin == 0 && set(c, "rxwd", "120", e) && c.rxwdMin == 120 && !set(c, "rxwd", "5", e) && !set(c, "rxwd", "2000", e));
    { Config r; load(r, serialize(c)); ok("wdt, rxwd, sleep stored", !r.wdt && !r.sleep && r.rxwdMin == 120); }
    ok("back on", set(c, "wdt", "1", e) && set(c, "sleep", "on", e) && set(c, "rxwd", "60", e));
    ok("booleans", set(c, "cad", "off", e) && !c.cad && set(c, "cad", "1", e) && c.cad && !set(c, "cad", "maybe", e));
    ok("unknown setting", !set(c, "wifi", "x", e) && e == "unknown setting");

    // --- guardar y leer
    Config d;
    load(d, serialize(c));
    eq("round trip", serialize(d), serialize(c).c_str());
    Config f;
    load(f, "# comment\ncallsign=EA7JRS-2\nnonsense\nsf=99\nwifi=x\nlat=36.5\n");
    ok("load skips what is wrong", f.callsign == "EA7JRS-2" && f.sf == 12 && f.lat == 36.5);

    // --- simbolo, posicion y baliza
    Config b = ready();
    eq("symbol WIDEn-N with trap", autoSymbol(b), "L#");
    b.trapExcess = false; eq("symbol WIDEn-N", autoSymbol(b), "/#");
    b.mode = AprsGate::DIGI_FILLIN; eq("symbol fill-in", autoSymbol(b), "1#");
    b = ready();
    eq("position", positionField(49.0583333, -72.0291667, '/', '-'), "4903.50N/07201.75W-");
    eq("position south east", positionField(-33.9, 151.2, 'L', '#'), "3354.00SL15112.00E#");
    eq("position rounding at the pole", positionField(89.99999, 179.99999, '/', '#'), "9000.00N/18000.00E#");
    eq("beacon", beacon(b, "APLJRG"), "EA7JRS-1>APLJRG:!3631.79NL00617.56W#APRS LoRa+ Digi");
    b.beaconPath = "WIDE2-1"; b.symAuto = false; b.symbol = "/#";
    eq("beacon with path and symbol", beacon(b, "APLJRG"), "EA7JRS-1>APLJRG,WIDE2-1:!3631.79N/00617.56W#APRS LoRa+ Digi");
    Config nopos = ready(); nopos.lat = 0; nopos.lon = 0;
    eq("no beacon without position", beacon(nopos, "APLJRG"), "");

    // --- region y avisos
    Config r = ready();
    ok("region from the position", region(r) == 1);
    r.lat = 40.7; r.lon = -74.0; ok("region 2", region(r) == 2);
    r.region = 3; ok("chosen region wins", region(r) == 3);
    auto probs = [](const Config& x) { std::string all; for (auto& s : problems(x)) all += s + "\n"; return all; };
    ok("ready: nothing to fix", problems(ready()).empty());
    ok("problem: NOCALL", has(probs(Config()), "ERROR callsign is NOCALL"));
    Config u = ready(); u.dmrId = 0;
    ok("problem: not validated", has(probs(u), "not validated"));
    Config o = ready(); o.freqHz = 868000000L;
    ok("problem: outside the band", has(probs(o), "outside the amateur band of IARU Region 1"));
    o.lat = 40.7; o.lon = -74.0; o.freqHz = 915000000L;
    ok("915 MHz is fine in Region 2", problems(o).empty());
    Config s = ready(); s.freqHz = 436500000L;
    ok("problem: satellite segment", has(probs(s), "satellite segment"));
    Config m = ready(); m.region = 2;
    ok("problem: region does not match the position", has(probs(m), "another IARU region"));

    // --- motor
    {
        Config x = ready();
        Engine en;
        const char* why = "";
        eq("WIDE1-1 heard directly", en.onPacket(x, "EA7KDU-7>APLJRT,WIDE1-1:!3632.11N/00617.40W[", 1000, &why), "EA7KDU-7>APLJRT,EA7JRS-1*:!3632.11N/00617.40W[");
        eq("duplicate inside the window", en.onPacket(x, "EA7KDU-7>APLJRT,WIDE1-1:!3632.11N/00617.40W[", 5000, &why), "");
        ok("why duplicate", !strcmp(why, "duplicate"));
        ok("after the window it is repeated again", !en.onPacket(x, "EA7KDU-7>APLJRT,WIDE1-1:!3632.11N/00617.40W[", 40000, &why).empty());
        eq("own packet", en.onPacket(x, "EA7JRS-1>APLJRT,WIDE1-1:!3631.79NL00617.56W#", 50000, &why), "");
        eq("no path left", en.onPacket(x, "EA7KDU-7>APLJRT,EA7ABC-1*:>status", 60000, &why), "");
        eq("garbage", en.onPacket(x, "no packet here", 61000, &why), "");
        ok("counters", en.stats.rx == 6 && en.stats.repeated == 2 && en.stats.dupes == 1 && en.stats.invalid == 1 && en.stats.notForMe == 2);
        Config rxOnly = ready(); rxOnly.dmrId = 0;
        Engine en2;
        eq("not validated: nothing is repeated", en2.onPacket(rxOnly, "EA7KDU-7>APLJRT,WIDE1-1:!3632.11N/00617.40W[", 1000, &why), "");
        Config lim = ready(); lim.perMinute = 2;
        Engine en3;
        int sent = 0;
        for (int i = 0; i < 5; i++) { char p[64]; snprintf(p, sizeof(p), "EA7KDU-7>APLJRT,WIDE1-1:>status %d", i); if (!en3.onPacket(lim, p, 1000 + i * 100, &why).empty()) sent++; }
        ok("per-minute limit", sent == 2 && en3.stats.limited == 3);
        Engine en4;
        ok("no beacon in the first seconds", !en4.beaconDue(x, 5000));
        ok("first beacon after 15 s", en4.beaconDue(x, 15000));
        en4.beaconSent(15000);
        ok("then every interval", !en4.beaconDue(x, 15000 + 29 * 60000UL) && en4.beaconDue(x, 15000 + 30 * 60000UL));
        ok("no beacon when not validated", !Engine().beaconDue(rxOnly, 60000));
        Config nb = ready(); nb.beaconMin = 0;
        ok("beacon off", !Engine().beaconDue(nb, 60000));
    }

    // --- consola
    {
        Config x; Engine en; Action a;
        ok("help", has(command(x, en, "help", a, "5.5.4"), "set <name> <value>"));
        ok("set", has(command(x, en, "set callsign ea7jrs-1", a, "5.5.4"), "OK callsign set") && x.callsign == "EA7JRS-1" && !a.save);
        ok("set with =", has(command(x, en, "set freq=434.855", a, "5.5.4"), "OK") && x.freqHz == 434855000L);
        ok("set comment keeps the spaces", (command(x, en, "set comment Digi de Cadiz", a, "5.5.4"), x.comment == "Digi de Cadiz"));
        ok("set error", has(command(x, en, "set sf 99", a, "5.5.4"), "ERROR"));
        ok("set without a name", has(command(x, en, "set", a, "5.5.4"), "usage"));
        ok("beacon refused when not validated", has(command(x, en, "beacon", a, "5.5.4"), "ERROR") && !a.beaconNow);
        ok("carrier refused when not validated", has(command(x, en, "carrier", a, "5.5.4"), "ERROR") && a.carrierS == 0);
        command(x, en, "set validated EA7JRS", a, "5.5.4"); command(x, en, "set dmrid 2147003", a, "5.5.4");
        ok("beacon needs a position", has(command(x, en, "beacon", a, "5.5.4"), "no position"));
        command(x, en, "set lat 36.5298", a, "5.5.4"); command(x, en, "set lon -6.2927", a, "5.5.4");
        ok("beacon", has(command(x, en, "beacon", a, "5.5.4"), "OK") && a.beaconNow);
        ok("carrier", has(command(x, en, "carrier 5", a, "5.5.4"), "OK carrier for 5 s") && a.carrierS == 5);
        ok("carrier limit", has(command(x, en, "carrier 60", a, "5.5.4"), "ERROR"));
        Action a2;
        ok("save", has(command(x, en, "save", a2, "5.5.4"), "OK settings stored") && a2.save && a2.radio);
        ok("show", has(command(x, en, "show", a2, "5.5.4"), "callsign=EA7JRS-1") && has(command(x, en, "show", a2, "5.5.4"), "symbol in use: L#"));
        ok("status", has(command(x, en, "status", a2, "5.5.4"), "APRS LoRa+ Digi 5.5.4 EA7JRS-1") && a2.state);
        ok("help names the new settings", has(command(x, en, "help", a2, "5.5.4"), "rxwd") && has(command(x, en, "show", a2, "5.5.4"), "sleep=1"));
        Action a3;
        ok("reboot", has(command(x, en, "reboot", a3, "5.5.4"), "OK") && a3.reboot);
        ok("unknown", has(command(x, en, "wifi on", a3, "5.5.4"), "unknown command"));
        ok("empty line", command(x, en, "   ", a3, "5.5.4").empty());
        Action a4;
        ok("factory", has(command(x, en, "factory", a4, "5.5.4"), "OK") && a4.factory && a4.save && x.callsign == "NOCALL-1");
    }
    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

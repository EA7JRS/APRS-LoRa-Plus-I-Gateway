/* Copyright (C) 2026 Manuel - EA7JRS
 * This file is part of APRS LoRa+ iGate. Licensed under the GNU General Public License, version 3 or later.
 *
 * Pruebas en PC del motor de digipeater e iGate:
 *   g++ -std=c++17 -Wall -Wextra -I lib/aprs_gate tools/tests/test_gate.cpp lib/aprs_gate/aprs_gate.cpp -o /tmp/test_gate && /tmp/test_gate
 */
#include "aprs_gate.h"
#include <stdio.h>
using namespace AprsGate;

static int fails = 0, total = 0;
static void eq(const char* what, const std::string& got, const std::string& want) {
    total++;
    if (got != want) { fails++; printf("FAIL %s\n   got : %s\n   want: %s\n", what, got.c_str(), want.c_str()); }
}
static void ok(const char* what, bool cond) { total++; if (!cond) { fails++; printf("FAIL %s\n", what); } }

static std::string digi(const char* pkt, DigiConfig c, DigiResult* res = nullptr) {
    std::string out;
    const DigiResult r = digipeat(parse(pkt), c, out);
    if (res) *res = r;
    return r == DIGI_REPEAT ? out : std::string("-") + digiResultText(r);
}

static std::string cross(const char* pkt, DigiConfig c) {
    std::string out;
    const DigiResult r = crossDigipeat(parse(pkt), c, out);
    return r == DIGI_REPEAT ? out : std::string("-") + digiResultText(r);
}

int main() {
    DigiConfig wide; wide.mycall = "EA7JRS-2"; wide.mode = DIGI_WIDE; wide.maxN = 2;
    DigiConfig fill = wide; fill.mode = DIGI_FILLIN;
    DigiConfig own  = wide; own.mode = DIGI_OWNCALL;

    // --- analisis
    Packet p = parse("ea7kdu-7>APLJRT,WIDE1-1,wide2-1:!3632.11N/00617.40W[ test");
    ok("parse valid", p.valid);
    eq("parse keeps the packet as received", p.str(), "ea7kdu-7>APLJRT,WIDE1-1,wide2-1:!3632.11N/00617.40W[ test");
    eq("digi compares ignoring case", digi("ea7kdu-7>APLJRT,wide1-1,wide2-1:x", wide), "ea7kdu-7>APLJRT,EA7JRS-2*,wide2-1:x");
    eq("own packet ignoring case", digi("ea7jrs-2>APLJRT,WIDE1-1:x", wide), "-own packet");
    ok("parse no colon", !parse("EA7KDU-7>APLJRT,WIDE1-1").valid);
    ok("parse bad call", !parse("EA7 KDU>APLJRT:x").valid);
    ok("parse empty info", !parse("EA7KDU>APLJRT:").valid);
    ok("parse no path", parse("EA7KDU>APLJRT:>hi").valid);
    ok("firstUnused", parse("A1AAA>B,C1CCC,D1DDD*,WIDE2-1:x").firstUnused() == 2);

    // --- WIDEn-N
    eq("WIDE1-1 full",      digi("EA7KDU-7>APLJRT,WIDE1-1:x", wide),            "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("WIDE1-1,WIDE2-1",   digi("EA7KDU-7>APLJRT,WIDE1-1,WIDE2-1:x", wide),    "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x");
    eq("WIDE2-2",           digi("EA7KDU-7>APLJRT,WIDE2-2:x", wide),            "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x");
    eq("WIDE2-1",           digi("EA7KDU-7>APLJRT,WIDE2-1:x", wide),            "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("second hop",        digi("EA7KDU-7>APLJRT,EA1AAA*,WIDE2-1:x", wide),    "EA7KDU-7>APLJRT,EA1AAA,EA7JRS-2*:x");
    eq("second hop N=2",    digi("EA7KDU-7>APLJRT,EA1AAA*,WIDE2-2:x", wide),    "EA7KDU-7>APLJRT,EA1AAA,EA7JRS-2*,WIDE2-1:x");
    eq("used up",           digi("EA7KDU-7>APLJRT,EA1AAA,WIDE2*:x", wide),      "-path used up");
    eq("WIDE2 no ssid",     digi("EA7KDU-7>APLJRT,WIDE2:x", wide),              "-path used up");
    eq("no path",           digi("EA7KDU-7>APLJRT:x", wide),                    "-path used up");
    eq("other digi named",  digi("EA7KDU-7>APLJRT,EA1AAA,WIDE2-1:x", wide),     "-path used up");
    eq("own packet",        digi("EA7JRS-2>APLJRT,WIDE2-1:x", wide),            "-own packet");
    eq("already through me",digi("EA7KDU-7>APLJRT,EA7JRS-2,EA1AAA*,WIDE2-1:x", wide), "-own packet");
    eq("NOGATE still digi", digi("EA7KDU-7>APLJRT,WIDE1-1,NOGATE:x", wide),     "EA7KDU-7>APLJRT,EA7JRS-2*,NOGATE:x");
    eq("third party",       digi("EA7AAA-10>APLJRT,WIDE1-1:}EA5XYZ>APRS,TCPIP,EA7AAA-10*::EA7KDU-7 :hi{1", wide),
                            "EA7AAA-10>APLJRT,EA7JRS-2*:}EA5XYZ>APRS,TCPIP,EA7AAA-10*::EA7KDU-7 :hi{1");

    // --- ejemplos del algoritmo de digipeater de WB2OSZ (APRS-Digipeater-Algorithm.pdf)
    { DigiConfig d; d.mode = DIGI_WIDE; d.maxN = 3; d.directOnly = false;
      d.mycall = "WB2OSZ"; eq("doc WIDE2-2", digi("W9XYZ>APRS,WIDE2-2:x", d), "W9XYZ>APRS,WB2OSZ*,WIDE2-1:x");
                           eq("doc WIDE2-1", digi("W9XYZ>APRS,WIDE2-1:x", d), "W9XYZ>APRS,WB2OSZ*:x");
      d.mycall = "N2GH";   eq("doc explicit 1", digi("WB2OSZ>APRS,N2GH,W2UB:x", d), "WB2OSZ>APRS,N2GH*,W2UB:x");
      d.mycall = "W2UB";   eq("doc explicit 2", digi("WB2OSZ>APRS,N2GH*,W2UB:x", d), "WB2OSZ>APRS,N2GH,W2UB*:x");
      d.mycall = "KB1MKZ"; d.aliases.push_back("EOC"); eq("doc alias", digi("WB2OSZ>APRS,EOC:x", d), "WB2OSZ>APRS,KB1MKZ*:x");
      d.mycall = "WW1ABC"; eq("doc WIDE1-3 a", digi("WB2OSZ>XXXX,WIDE1-3:x", d), "WB2OSZ>XXXX,WW1ABC*,WIDE1-2:x");
      d.mycall = "WW2DEF"; eq("doc WIDE1-3 b", digi("WB2OSZ>XXXX,WW1ABC*,WIDE1-2:x", d), "WB2OSZ>XXXX,WW1ABC,WW2DEF*,WIDE1-1:x");
      d.mycall = "W3GHI";  eq("doc WIDE1-3 c", digi("WB2OSZ>XXXX,WW1ABC,WW2DEF*,WIDE1-1:x", d), "WB2OSZ>XXXX,WW1ABC,WW2DEF,W3GHI*:x");
      eq("doc N=0 not digipeated", digi("WB2OSZ>XXXX,WIDE2-0:x", d), "-path used up"); }
    ok("dupe ignores destination SSID", dupeKey(parse("EA7KDU-7>APLJRT-1,WIDE1-1:hello")) == dupeKey(parse("EA7KDU-7>APLJRT,WIDE2-1:hello")));

    // --- rutas abusivas
    eq("WIDE7-7 trapped",   digi("EA7KDU-7>APLJRT,WIDE7-7:x", wide),            "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("WIDE3-3 trapped",   digi("EA7KDU-7>APLJRT,WIDE3-3,WIDE2-2:x", wide),    "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("WIDE2-5 trapped",   digi("EA7KDU-7>APLJRT,WIDE2-5:x", wide),            "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    DigiConfig notrap = wide; notrap.trapExcess = false;
    eq("WIDE7-7 ignored",   digi("EA7KDU-7>APLJRT,WIDE7-7:x", notrap),          "-excessive path");
    DigiConfig w3 = wide; w3.maxN = 3;
    eq("WIDE3-3 allowed",   digi("EA7KDU-7>APLJRT,WIDE3-3:x", w3),              "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE3-2:x");

    // --- relleno
    eq("fill WIDE1-1",      digi("EA7KDU-7>APLJRT,WIDE1-1,WIDE2-1:x", fill),    "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x");
    eq("fill WIDE2-1",      digi("EA7KDU-7>APLJRT,WIDE2-1:x", fill),            "-not for this mode");
    eq("fill not direct",   digi("EA7KDU-7>APLJRT,EA1AAA*,WIDE1-1:x", fill),    "-not heard direct");
    DigiConfig fillAny = fill; fillAny.directOnly = false;
    eq("fill any",          digi("EA7KDU-7>APLJRT,EA1AAA*,WIDE1-1:x", fillAny), "EA7KDU-7>APLJRT,EA1AAA,EA7JRS-2*:x");

    // --- frecuencia cruzada: New-N cuando toca y, si no, pasa con la ruta gastada
    eq("cross WIDE1-1 like same freq",  cross("EA7KDU-7>APLJRT,WIDE1-1,WIDE2-1:x", wide),  "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x");
    eq("cross WIDE2-2 decrements",      cross("EA7KDU-7>APLJRT,WIDE2-2:x", wide),          "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x");
    eq("cross no path",                 cross("EA7KDU-7>APLJRT:x", wide),                  "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("cross spent path",              cross("EA7KDU-7>APLJRT,EA1AAA*:x", wide),          "EA7KDU-7>APLJRT,EA1AAA,EA7JRS-2*:x");
    eq("cross WIDE2 spent",             cross("EA7KDU-7>APLJRT,EA1AAA,WIDE2*:x", wide),    "EA7KDU-7>APLJRT,EA1AAA,WIDE2,EA7JRS-2*:x");
    eq("cross other call: hop dropped", cross("EA7KDU-7>APLJRT,EA1AAA:x", wide),           "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("cross fill WIDE2-1: spent",     cross("EA7KDU-7>APLJRT,WIDE2-1:x", fill),          "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("cross fill not direct: spent",  cross("EA7KDU-7>APLJRT,EA1AAA*,WIDE1-1:x", fill),  "EA7KDU-7>APLJRT,EA1AAA,EA7JRS-2*:x");
    eq("cross third party",             cross("EA7AAA-10>APLJRG:}EA7KDU-9>APLJRT,TCPIP,EA7AAA-10*::EA7XYZ   :hola{1", wide),
                                                                                           "EA7AAA-10>APLJRG,EA7JRS-2*:}EA7KDU-9>APLJRT,TCPIP,EA7AAA-10*::EA7XYZ   :hola{1");
    eq("cross own packet",              cross("EA7JRS-2>APLJRT:x", wide),                  "-own packet");
    eq("cross already here",            cross("EA7KDU-7>APLJRT,EA7JRS-2*:x", wide),        "-own packet");
    eq("cross already here, earlier",   cross("EA7KDU-7>APLJRT,EA7JRS-2,EA1AAA*:x", wide), "-own packet");
    eq("cross owncall mode, not named", cross("EA7KDU-7>APLJRT,WIDE1-1:x", own),           "-not for this mode");
    eq("cross owncall mode, named",     cross("EA7KDU-7>APLJRT,EA7JRS-2:x", own),          "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    { DigiConfig off = wide; off.mode = DIGI_OFF; ok("cross off", cross("EA7KDU-7>APLJRT:x", off)[0] == '-'); }
    { DigiConfig noTrap = wide; noTrap.trapExcess = false; ok("cross abusive, no trap", cross("EA7KDU-7>APLJRT,WIDE7-7:x", noTrap)[0] == '-'); }
    eq("cross abusive, trapped",        cross("EA7KDU-7>APLJRT,WIDE7-7:x", wide),          "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("cross full path",               cross("EA7KDU-7>APLJRT,A1A,B1B,C1C,D1D,E1E,F1F,G1G,H1H*:x", wide), "-path used up");

    // --- indicativo propio y alias
    eq("own call",          digi("EA7KDU-7>APLJRT,EA7JRS-2,WIDE2-1:x", own),    "EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x");
    eq("own mode WIDE",     digi("EA7KDU-7>APLJRT,WIDE1-1:x", own),             "-not for this mode");
    eq("own call in fill",  digi("EA7KDU-7>APLJRT,EA7JRS-2:x", fill),           "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    DigiConfig al = wide; al.aliases.push_back("ESP"); al.aliases.push_back("CADIZ");
    eq("alias subst",       digi("EA7KDU-7>APLJRT,CADIZ:x", al),                "EA7KDU-7>APLJRT,EA7JRS-2*:x");
    eq("alias n-N",         digi("EA7KDU-7>APLJRT,ESP2-2:x", al),               "EA7KDU-7>APLJRT,EA7JRS-2*,ESP2-1:x");
    eq("digi off",          digi("EA7KDU-7>APLJRT,WIDE1-1:x", DigiConfig()),    "-digi off");

    // --- ruta llena: se descuenta sin insertar
    eq("path full",         digi("EA7KDU-7>APLJRT,A1A,B1B,C1C,D1D,E1E,F1F,G1G*,WIDE2-2:x", wide),
                            "EA7KDU-7>APLJRT,A1A,B1B,C1C,D1D,E1E,F1F,G1G*,WIDE2-1:x");

    // --- duplicados
    DupeCache dc(4);
    const uint32_t k1 = dupeKey(parse("EA7KDU-7>APLJRT,WIDE1-1:hello"));
    ok("dupe same via other path", k1 == dupeKey(parse("EA7KDU-7>APLJRT,EA1AAA*,WIDE2-1:hello  \r\n")));
    ok("dupe differs", k1 != dupeKey(parse("EA7KDU-7>APLJRT,WIDE1-1:hello2")));
    ok("dupe first", !dc.check(k1, 1000, 30000));
    ok("dupe second", dc.check(k1, 20000, 30000));
    ok("dupe expired", !dc.check(k1, 31001, 30000));
    ok("dupe wrap ms", !DupeCache(2).check(k1, 0xFFFFFFF0u, 30000));
    { DupeCache w(2); w.add(k1, 0xFFFFFFF0u); ok("dupe across rollover", w.seen(k1, 100, 30000)); }

    // --- viscoso
    ViscousQueue vq(2);
    std::string o;
    ok("visc hold", vq.hold(k1, "PKT1", 1000, 5000));
    ok("visc not due", !vq.pop(5999, o));
    ok("visc due", vq.pop(6000, o) && o == "PKT1");
    ok("visc empty", !vq.pop(99999, o));
    vq.hold(k1, "PKT1", 1000, 5000);
    ok("visc cancel", vq.cancel(k1) && !vq.pop(7000, o));
    ok("visc full", vq.hold(1, "a", 0, 1) && vq.hold(2, "b", 0, 1) && !vq.hold(3, "c", 0, 1));

    // --- limites
    RateLimiter rl(8);
    int n = 0; for (int i = 0; i < 10; i++) if (rl.allow(1000 + i, 3)) n++;
    ok("rate 3/min", n == 3);
    ok("rate after a minute", rl.allow(62000, 3));
    ok("rate unlimited", RateLimiter(2).allow(0, 0));
    SourceLimiter sl(4);
    ok("src 1", sl.allow("EA7KDU-7", 0, 2)); ok("src 2", sl.allow("ea7kdu-7", 10, 2)); ok("src 3 blocked", !sl.allow("EA7KDU-7", 20, 2));
    ok("src other", sl.allow("EA7AAA", 20, 2)); ok("src reset", sl.allow("EA7KDU-7", 60001, 2));

    // --- oidas
    HeardTable ht(3);
    ht.heard("EA7KDU-7", 0, 1000); ht.heard("EA7FAR", 3, 1000);
    ok("heard direct", ht.recently("ea7kdu-7", 2000, 3600000, 0));
    ok("heard too far", !ht.recently("EA7FAR", 2000, 3600000, 2));
    ok("heard any hops", ht.recently("EA7FAR", 2000, 3600000, -1));
    ok("heard expired", !ht.recently("EA7KDU-7", 3601001, 3600000, 0));
    ok("not heard", !ht.recently("EA7NONE", 2000, 3600000, -1));
    ht.heard("EA7KDU-7", 2, 1500);
    ok("direct kept over later digi copy", ht.recently("EA7KDU-7", 2000, 3600000, 0));
    ht.heard("X1X", 0, 5000); ht.heard("Y1Y", 0, 6000);     // tabla de 3: desaloja la mas antigua (EA7FAR)
    ok("evicts oldest", !ht.recently("EA7FAR", 6500, 3600000, -1) && ht.recently("Y1Y", 6500, 3600000, 0));

    // --- RF -> IS
    std::string g;
    ok("rf2is ok", rfToIs(parse("EA7KDU-7>APLJRT,WIDE1-1:!pos"), "ea7jrs-10", true, g) == GATE_OK);
    eq("rf2is qAR", g, "EA7KDU-7>APLJRT,WIDE1-1,qAR,EA7JRS-10:!pos");
    rfToIs(parse("EA7KDU-7>APLJRT:!pos"), "EA7JRS-10", false, g);
    eq("rf2is qAO", g, "EA7KDU-7>APLJRT,qAO,EA7JRS-10:!pos");
    ok("rf2is NOGATE", rfToIs(parse("EA7KDU-7>APLJRT,WIDE1-1,NOGATE:!pos"), "EA7JRS-10", true, g) == GATE_NO_PATH);
    ok("rf2is RFONLY", rfToIs(parse("EA7KDU-7>APLJRT,RFONLY:!pos"), "EA7JRS-10", true, g) == GATE_NO_PATH);
    ok("rf2is TCPIP", rfToIs(parse("EA7KDU-7>APLJRT,TCPIP*:!pos"), "EA7JRS-10", true, g) == GATE_NO_PATH);
    ok("rf2is query", rfToIs(parse("EA7KDU-7>APLJRT:?IGATE?"), "EA7JRS-10", true, g) == GATE_NO_QUERY);
    ok("rf2is own", rfToIs(parse("EA7JRS-10>APLJRG:!pos"), "EA7JRS-10", true, g) == GATE_NO_OWN);
    ok("rf2is 3rd from IS", rfToIs(parse("EA7AAA-10>APLJRT:}EA5XYZ>APRS,TCPIP,EA7AAA-10*::EA7KDU-7 :hi"), "EA7JRS-10", true, g) == GATE_NO_PATH);
    ok("rf2is 3rd from RF", rfToIs(parse("EA7AAA-1>APLJRT:}EA5XYZ>APRS,WIDE1-1:!pos"), "EA7JRS-10", true, g) == GATE_OK);
    eq("rf2is 3rd inner", g, "EA5XYZ>APRS,WIDE1-1,qAR,EA7JRS-10:!pos");

    // --- IS -> RF
    IsToRfConfig ic; ic.mycall = "EA7JRS-10"; ic.tocall = "APLJRG"; ic.path = "WIDE1-1";
    HeardTable h2(8);
    h2.heard("EA7KDU-7", 0, 1000);
    ok("is2rf msg", isToRf(parse("EA5XYZ>APRS,TCPIP*,qAC,T2SPAIN::EA7KDU-7 :QSL 73{12"), ic, h2, 2000, g) == GATE_OK);
    eq("is2rf third party", g, "EA7JRS-10>APLJRG,WIDE1-1:}EA5XYZ>APRS,TCPIP,EA7JRS-10*::EA7KDU-7 :QSL 73{12");
    ok("is2rf not heard", isToRf(parse("EA5XYZ>APRS,TCPIP*::EA7NONE  :hi"), ic, h2, 2000, g) == GATE_NO_NOTHEARD);
    h2.heard("EA7LOC", 0, 1500);
    ok("is2rf sender local", isToRf(parse("EA7LOC>APRS,TCPIP*::EA7KDU-7 :hi"), ic, h2, 2000, g) == GATE_NO_LOCAL);
    ok("is2rf TCPXX", isToRf(parse("EA5XYZ>APRS,TCPXX*::EA7KDU-7 :hi"), ic, h2, 2000, g) == GATE_NO_PATH);
    ok("is2rf NOGATE", isToRf(parse("EA5XYZ>APRS,NOGATE,qAR,X1X::EA7KDU-7 :hi"), ic, h2, 2000, g) == GATE_NO_PATH);
    ok("is2rf to me", isToRf(parse("EA5XYZ>APRS,TCPIP*::EA7JRS-10:hi"), ic, h2, 2000, g) == GATE_NO_OWN);
    ok("is2rf pos off", isToRf(parse("EA5XYZ>APRS,TCPIP*:!3632.11N/00617.40W-"), ic, h2, 2000, g) == GATE_NO_TYPE);
    ic.objects = true;
    ok("is2rf obj on", isToRf(parse("EA5XYZ>APRS,TCPIP*:;LEADER   *092345z3632.11N/00617.40W-"), ic, h2, 2000, g) == GATE_OK);
    ok("is2rf status never", isToRf(parse("EA5XYZ>APRS,TCPIP*:>status"), ic, h2, 2000, g) == GATE_NO_TYPE);
    ic.messages = false;
    ok("is2rf msgs off", isToRf(parse("EA5XYZ>APRS,TCPIP*::EA7KDU-7 :hi"), ic, h2, 2000, g) == GATE_NO_TYPE);
    ic.messages = true; ic.maxHops = 0;
    h2.heard("EA7TWO", 2, 1800);
    ok("is2rf too many hops", isToRf(parse("EA5XYZ>APRS,TCPIP*::EA7TWO   :hi"), ic, h2, 2000, g) == GATE_NO_NOTHEARD);
    eq("addressee", messageAddressee(parse("A1A>B::EA7KDU-7 :x")), "EA7KDU-7");
    eq("addressee none", messageAddressee(parse("A1A>B:!pos")), "");

    // --- Mic-E (estado en el destino; ejemplos de la especificacion APRS 1.0, cap. 10)
    ok("mic-e off duty",  micEStatus(parse("EA7KDU-9>SVQTXW,WIDE1-1:`(_fn\"Oj/]test")) == 7);
    ok("mic-e emergency", micEStatus(parse("EA7KDU-9>36L3XW,WIDE1-1:`(_fn\"Oj/]help")) == 0 && micEEmergency(parse("EA7KDU-9>363352:'(_fn\"Oj/")));
    ok("mic-e priority",  micEStatus(parse("EA7KDU-9>36S3XW:`(_fn\"Oj/")) == 1);
    ok("mic-e en route",  micEStatus(parse("EA7KDU-9>SV63XW:`(_fn\"Oj/")) == 6);
    ok("mic-e custom",    micEStatus(parse("EA7KDU-9>AB63XW:`(_fn\"Oj/")) == 8);
    ok("mic-e with ssid", micEStatus(parse("EA7KDU-9>363352-2:`(_fn\"Oj/")) == 0);
    ok("not mic-e (position to numeric-looking tocall)", micEStatus(parse("EA7KDU-9>363352:!3632.11N/00617.40W-")) == -1);
    ok("mic-e mixed std/custom = unknown", micEStatus(parse("EA7KDU-9>AP63XW:`(_fn\"Oj/")) == 9 && !micEEmergency(parse("EA7KDU-9>AP63XW:`(_fn\"Oj/")));
    ok("not mic-e (bytes 4-6 cannot be A-K)", micEStatus(parse("EA7KDU-9>363AB2:`(_fn\"Oj/")) == -1);
    ok("not mic-e (short)",  micEStatus(parse("EA7KDU-9>363352:`ab")) == -1);
    ok("mic-e third party", micEStatus(parse("EA7AAA-10>APLJRT:}EA7KDU-9>363352,TCPIP,EA7AAA-10*:`(_fn\"Oj/")) == 0);
    eq("mic-e text", micEStatusText(0), "Emergency");

    // --- baliza horaria
    {
        std::string p = "EA7JRS-10>APLJRG,WIDE2-1:=L5L!!<*e7&  Q";
        ok("stamp ok", stampPosition(p, 9, 3, 7));
        eq("stamp =", p.c_str(), "EA7JRS-10>APLJRG,WIDE2-1:@090307hL5L!!<*e7&  Q");
        ok("stamp twice", !stampPosition(p, 9, 3, 8));
        std::string q = "EA7JRS-10>APLJRG:!4903.50N/07201.75W-x";
        ok("stamp ! ok", stampPosition(q, 23, 59, 59));
        eq("stamp !", q.c_str(), "EA7JRS-10>APLJRG:/235959h4903.50N/07201.75W-x");
        std::string r = "EA7JRS-10>APLJRG:>status", r0 = r;
        ok("stamp status", !stampPosition(r, 1, 2, 3) && r == r0);
        std::string t = "EA7JRS-10>APLJRG:=L5L!!<*e7&  Q", t0 = t;
        ok("stamp bad hour", !stampPosition(t, 24, 0, 0) && t == t0);
        ok("stamp bad second", !stampPosition(t, 0, 0, 60) && t == t0);
        std::string u = "no colon";
        ok("stamp no info", !stampPosition(u, 1, 1, 1));
    }

    // --- posicion sin comprimir (para las extensiones de datos PHG / DFS)
    {
        eq("plain APRS101", plainPosition(49.0 + 3.50 / 60, -(72.0 + 1.75 / 60), '/', '-').c_str(), "4903.50N/07201.75W-");
        eq("plain south east", plainPosition(-33.4489, 151.2093, 'L', '&').c_str(), "3326.93SL15112.56E&");
        eq("plain carry", plainPosition(36.999999, 5.999999, '/', '#').c_str(), "3700.00N/00600.00E#");
        eq("plain amb 1", plainPosition(49.0 + 3.50 / 60, -(72.0 + 1.75 / 60), '/', '-', 1).c_str(), "4903.5 N/07201.7 W-");
        eq("plain amb 2", plainPosition(49.0 + 3.50 / 60, -(72.0 + 1.75 / 60), '/', '-', 2).c_str(), "4903.  N/07201.  W-");
        eq("plain amb 3", plainPosition(49.0 + 3.50 / 60, -(72.0 + 1.75 / 60), '/', '-', 3).c_str(), "490 .  N/0720 .  W-");
        eq("plain amb 4", plainPosition(49.0 + 3.50 / 60, -(72.0 + 1.75 / 60), '/', '-', 4).c_str(), "49  .  N/072  .  W-");
        ok("plain bad", plainPosition(91, 0, '/', '-').empty() && plainPosition(0, 181, '/', '-').empty());
        // ejemplo de APRS101 (cap. 9): "/5L!!<*e7>7P[" = 49 30' N, 72 45' W, simbolo '>'
        std::string p = "EA7JRS-10>APLJRG,WIDE2-1:=/5L!!<*e7>7P[PHG5132 comentario";
        ok("to plain ok", compressedToPlain(p));
        eq("to plain", p.c_str(), "EA7JRS-10>APLJRG,WIDE2-1:=4930.00N/07245.00W>PHG5132 comentario");
        ok("to plain twice", !compressedToPlain(p));               // ya esta sin comprimir
        std::string o = "EA7JRS-10>APLJRG:!b5L!!<*e7#  Q";            // superposicion '1' (viaja como 'b')
        ok("to plain overlay", compressedToPlain(o));
        eq("to plain overlay digit", o.c_str(), "EA7JRS-10>APLJRG:!4930.00N107245.00W#");
        std::string s = "EA7JRS-10>APLJRG:>status", s0 = s;
        ok("to plain status", !compressedToPlain(s) && s == s0);
        std::string h = "EA7JRS-10>APLJRG:@090307h/5L!!<*e7>7P[", h0 = h;
        ok("to plain stamped", !compressedToPlain(h) && h == h0);    // con hora: se convierte antes de ponerla
        std::string k = "EA7JRS-10>APLJRG:=/5L!", k0 = k;
        ok("to plain short", !compressedToPlain(k) && k == k0);
    }

    {
        int last = -1;
        ok("due off", !timeBeaconDue(0, 12, 0, 12, 0, 0, last));
        ok("hourly not yet", !timeBeaconDue(1, 0, 30, 9, 29, 59, last));
        ok("hourly due", timeBeaconDue(1, 0, 30, 9, 30, 0, last));
        ok("hourly once", !timeBeaconDue(1, 0, 30, 9, 30, 1, last));
        ok("hourly next minute", !timeBeaconDue(1, 0, 30, 9, 31, 0, last));
        ok("hourly next hour", timeBeaconDue(1, 0, 30, 10, 30, 3, last));
        ok("hourly late in the minute", (last = -1, !timeBeaconDue(1, 0, 30, 11, 30, 10, last)));
        last = -1;
        ok("daily other hour", !timeBeaconDue(2, 12, 0, 11, 0, 0, last));
        ok("daily due", timeBeaconDue(2, 12, 0, 12, 0, 2, last));
        ok("daily once", !timeBeaconDue(2, 12, 0, 12, 0, 5, last));
        ok("daily next day", (timeBeaconDue(2, 12, 0, 12, 1, 0, last), timeBeaconDue(2, 12, 0, 12, 0, 0, last)));
        ok("bad time", !timeBeaconDue(1, 0, 30, 25, 30, 0, last));
    }

    // --- indicativo real con uno tactico
    DigiConfig tac = wide; tac.mycall = "DIGI1"; tac.owncalls.push_back("EA7JRS-2");
    eq("tactical: own real call as source",   digi("EA7JRS-2>APLJRG,EA1AAA*,WIDE2-1:x", tac),   "-own packet");
    eq("tactical: real call already used",    digi("EA7KDU-7>APLJRT,EA7JRS-2*,WIDE2-1:x", tac), "-own packet");
    eq("tactical: path names the real call",  digi("EA7KDU-7>APLJRT,ea7jrs-2:x", tac),          "EA7KDU-7>APLJRT,DIGI1*:x");
    eq("tactical: others still repeated",     digi("EA7KDU-7>APLJRT,WIDE1-1:x", tac),           "EA7KDU-7>APLJRT,DIGI1*:x");
    DigiConfig emptyOwn = wide; emptyOwn.owncalls.push_back("");
    eq("empty own call ignored",              digi("EA7KDU-7>APLJRT,WIDE1-1:x", emptyOwn),      "EA7KDU-7>APLJRT,EA7JRS-2*:x");

    // --- servidor regional
    eq("srv Cadiz",     regionalServer(36.53, -6.29),   "euro.aprs2.net");
    eq("srv Canarias",  regionalServer(28.1, -15.4),    "euro.aprs2.net");
    eq("srv Chile",     regionalServer(-33.4, -70.6),   "soam.aprs2.net");
    eq("srv New York",  regionalServer(40.7, -74.0),    "noam.aprs2.net");
    eq("srv Mexico",    regionalServer(19.4, -99.1),    "noam.aprs2.net");
    eq("srv Hawaii",    regionalServer(21.3, -157.8),   "noam.aprs2.net");
    eq("srv Tokyo",     regionalServer(35.7, 139.7),    "asia.aprs2.net");
    eq("srv Sydney",    regionalServer(-33.9, 151.2),   "aunz.aprs2.net");
    eq("srv Auckland",  regionalServer(-36.8, 174.8),   "aunz.aprs2.net");
    eq("srv Cape Town", regionalServer(-33.9, 18.4),    "euro.aprs2.net");
    eq("srv Nairobi",   regionalServer(-1.3, 36.8),     "euro.aprs2.net");
    eq("srv Madagascar",regionalServer(-18.9, 47.5),    "euro.aprs2.net");
    eq("srv Dubai",     regionalServer(25.2, 55.3),     "asia.aprs2.net");
    eq("srv no position", regionalServer(0, 0),         "rotate.aprs2.net");

    printf("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}

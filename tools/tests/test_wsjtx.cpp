/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Lector de los datagramas UDP de WSJT-X. Los datagramas de prueba se arman aqui con la disposicion de
 * NetworkMessage.hpp de WSJT-X (la misma que emite la app Android, core/Spots.kt).
 *   g++ -std=c++17 -Wall -Wextra -Werror -Ilib/aprs_gate tools/tests/test_wsjtx.cpp lib/aprs_gate/wsjtx_udp.cpp -o t && ./t
 */
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "wsjtx_udp.h"

using namespace WsjtxUdp;
static int ok = 0, bad = 0;
#define CHECK(name, cond) do { if (cond) ok++; else { bad++; printf("FALLO %s\n", name); } } while (0)

struct Msg {
    std::vector<uint8_t> b;
    Msg(uint32_t type, const char* id, uint32_t schema = 2) { u32(0xADBCCBDAu); u32(schema); u32(type); utf8(id); }
    Msg& u8(uint8_t v) { b.push_back(v); return *this; }
    Msg& u32(uint32_t v) { for (int s = 24; s >= 0; s -= 8) b.push_back((uint8_t)(v >> s)); return *this; }
    Msg& u64(uint64_t v) { u32((uint32_t)(v >> 32)); return u32((uint32_t)v); }
    Msg& dbl(double d) { uint64_t v; memcpy(&v, &d, 8); return u64(v); }
    Msg& utf8(const char* s) { u32((uint32_t)strlen(s)); for (const char* p = s; *p; p++) b.push_back((uint8_t)*p); return *this; }
};
static Msg status(uint64_t dial, const char* mode) { Msg m(1, "WSJT-X"); m.u64(dial).utf8(mode).utf8("").utf8("").utf8(mode).u8(0).u8(0).u8(1); return m; }
static Msg decode(bool isNew, uint32_t t, int snr, uint32_t df, const char* marker, const char* text) {
    Msg m(2, "WSJT-X"); m.u8(isNew).u32(t).u32((uint32_t)snr).dbl(0.3).u32(df).utf8(marker).utf8(text).u8(0).u8(0); return m;
}
static Msg wspr(bool isNew, uint32_t t, int snr, uint64_t f, const char* call, const char* grid, int dbm) {
    Msg m(10, "WSJT-X"); m.u8(isNew).u32(t).u32((uint32_t)snr).dbl(0.1).u64(f).u32(0).utf8(call).utf8(grid).u32((uint32_t)dbm).u8(0); return m;
}

int main() {
    std::string c, l; int p;
    CHECK("CQ", parseMessage("CQ EA7JRS IM67", c, l, p) && c == "EA7JRS" && l == "IM67" && p == -1);
    CHECK("CQ DX", parseMessage("CQ DX EA7JRS IM67", c, l, p) && c == "EA7JRS" && l == "IM67");
    CHECK("CQ POTA", parseMessage("CQ POTA EA7JRS/P IM67", c, l, p) && c == "EA7JRS/P");
    CHECK("respuesta con locator", parseMessage("EA1ABC EA7JRS IM67", c, l, p) && c == "EA7JRS" && l == "IM67");
    CHECK("informe", !parseMessage("EA1ABC EA7JRS -12", c, l, p));
    CHECK("RR73", !parseMessage("EA1ABC EA7JRS RR73", c, l, p));
    CHECK("73", !parseMessage("EA1ABC EA7JRS 73", c, l, p));
    CHECK("FST4W", parseMessage("EA7JRS IM67 20", c, l, p) && c == "EA7JRS" && l == "IM67" && p == 20);
    CHECK("FST4W con locator de 6", parseMessage("<EA7JRS/P> IM67NG 10", c, l, p) && c == "EA7JRS/P" && l == "IM67NG" && p == 10);
    CHECK("potencia absurda", !parseMessage("EA7JRS IM67 99", c, l, p));
    CHECK("solo locator", !parseMessage("IM67", c, l, p));
    CHECK("texto libre", !parseMessage("TNX 73 GL", c, l, p));
    CHECK("minusculas", parseMessage("cq ea7jrs im67", c, l, p) && c == "EA7JRS" && l == "IM67");
    CHECK("vacio", !parseMessage("", c, l, p));

    CHECK("lista", inList("EA7JRS", "EA1ABC, EA7JRS") && inList("EA7JRS/P", "ea7jrs") && inList("F/EA7JRS", "EA7JRS-10") && !inList("EA7JRX", "EA7JRS") && !inList("EA7JRS", ""));

    Reader r; Spot s;
    Msg m = decode(true, 36000000, -12, 1500, "~", "CQ EA7JRS IM67");
    CHECK("decode sin dial", r.feed(m.b.data(), m.b.size(), s) && s.call == "EA7JRS" && s.locator == "IM67" && s.mode == "FT8" && s.snr == -12 && s.freqHz == 0 && s.msOfDay == 36000000);
    m = status(14074000ULL, "FT8");
    CHECK("status", !r.feed(m.b.data(), m.b.size(), s) && r.dialHz() == 14074000ULL && r.mode() == "FT8");
    m = decode(true, 36015000, 3, 1234, "~", "EA1ABC EA7XYZ IM76");
    CHECK("decode con dial", r.feed(m.b.data(), m.b.size(), s) && s.call == "EA7XYZ" && s.freqHz == 14075234ULL && s.snr == 3);
    m = decode(false, 36015000, 3, 1234, "~", "CQ EA7JRS IM67");
    CHECK("repeticion no", !r.feed(m.b.data(), m.b.size(), s));
    m = decode(true, 36015000, 3, 1234, "~", "EA1ABC EA7XYZ RR73");
    CHECK("sin locator no", !r.feed(m.b.data(), m.b.size(), s));
    m = decode(true, 1, -5, 900, "+", "CQ EA7JRS IM67");
    CHECK("FT4", r.feed(m.b.data(), m.b.size(), s) && s.mode == "FT4");
    m = status(474200ULL, "FST4W");
    r.feed(m.b.data(), m.b.size(), s);
    m = decode(true, 2, -28, 1500, "`", "EA7JRS IM67 23");
    CHECK("FST4W", r.feed(m.b.data(), m.b.size(), s) && s.mode == "FST4W" && s.powerDbm == 23 && s.freqHz == 475700ULL && s.snr == -28);
    m = wspr(true, 3, -21, 14097100ULL, "EA7JRS", "IM67", 10);
    CHECK("WSPR", r.feed(m.b.data(), m.b.size(), s) && s.mode == "WSPR" && s.call == "EA7JRS" && s.locator == "IM67" && s.powerDbm == 10 && s.freqHz == 14097100ULL && s.snr == -21);
    m = wspr(true, 3, -21, 14097100ULL, "<...>", "IM67", 10);
    CHECK("WSPR con hash sin resolver", !r.feed(m.b.data(), m.b.size(), s));

    // datagramas malos
    std::vector<uint8_t> cut(m.b.begin(), m.b.begin() + 20);
    CHECK("cortado", !r.feed(cut.data(), cut.size(), s));
    uint8_t junk[40]; memset(junk, 0x55, sizeof(junk));
    CHECK("basura", !r.feed(junk, sizeof(junk), s));
    Msg old(2, "WSJT-X", 9);
    CHECK("esquema desconocido", !r.feed(old.b.data(), old.b.size(), s));
    Msg big(2, "WSJT-X"); big.u8(1).u32(0).u32(0).dbl(0).u32(0).utf8("~").u32(0x00FFFFFFu);
    CHECK("longitud falsa", !r.feed(big.b.data(), big.b.size(), s));
    CHECK("vacio", !r.feed(nullptr, 0, s));
    Msg hb(0, "WSJT-X"); hb.u32(3).utf8("2.7.0").utf8("");
    const uint32_t before = r.datagrams();
    CHECK("heartbeat cuenta", !r.feed(hb.b.data(), hb.b.size(), s) && r.datagrams() == before + 1);

    printf(bad ? "%d FALLOS\n" : "%d comprobaciones correctas\n", bad ? bad : ok);
    return bad ? 1 : 0;
}

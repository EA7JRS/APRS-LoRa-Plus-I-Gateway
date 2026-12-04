/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Balizas CW con locator. Ver cw_spot.h
 */
#include <math.h>
#include <stdio.h>
#include "cw_spot.h"
#include "rotor_follow.h"

namespace CwSpot {

    bool find(const std::string& text, Spot& out) {
        char call[12] = "", loc[12] = "";
        if (!RotorFollow::parseCwBeacon(text.c_str(), call, sizeof(call), loc, sizeof(loc)) || call[0] == '\0') return false;
        double lat = 0, lon = 0;
        if (!RotorFollow::locatorToLatLon(loc, lat, lon)) return false;
        out.call = call; out.locator = loc; out.lat = lat; out.lon = lon;
        return true;
    }

    bool Dedupe::accept(const std::string& call, uint32_t nowMs) {
        for (int i = 0; i < N; i++) {
            if (!e[i].used || e[i].call != call) continue;
            if (nowMs - e[i].at < hold) return false;
            e[i].at = nowMs;
            return true;
        }
        e[next] = { call, nowMs, true };
        next = (next + 1) % N;
        return true;
    }

    std::string aprsLat(double lat) {
        const char h = lat < 0 ? 'S' : 'N';
        double a = fabs(lat);
        if (a > 90.0) a = 90.0;
        int deg = (int)a;
        double min = (a - deg) * 60.0;
        if (min >= 59.995) { min = 0.0; if (deg < 90) deg++; }
        char b[16];
        snprintf(b, sizeof(b), "%02d%05.2f%c", deg, min, h);
        return b;
    }

    std::string aprsLon(double lon) {
        const char h = lon < 0 ? 'W' : 'E';
        double a = fabs(lon);
        if (a > 180.0) a = 180.0;
        int deg = (int)a;
        double min = (a - deg) * 60.0;
        if (min >= 59.995) { min = 0.0; if (deg < 180) deg++; }
        char b[16];
        snprintf(b, sizeof(b), "%03d%05.2f%c", deg, min, h);
        return b;
    }

    std::string object(const Spot& s, int hour, int minute, int second, long freqHz, int rssiDbm, int wpm) {
        std::string name = "CW-" + s.call;
        if (name.size() > 9) name.resize(9);
        while (name.size() < 9) name += ' ';
        char head[24], tail[64];
        snprintf(head, sizeof(head), "*%02d%02d%02dh", hour % 24, minute % 60, second % 60);
        snprintf(tail, sizeof(tail), "m CW %ld.%03ld %s %ddBm %dwpm", freqHz / 1000000L, (freqHz % 1000000L) / 1000L, s.locator.c_str(), rssiDbm, wpm);
        return ";" + name + head + aprsLat(s.lat) + "/" + aprsLon(s.lon) + tail;
    }

}

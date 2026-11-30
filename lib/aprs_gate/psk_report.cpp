/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Informes de recepcion para PSK Reporter (ver psk_report.h).
 */
#include "psk_report.h"
#include <ctype.h>
#include <math.h>
#include <string.h>

namespace PskReport {

    static const uint32_t ENTERPRISE = 30351;       // 0x0000768F
    static const uint16_t TPL_RECEIVER = 0x9992, TPL_SENDER = 0x9993;
    // campos de PSK Reporter (30351.x)
    enum { F_SENDER_CALL = 1, F_RECEIVER_CALL = 2, F_SENDER_LOC = 3, F_RECEIVER_LOC = 4, F_FREQUENCY = 5, F_SNR = 6,
           F_SOFTWARE = 8, F_ANTENNA = 9, F_MODE = 10, F_SOURCE = 11 };

    std::string locator(double lat, double lon) {
        if (!(lat > -90.0 && lat < 90.0 && lon >= -180.0 && lon < 180.0)) return "";
        if (fabs(lat) < 0.001 && fabs(lon) < 0.001) return "";
        double x = lon + 180.0, y = lat + 90.0;
        std::string l(6, ' ');
        l[0] = (char)('A' + (int)(x / 20.0));       l[1] = (char)('A' + (int)(y / 10.0));
        x = fmod(x, 20.0);                           y = fmod(y, 10.0);
        l[2] = (char)('0' + (int)(x / 2.0));        l[3] = (char)('0' + (int)y);
        x = fmod(x, 2.0);                            y = fmod(y, 1.0);
        l[4] = (char)('a' + (int)(x * 12.0));       l[5] = (char)('a' + (int)(y * 24.0));
        return l;
    }

    bool validCall(const std::string& call) {
        if (call.size() < 3 || call.size() > 10) return false;
        bool letter = false, digit = false;
        for (size_t i = 0; i < call.size(); i++) {
            const unsigned char c = (unsigned char)call[i];
            if (isalpha(c)) letter = true;
            else if (isdigit(c)) digit = true;
            else if (c != '/') return false;
        }
        return letter && digit && call[0] != '/' && call[call.size() - 1] != '/';
    }

    // ---- escritor con control de espacio ----------------------------------------------------------------------------
    struct Writer {
        uint8_t* b; size_t cap, n; bool ok;
        Writer(uint8_t* buf, size_t c) : b(buf), cap(c), n(0), ok(true) {}
        void u8(uint8_t v)   { if (n + 1 > cap) { ok = false; return; } b[n++] = v; }
        void u16(uint16_t v) { u8((uint8_t)(v >> 8)); u8((uint8_t)v); }
        void u32(uint32_t v) { u16((uint16_t)(v >> 16)); u16((uint16_t)v); }
        void str(const std::string& s) {            // un byte de longitud y los datos
            const size_t len = s.size() > 254 ? 254 : s.size();
            u8((uint8_t)len);
            for (size_t i = 0; i < len; i++) u8((uint8_t)s[i]);
        }
        void pad4(size_t from) { while ((n - from) % 4) u8(0); }
        void setLen(size_t at, size_t from) { if (ok && at + 1 < cap) { const size_t l = n - from; b[at] = (uint8_t)(l >> 8); b[at + 1] = (uint8_t)l; } }
        void field(uint16_t id, uint16_t len) { u16((uint16_t)(0x8000 | id)); u16(len); u32(ENTERPRISE); }
    };

    size_t build(uint8_t* buf, size_t cap, const Receiver& rx, const Spot* spots, size_t n, bool withLocator,
                 uint32_t nowUnix, uint32_t sequence, uint32_t sessionId) {
        if (!buf || rx.call.empty() || rx.locator.empty() || rx.software.empty() || n == 0) return 0;
        Writer w(buf, cap);
        const bool ant = !rx.antenna.empty();
        // cabecera IPFIX
        w.u16(0x000A); w.u16(0); w.u32(nowUnix); w.u32(sequence); w.u32(sessionId);

        // descriptor del registro del receptor (plantilla de opciones)
        size_t s = w.n;
        w.u16(0x0003); w.u16(0); w.u16(TPL_RECEIVER); w.u16(ant ? 4 : 3); w.u16(1);
        w.field(F_RECEIVER_CALL, 0xFFFF); w.field(F_RECEIVER_LOC, 0xFFFF); w.field(F_SOFTWARE, 0xFFFF);
        if (ant) w.field(F_ANTENNA, 0xFFFF);
        w.u16(0);                                   // relleno
        w.setLen(s + 2, s);

        // descriptor de los informes: indicativo, frecuencia, SNR, modo, fuente, [locator], hora
        s = w.n;
        w.u16(0x0002); w.u16(0); w.u16(TPL_SENDER); w.u16(withLocator ? 7 : 6);
        w.field(F_SENDER_CALL, 0xFFFF); w.field(F_FREQUENCY, 4); w.field(F_SNR, 1); w.field(F_MODE, 0xFFFF); w.field(F_SOURCE, 1);
        if (withLocator) w.field(F_SENDER_LOC, 0xFFFF);
        w.u16(150); w.u16(4);                       // flowStartSeconds
        w.setLen(s + 2, s);

        // registro del receptor
        s = w.n;
        w.u16(TPL_RECEIVER); w.u16(0);
        w.str(rx.call); w.str(rx.locator); w.str(rx.software);
        if (ant) w.str(rx.antenna);
        w.pad4(s);
        w.setLen(s + 2, s);

        // informes, uno detras de otro; el relleno va solo al final del bloque
        s = w.n;
        w.u16(TPL_SENDER); w.u16(0);
        for (size_t i = 0; i < n; i++) {
            w.str(spots[i].call); w.u32(spots[i].freqHz); w.u8((uint8_t)spots[i].snr); w.str(spots[i].mode);
            w.u8(1);                                // informationSource = 1: decodificado automaticamente
            if (withLocator) w.str(spots[i].locator);
            w.u32(spots[i].time);
        }
        w.pad4(s);
        w.setLen(s + 2, s);

        if (!w.ok) return 0;
        buf[2] = (uint8_t)(w.n >> 8); buf[3] = (uint8_t)w.n;
        return w.n;
    }

    // ---- cola -------------------------------------------------------------------------------------------------------

    uint32_t Queue::key(const Spot& s) {            // indicativo + banda (MHz enteros)
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < s.call.size(); i++) { h ^= (uint8_t)toupper((unsigned char)s.call[i]); h *= 16777619u; }
        h ^= (s.freqHz / 1000000u); h *= 16777619u;
        return h ? h : 1;
    }

    bool Queue::add(const Spot& in, uint32_t nowUnix) {
        if (!validCall(in.call) || in.freqHz == 0 || in.mode.empty()) return false;
        Spot s = in;
        for (size_t i = 0; i < s.call.size(); i++) s.call[i] = (char)toupper((unsigned char)s.call[i]);
        if (s.time == 0) s.time = nowUnix;
        const uint32_t k = key(s);
        for (size_t i = 0; i < sent.size(); i++)                                 // ya informado en la ultima hora
            if (sent[i].used && sent[i].hash == k && (uint32_t)(nowUnix - sent[i].time) < 3600u) return false;
        for (size_t i = 0; i < spots.size(); i++) {
            if (key(spots[i]) == k) {                                             // ya en cola: se queda con el mejor
                if (s.snr > spots[i].snr) spots[i].snr = s.snr;
                if (spots[i].locator.empty()) spots[i].locator = s.locator;
                return false;
            }
        }
        if (spots.size() >= maxPending) return false;
        spots.push_back(s);
        return true;
    }

    bool Queue::due(uint32_t nowUnix) const {
        if (spots.empty()) return false;
        if (!everSent) return true;
        return (uint32_t)(nowUnix - lastSend) >= interval;
    }

    size_t Queue::take(uint8_t* buf, size_t cap, const Receiver& rx, uint32_t nowUnix, uint32_t sessionId, uint32_t jitterSec) {
        if (spots.empty()) return 0;
        bool allLoc = true;
        for (size_t i = 0; i < spots.size(); i++) if (spots[i].locator.empty()) allLoc = false;
        const size_t n = build(buf, cap, rx, spots.data(), spots.size(), allLoc, nowUnix, seq, sessionId);
        if (n == 0) return 0;
        for (size_t i = 0; i < spots.size() && !sent.empty(); i++) {
            sent[nextSent].hash = key(spots[i]); sent[nextSent].time = nowUnix; sent[nextSent].used = true;
            nextSent = (nextSent + 1) % sent.size();
        }
        seq += (uint32_t)spots.size();
        spots.clear();
        lastSend = nowUnix; everSent = true;
        interval = 300 + (jitterSec % 60);
        return n;
    }

}

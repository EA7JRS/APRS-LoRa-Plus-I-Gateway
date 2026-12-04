/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Que satelites del archivo de datos puede escuchar el iGate: los que bajan AX.25 en FSK / GFSK / GMSK a 9600 bd en
 * una frecuencia fija de 70 cm. De serie, solo los que anuncian digipeater o APRS; ademas, los que el usuario nombre.
 * C++ puro, sin Arduino.
 */
#ifndef SAT_PICK_H_
#define SAT_PICK_H_

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "sat_core.h"

namespace SatPick {

    constexpr int64_t BAND_LO = 430000000LL, BAND_HI = 440000000LL;

    inline bool containsNoCase(const char* text, const char* word) {
        const size_t n = strlen(word);
        if (n == 0) return false;
        for (const char* p = text; *p; p++) {
            size_t i = 0;
            while (i < n && p[i] && toupper((unsigned char)p[i]) == toupper((unsigned char)word[i])) i++;
            if (i == n) return true;
        }
        return false;
    }

    // FSK de 9600 bd con bajada fija en 70 cm (AFSK no: el chip no demodula tonos de audio)
    inline bool receivable(const SatCore::Transmitter& t) {
        if (t.baud != 9600 || t.dnLo != t.dnHi || t.dnLo < BAND_LO || t.dnLo > BAND_HI) return false;
        if (containsNoCase(t.mode, "AFSK")) return false;
        return containsNoCase(t.mode, "FSK") || containsNoCase(t.mode, "GMSK");
    }

    inline bool isDigi(const SatCore::Transmitter& t) {
        return containsNoCase(t.desc, "digi") || containsNoCase(t.desc, "APRS");
    }

    // El nombre del satelite esta en la lista del usuario (separada por comas; basta con que el nombre contenga la palabra)
    inline bool followed(const char* name, const char* list) {
        if (!list) return false;
        char word[26];
        const char* p = list;
        while (*p) {
            while (*p == ',' || *p == ' ' || *p == ';') p++;
            size_t k = 0;
            while (*p && *p != ',' && *p != ';') { if (k < sizeof(word) - 1) word[k++] = *p; p++; }
            while (k > 0 && word[k - 1] == ' ') k--;
            word[k] = '\0';
            if (k >= 3 && containsNoCase(name, word)) return true;
        }
        return false;
    }

    // Transmisor que se escucharia de ese satelite; -1 si ninguno o si el satelite no entra (ni digipeater ni en la lista).
    // ignoreList: satelites que no se escuchan aunque anuncien digipeater (p. ej. los que no usan AX.25)
    inline int pick(const SatCore::Block& b, const char* followList, const char* ignoreList = nullptr) {
        if (followed(b.name, ignoreList)) return -1;
        int digi = -1, any = -1;
        for (int i = 0; i < b.txCount; i++) {
            if (!receivable(b.tx[i])) continue;
            if (any < 0) any = i;
            if (digi < 0 && isDigi(b.tx[i])) digi = i;
        }
        if (digi >= 0) return digi;
        if (any >= 0 && followed(b.name, followList)) return any;
        return -1;
    }

    // Bloque reducido a ese transmisor, en el mismo formato del archivo (para guardarlo y releerlo con parseBlock)
    inline int formatBlock(const SatCore::Block& b, int txIdx, char* out, size_t outSize) {
        const SatCore::Transmitter& t = b.tx[txIdx];
        return snprintf(out, outSize, "S|%d|%s|U\n%s\n%s\nT|0|0|%lld|%lld|%s|%d|0|%s\n", b.noradId, b.name, b.line1, b.line2,
                        (long long)t.dnLo, (long long)t.dnHi, t.mode, t.baud, t.desc);
    }

}

#endif

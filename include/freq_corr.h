/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * Correccion global del oscilador en ppm, como en el tracker APRS LoRa+. Vale para todos los modos de la radio (APRS LoRa y
 * los que piden ajuste fino: APRS FSK 9600, CW...): cualquier frecuencia que se programe en el chip pasa por correctedHz().
 * Sin Arduino: se prueba en el PC (tools/tests/test_freq.cpp).
 */
#ifndef FREQ_CORR_H_
#define FREQ_CORR_H_

#include <stdint.h>
#include <math.h>

namespace FreqCorr {

    // Con ppm > 0 la frecuencia programada sube (el oscilador real iba por debajo del nominal). Redondeo al hercio.
    inline uint32_t correctedHz(long hz, double ppm) {
        return (uint32_t)llround((double)hz * (1.0 + ppm / 1e6));
    }

    // Lo que suma la calculadora de la WebUI: error medido (medida - esperada, Hz) en una frecuencia (MHz) -> ppm a anadir
    inline double ppmFromError(double errorHz, double freqMHz) {
        return freqMHz > 0 ? -errorHz / freqMHz : 0.0;
    }

    // Frecuencia que queda de verdad en el sintetizador del SX126x (RadioLib 8: registro = Hz * 2^25 / 32 MHz, entero; paso de 0,954 Hz)
    inline double sx126xActualHz(uint32_t hz) {
        const uint32_t frf = (uint32_t)(((uint64_t)hz << 25) / 32000000ULL);
        return (double)frf * 32000000.0 / 33554432.0;
    }
}

#endif

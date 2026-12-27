/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * APRS FSK (G3RUH) del iGate: velocidades del ecosistema y anchos de recepcion que admite el SX126x en FSK.
 * C++ puro: se prueba en el PC (tools/tests/test_fsk_params.cpp). Las mismas tablas que la WebUI (FSK_RATES, FSK_BWS).
 */
#ifndef FSK_PARAMS_H_
#define FSK_PARAMS_H_

namespace FskParams {

    // Anchos de recepcion FSK del SX1261 / SX1262 / SX1268 (hoja de datos, RxBw), en Hz. RadioLib rechaza los demas.
    static const long RX_BWS[] = { 4800, 5800, 7300, 9700, 11700, 14600, 19500, 23400, 29300, 39000, 46900, 58600, 78200,
                                   93800, 117300, 156200, 187200, 234300, 312000, 373600, 467000 };

    // El ancho admitido mas cercano: un valor escrito a mano en el JSON ya no deja el modo FSK sin arrancar.
    inline long snapRxBw(long hz) {
        long best = RX_BWS[0];
        for (long b : RX_BWS) {
            long d = b > hz ? b - hz : hz - b, db = best > hz ? best - hz : hz - best;
            if (d < db || (d == db && b > best)) best = b;      // a igual distancia, el mas ancho (no recorta la senal)
        }
        return best;
    }

    // Velocidades del perfil FSK del tracker: 9600 (G3RUH) y 4800 (el mismo formato a media velocidad: T-TWR Plus, DM-32).
    // 9600: 3 kHz. 4800: 1,2 kHz, lo que emite y espera la DM-32 (FSK48_DEV de WAVE-X+) y lo que pone el tracker al elegir 4800.
    // Ancho = Carson (7,2 kHz a 4800) mas margen para emisoras FM sin TCXO; con 14,6 kHz cabe tambien un emisor a 3 kHz.
    struct Rate { int baud; int deviationHz; long rxBwHz; };
    static const Rate RATES[] = { { 9600, 3000, 39000 }, { 4800, 1200, 14600 } };

    inline const Rate* rate(int baud) {
        for (const Rate& r : RATES) if (r.baud == baud) return &r;
        return nullptr;
    }
}

#endif

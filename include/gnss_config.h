/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 *
 * APRS LoRa+ iGate is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any
 * later version. See <https://www.gnu.org/licenses/>.
 *
 * Configuracion del receptor GNSS de la placa (u-blox M10 por UBX-CFG-VALSET; Quectel L76K y compatibles por $PCAS),
 * traida del tracker APRS LoRa+ (src/gps_utils.cpp). Solo en las placas que definen GPS_CONFIG_CONSTELLATIONS.
 */
#ifndef GNSS_CONFIG_H_
#define GNSS_CONFIG_H_

#include <stdint.h>

namespace GNSS_Rules {      // sin Arduino: se prueba en el PC (tools/tests/test_gnss.cpp)

    enum : uint8_t { GNSS_GPS = 1, GNSS_GALILEO = 2, GNSS_BEIDOU = 4, GNSS_GLONASS = 8, GNSS_QZSS = 16, GNSS_SBAS = 32 };

    // Reglas del MAX-M10S: SBAS y QZSS necesitan GPS; BeiDou B1I y GLONASS L1OF no a la vez; al menos una constelacion
    inline bool m10MaskValid(uint8_t mask) {
        if (mask == 0 || mask >= 64) return false;
        if ((mask & (GNSS_SBAS | GNSS_QZSS)) && !(mask & GNSS_GPS)) return false;
        if ((mask & GNSS_BEIDOU) && (mask & GNSS_GLONASS)) return false;
        return (mask & (GNSS_GPS | GNSS_GALILEO | GNSS_BEIDOU | GNSS_GLONASS)) != 0;
    }

    inline uint8_t mask(bool gps, bool galileo, bool beidou, bool glonass, bool qzss, bool sbas) {
        return (uint8_t)((gps ? GNSS_GPS : 0) | (galileo ? GNSS_GALILEO : 0) | (beidou ? GNSS_BEIDOU : 0) |
                         (glonass ? GNSS_GLONASS : 0) | (qzss ? GNSS_QZSS : 0) | (sbas ? GNSS_SBAS : 0));
    }

    const uint8_t M10_DEFAULT_MASK = GNSS_GPS | GNSS_GALILEO | GNSS_SBAS;

    // Anchura del pulso en microsegundos: como maximo la mitad del periodo
    inline uint32_t ppsLengthUs(int lenMs, int freqHz) {
        if (freqHz < 1) freqHz = 1;
        if (lenMs < 1) lenMs = 1;
        uint32_t us = (uint32_t)lenMs * 1000UL;
        const uint32_t maxUs = 500000UL / (uint32_t)freqHz;
        return us > maxUs ? maxUs : us;
    }

    // Periodo de medida del M10 en la estacion: de 1 a 10 s (el puerto queda a 9600 o 115200 segun responda)
    inline int m10RateMs(int requested) {
        if (requested < 1000) return 1000;
        if (requested > 10000) return 10000;
        return requested;
    }

    // UBX: suma de control Fletcher de 8 bits sobre clase, id, longitud y carga
    inline void ubxChecksum(const uint8_t* data, uint16_t len, uint8_t& ckA, uint8_t& ckB) {
        ckA = 0; ckB = 0;
        for (uint16_t i = 0; i < len; i++) { ckA = (uint8_t)(ckA + data[i]); ckB = (uint8_t)(ckB + ckA); }
    }

    // Bytes del valor de una clave de configuracion (bits 30:28): 1 y 2 = 1 byte, 3 = 2 bytes, 4 = 4 bytes
    inline uint8_t keySize(uint32_t key) {
        switch ((key >> 28) & 0x07) { case 3: return 2; case 4: return 4; default: return 1; }
    }
}

namespace GNSS_Config {

    bool    available();                    // la placa lleva un receptor que se puede configurar
    void    apply(uint32_t baud);           // tras detectar la velocidad del puerto: detecta el modulo y le manda la configuracion
    void    poll();                         // estado de la antena (L76K)
    uint8_t module();                       // 0 sin respuesta, 1 u-blox M10, 2 NMEA sin UBX (L76K y compatibles)
    uint8_t antenna();                      // 0 desconocido, 1 OK, 2 abierta, 3 cortocircuito
    uint8_t activeMask();                   // constelaciones aplicadas (bits de GNSS_Rules)

}

#endif

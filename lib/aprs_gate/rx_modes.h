/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Modos de recepcion del iGate: una sola radio, un formato y una frecuencia a la vez. Con un solo modo activo la
 * escucha es fija; con varios, la radio va pasando de uno a otro (escaneo). C++ puro, sin Arduino, para probarlo en el PC.
 */
#ifndef RX_MODES_H_
#define RX_MODES_H_

#include <stdint.h>

namespace RxModes {

    enum Id { LORA1 = 0, LORA2, FSK, AIS, SSDV, CW, COUNT };

    const char* name(int id);               // "lora1", "lora2", "fsk", "ais", "ssdv", "cw" (los identificadores de la WebUI)
    int         idOf(const char* name);     // -1 si no existe
    const char* format(int id);             // formato del paquete recibido: "lora", "fsk", "ais", "ssdv", "cw"
    bool        isAprs(int id);             // produce paquetes APRS (LoRa, FSK y AIS LoRa / MAPRS)

    constexpr int MIN_DWELL = 2;            // segundos
    constexpr int MAX_DWELL = 600;

    struct Plan {
        bool on[COUNT];
        int  dwellSec[COUNT];
        int  mainId;
        bool returnMain;                    // volver al modo principal despues de cada uno de los demas
    };

    Plan defaults();                                            // solo APRS LoRa, fijo
    // Deja el plan en algo que la radio puede hacer: fuera los modos que este equipo no admite (mascara de bits por Id),
    // al menos uno activo, el principal entre los activos y tiempos dentro de limites
    void normalize(Plan& p, uint32_t supportedMask);
    int  activeCount(const Plan& p);

    // Orden de escucha. Sin returnMain: los activos en orden. Con returnMain: principal, otro, principal, otro...
    class Scheduler {
    public:
        void start(const Plan& p);          // el plan ya normalizado; empieza en el principal
        int  current() const { return cur; }
        uint32_t dwellMs() const;           // tiempo que toca en el modo actual (0 = fijo, no se cambia)
        int  advance();                     // pasa al siguiente y lo devuelve
    private:
        Plan plan;
        int  cur      = LORA1;
        int  lastSide = LORA1;              // con returnMain: el ultimo modo no principal visitado
    };

    // Parametros de radio de cada modo LoRa a partir del perfil principal de la WebUI
    struct Lora { long freqHz; int sf; int cr4; long bwHz; };
    Lora loraOf(int id, const Lora& mainProfile);

}

#endif

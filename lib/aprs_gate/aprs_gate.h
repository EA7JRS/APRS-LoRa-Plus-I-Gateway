/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 *
 * Motor de digipeater e iGate APRS, sin dependencias de Arduino para poder probarlo en un PC (tools/tests/test_gate.cpp).
 * Trabaja con paquetes en formato TNC2: "ORIGEN>DESTINO,RUTA:informacion".
 *
 * Reglas seguidas (las mismas que aplican aprx y Dire Wolf):
 *   - Digipeater: paradigma New-N (WIDEn-N). Se usa el primer elemento de la ruta sin gastar; WIDEn-1 se sustituye por
 *     INDICATIVO*, WIDEn-N con N > 1 pasa a INDICATIVO*,WIDEn-(N-1). El indicativo propio y los alias se sustituyen siempre.
 *     Rutas abusivas (n o N por encima del maximo) se cortan: se repite una vez y la ruta queda gastada.
 *   - Duplicados: mismo origen, destino e informacion dentro de la ventana (30 s) no se repiten ni se suben dos veces.
 *   - Digipeater viscoso: el paquete espera; si otro digipeater lo repite mientras tanto, se descarta.
 *   - iGate RF -> IS: nunca con TCPIP, TCPXX, NOGATE o RFONLY en la ruta, ni consultas genericas; de un paquete de terceros
 *     se sube el paquete interior. Se anade qAR (iGate con transmision) o qAO (solo recepcion).
 *   - iGate IS -> RF: solo mensajes para estaciones oidas por radio hace poco y a pocos saltos, cuyo remitente no este en
 *     radio; con cabecera de terceros "}ORIGEN>DESTINO,TCPIP,INDICATIVO*:" y limite de emision.
 */
#ifndef APRS_GATE_H_
#define APRS_GATE_H_

#include <stdint.h>
#include <string>
#include <vector>

namespace AprsGate {

    // ---- paquete TNC2 -------------------------------------------------------------------------------------------------
    struct Packet {
        std::string                 src, dst, info;
        std::vector<std::string>    path;           // elementos de la ruta, con su "*" si lo llevan
        bool                        valid = false;

        int  firstUnused() const;                   // indice del primer elemento sin gastar (path.size() si no queda ninguno)
        int  usedHops() const;                      // elementos gastados = saltos que ya ha dado
        bool pathHas(const char* token) const;      // elemento exacto, sin contar el "*"
        std::string str() const;                    // vuelve a montar "SRC>DST,RUTA:info"
    };
    Packet      parse(const std::string& tnc2);
    std::string upper(const std::string& s);
    uint32_t    dupeKey(const Packet& p);           // hash de origen + destino + informacion (sin espacios ni CR/LF finales)

    // ---- digipeater ---------------------------------------------------------------------------------------------------
    enum DigiMode { DIGI_OFF = 0, DIGI_FILLIN = 1, DIGI_WIDE = 2, DIGI_OWNCALL = 3 };
    enum DigiResult {
        DIGI_REPEAT = 0,        // out = paquete a emitir
        DIGI_NO_OFF,            // digipeater apagado
        DIGI_NO_OWN,            // es mio o ya paso por mi
        DIGI_NO_PATH,           // la ruta esta gastada o no me nombra
        DIGI_NO_MODE,           // el elemento no entra en el modo configurado (p. ej. WIDE2-2 en modo relleno)
        DIGI_NO_NOTDIRECT,      // relleno: no se oyo en directo
        DIGI_NO_EXCESS,         // ruta abusiva y el corte esta apagado
        DIGI_NO_INVALID
    };
    struct DigiConfig {
        std::string                 mycall;                 // indicativo con el que se firma la ruta
        int                         mode        = DIGI_OFF;
        int                         maxN        = 2;        // WIDEn-N: n y N maximos aceptados
        std::vector<std::string>    aliases;                // alias propios (sustitucion, como el indicativo) y alias n-N ("ESP" -> ESPn-N)
        std::vector<std::string>    owncalls;               // otros indicativos propios (el real si se firma con uno tactico): nunca se repite lo suyo
        bool                        directOnly  = true;     // relleno (WIDE1-1) solo de lo oido en directo
        bool                        trapExcess  = true;     // cortar rutas abusivas en vez de ignorarlas
    };
    DigiResult digipeat(const Packet& in, const DigiConfig& cfg, std::string& out);

    // Digipeater de frecuencia cruzada (se recibe en una frecuencia y se emite en otra). Primero las mismas reglas New-N de
    // digipeat(). Lo que esas reglas no repiten por la ruta (sin ruta, gastada, o un salto que no toca a este modo) pasa
    // igualmente a la otra frecuencia, que es para lo que sirve el enlace, pero con la ruta ya gastada: quedan los saltos
    // usados y detras el indicativo propio con "*"; los que no se usaron se quitan, asi no se alarga el recorrido ni se
    // da por visitado un digipeater por el que no paso. Nunca: lo propio, lo que ya paso por aqui, una ruta abusiva con el
    // corte apagado, o el modo "solo mi indicativo" sin que lo nombren.
    DigiResult crossDigipeat(const Packet& in, const DigiConfig& cfg, std::string& out);
    const char* digiResultText(DigiResult r);

    // ---- duplicados ---------------------------------------------------------------------------------------------------
    class DupeCache {
    public:
        explicit DupeCache(size_t slots = 48) : entries(slots) {}
        bool seen(uint32_t key, uint32_t nowMs, uint32_t windowMs) const;
        void add(uint32_t key, uint32_t nowMs);
        bool check(uint32_t key, uint32_t nowMs, uint32_t windowMs);       // seen() y, si no estaba, add()
    private:
        struct Entry { uint32_t key = 0, t = 0; bool used = false; };
        std::vector<Entry>  entries;
        size_t              next = 0;
    };

    // ---- digipeater viscoso -------------------------------------------------------------------------------------------
    class ViscousQueue {
    public:
        explicit ViscousQueue(size_t slots = 8) : items(slots) {}
        bool hold(uint32_t key, const std::string& packet, uint32_t nowMs, uint32_t delayMs);  // false = cola llena
        bool cancel(uint32_t key);                              // otro lo ha repetido: se descarta (true si estaba en espera)
        bool pending(uint32_t key) const;
        bool pop(uint32_t nowMs, std::string& packet);          // true = hay un paquete cuya espera ha terminado
    private:
        struct Item { uint32_t key = 0, due = 0; std::string packet; bool used = false; };
        std::vector<Item> items;
    };

    // ---- limite de emision (por minuto) -------------------------------------------------------------------------------
    class RateLimiter {
    public:
        explicit RateLimiter(size_t slots = 16) : times(slots, 0), used(slots, false) {}
        bool allow(uint32_t nowMs, int perMinute);              // perMinute <= 0 = sin limite
    private:
        std::vector<uint32_t>   times;
        std::vector<bool>       used;
    };
    class SourceLimiter {                                       // lo mismo, por estacion de origen
    public:
        explicit SourceLimiter(size_t slots = 24) : entries(slots) {}
        bool allow(const std::string& src, uint32_t nowMs, int perMinute);
    private:
        struct Entry { uint32_t hash = 0, windowStart = 0; int count = 0; bool used = false; };
        std::vector<Entry> entries;
    };

    // ---- estaciones oidas por radio -----------------------------------------------------------------------------------
    class HeardTable {
    public:
        explicit HeardTable(size_t slots = 40) : entries(slots) {}
        void heard(const std::string& call, int hops, uint32_t nowMs);
        bool recently(const std::string& call, uint32_t nowMs, uint32_t windowMs, int maxHops) const;  // maxHops < 0 = cualquiera
        size_t count(uint32_t nowMs, uint32_t windowMs) const;
    private:
        struct Entry { std::string call; uint32_t t = 0; int hops = 0; bool used = false; };
        std::vector<Entry> entries;
    };

    // ---- iGate --------------------------------------------------------------------------------------------------------
    enum GateResult {
        GATE_OK = 0,
        GATE_NO_INVALID,
        GATE_NO_PATH,           // TCPIP, TCPXX, NOGATE, RFONLY o construccion q no admitida
        GATE_NO_QUERY,          // consulta generica (?APRS?, ?IGATE?...)
        GATE_NO_OWN,            // paquete propio
        GATE_NO_TYPE,           // IS -> RF: tipo de paquete que no se pasa a radio
        GATE_NO_NOTHEARD,       // IS -> RF: el destinatario no se ha oido por radio (o esta lejos)
        GATE_NO_LOCAL,          // IS -> RF: el remitente tambien esta en radio; el mensaje ya llego por el aire
        GATE_NO_RATE
    };
    const char* gateResultText(GateResult r);

    // RF -> IS. txIgate = el iGate tambien transmite hacia radio (qAR); si no, qAO.
    GateResult rfToIs(const Packet& in, const std::string& mycall, bool txIgate, std::string& out);

    struct IsToRfConfig {
        std::string mycall, tocall, path;       // path = ruta de salida por radio (p. ej. "WIDE1-1"), puede ir vacia
        bool        messages    = true;         // mensajes para estaciones oidas
        bool        objects     = false;        // objetos y posiciones que deja pasar el filtro del servidor
        uint32_t    heardMs     = 3600000;      // el destinatario se oyo en los ultimos...
        int         maxHops     = 2;            // ...y a estos saltos como mucho (0 = solo en directo)
    };
    // IS -> RF. No aplica el limite de emision: eso lo hace quien llama con RateLimiter.
    GateResult isToRf(const Packet& in, const IsToRfConfig& cfg, const HeardTable& heard, uint32_t nowMs, std::string& out);
    std::string messageAddressee(const Packet& p);          // "" si no es un mensaje

    // Estado Mic-E de un paquete (los tres bits A/B/C del campo de destino): 0 = Emergency, 1 = Priority, 2 = Special,
    // 3 = Committed, 4 = Returning, 5 = In Service, 6 = En Route, 7 = Off Duty; 8 = mensaje personalizado; 9 = desconocido
    // (mezcla de bits estandar y personalizados).
    // Devuelve -1 si el paquete no es Mic-E. De un paquete de terceros se mira el interior.
    int         micEStatus(const Packet& p);
    const char* micEStatusText(int status);

    // Baliza horaria: pone la hora UTC en una posicion sin hora (APRS 1.0.1, cap. 6 y 8): "=..." pasa a "@HHMMSSh..." y
    // "!..." a "/HHMMSSh...". Devuelve false (y no toca el paquete) si no es una posicion sin hora o la hora no es valida.
    bool stampPosition(std::string& packet, int hour, int minute, int second);

    // Posicion sin comprimir (APRS 1.0.1, cap. 8): "3630.00N/00618.00W#", 19 caracteres; "" si las coordenadas no valen.
    // ambiguity 0-4 (cap. 6): cuantas cifras finales de los minutos se sustituyen por espacios.
    std::string plainPosition(double lat, double lon, char symbolTable, char symbol, int ambiguity = 0);

    // Extensiones de datos (PHG, DFS, RNG..., cap. 7): solo existen tras una posicion SIN comprimir; tras una comprimida son
    // texto del comentario y los mapas no las leen. Cambia la posicion comprimida sin hora de una baliza ("=" o "!" mas
    // 13 caracteres en base 91) por la misma sin comprimir. Devuelve false (y no toca el paquete) si no lo es.
    bool compressedToPlain(std::string& packet, int ambiguity = 0);

    // Baliza a una hora fija (UTC). mode 0 = no, 1 = cada hora en el minuto cfgMinute, 2 = cada dia a cfgHour:cfgMinute.
    // Vale durante los 10 primeros segundos de ese minuto y una sola vez: lastSlot guarda el minuto del dia ya servido (-1 al empezar).
    bool timeBeaconDue(int mode, int cfgHour, int cfgMinute, int hour, int minute, int second, int& lastSlot);
    inline bool micEEmergency(const Packet& p) { return micEStatus(p) == 0; }

    // Direccion regional de la red APRS Tier 2 (aprs2.net) que corresponde a una posicion: noam, soam, euro (Europa y
    // Africa), asia o aunz (Oceania). Sin posicion (0, 0) devuelve la mundial, rotate.aprs2.net.
    const char* regionalServer(double lat, double lon);

}

#endif

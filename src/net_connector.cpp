/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 */
#include <atomic>
#include "net_connector.h"                 // primero Arduino: IPAddress.h declara INADDR_NONE, que lwIP define como macro
#include <lwip/netdb.h>


namespace NetConnector {

    enum State : uint8_t { S_IDLE = 0, S_REQUESTED, S_BUSY, S_OK, S_FAIL };

    struct Job {
        std::atomic<uint8_t>    state{S_IDLE};
        String                  host;
        uint16_t                port        = 0;
        uint32_t                timeoutMs   = 4000;
        WiFiClient              client;
    };

    static Job          jobs[SLOTS];
    static TaskHandle_t worker = nullptr;

    // El nombre se resuelve con getaddrinfo de lwIP, que admite llamadas desde varias tareas a la vez (la resolucion
    // de Arduino usa un indicador comun y el bucle principal tambien resuelve nombres: PSK Reporter, syslog, NTP...)
    static bool resolve(const String& host, IPAddress& ip) {
        struct addrinfo hints;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family     = AF_INET;
        hints.ai_socktype   = SOCK_STREAM;
        struct addrinfo* res = nullptr;
        if (lwip_getaddrinfo(host.c_str(), nullptr, &hints, &res) != 0 || res == nullptr) return false;
        const struct sockaddr_in* sa = (const struct sockaddr_in*)res->ai_addr;
        ip = IPAddress((uint32_t)sa->sin_addr.s_addr);
        lwip_freeaddrinfo(res);
        return true;
    }

    static void run(void*) {
        for (;;) {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
            for (int i = 0; i < SLOTS; i++) {
                Job& j = jobs[i];
                uint8_t expected = S_REQUESTED;
                if (!j.state.compare_exchange_strong(expected, (uint8_t)S_BUSY)) continue;
                IPAddress ip;
                bool ok = resolve(j.host, ip);
                if (ok) ok = j.client.connect(ip, j.port, (int32_t)j.timeoutMs);
                if (!ok) j.client.stop();
                j.state.store(ok ? S_OK : S_FAIL);
            }
        }
    }

    void setup() {
        if (worker != nullptr) return;
        xTaskCreate(run, "netconn", 4096, nullptr, 1, &worker);
    }

    bool start(Slot slot, const String& host, uint16_t port, uint32_t timeoutMs) {
        if ((int)slot < 0 || (int)slot >= (int)SLOTS || host.length() == 0) return false;
        setup();
        if (worker == nullptr) return false;
        Job& j = jobs[slot];
        if (j.state.load() != S_IDLE) return false;
        j.host      = host;                     // la tarea no toca el trabajo hasta que se pide
        j.port      = port;
        j.timeoutMs = timeoutMs;
        j.client    = WiFiClient();
        j.state.store(S_REQUESTED);
        xTaskNotifyGive(worker);
        return true;
    }

    Result take(Slot slot, WiFiClient& into) {
        if ((int)slot < 0 || (int)slot >= (int)SLOTS) return IDLE;
        Job& j = jobs[slot];
        const uint8_t st = j.state.load();
        if (st == S_IDLE) return IDLE;
        if (st == S_REQUESTED || st == S_BUSY) return PENDING;
        Result r = FAILED;
        if (st == S_OK) {
            into = j.client;                    // comparte el socket: el cliente del trabajo se suelta enseguida
            r = DONE;
        }
        j.client = WiFiClient();
        j.state.store(S_IDLE);
        return r;
    }

    bool busy(Slot slot) {
        if ((int)slot < 0 || (int)slot >= (int)SLOTS) return false;
        const uint8_t st = jobs[slot].state.load();
        return st == S_REQUESTED || st == S_BUSY;
    }

}

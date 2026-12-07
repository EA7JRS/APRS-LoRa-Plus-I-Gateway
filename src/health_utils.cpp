/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate.
 * Licensed under the GNU General Public License, version 3 or later.
 */
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_idf_version.h>
#include "station_utils.h"
#include "health_utils.h"


namespace Health {

    static TaskHandle_t         wdtTask     = nullptr;
    static esp_reset_reason_t   bootReason  = ESP_RST_UNKNOWN;

    const char* resetReason() {
        switch (bootReason) {
            case ESP_RST_POWERON:   return "poweron";
            case ESP_RST_EXT:       return "ext";
            case ESP_RST_SW:        return "sw";
            case ESP_RST_PANIC:     return "panic";
            case ESP_RST_INT_WDT:   return "intwdt";
            case ESP_RST_TASK_WDT:  return "taskwdt";
            case ESP_RST_WDT:       return "wdt";
            case ESP_RST_DEEPSLEEP: return "deepsleep";
            case ESP_RST_BROWNOUT:  return "brownout";
            default:                return "other";
        }
    }

    void begin() {
        bootReason = esp_reset_reason();
        Serial.println(String("Reset reason: ") + resetReason() + " (" + String((int)bootReason) + ")");
    }

    // La vigilancia ya puede estar en marcha (el nucleo Arduino la arranca para las tareas de reposo): se ajusta el
    // plazo y se apunta la tarea del bucle principal. Si el bucle se queda colgado mas de WDT_TIMEOUT_S, el equipo se
    // reinicia solo y la WebUI muestra despues la causa ("taskwdt").
    void startWatchdog() {
        esp_err_t err;
        #if ESP_IDF_VERSION_MAJOR >= 5
            esp_task_wdt_config_t cfg = {};
            cfg.timeout_ms      = WDT_TIMEOUT_S * 1000;
            cfg.idle_core_mask  = 0;
            #ifdef CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0
                cfg.idle_core_mask |= 1;            // se mantiene lo que vigilaba el nucleo
            #endif
            cfg.trigger_panic   = true;
            err = esp_task_wdt_init(&cfg);
            if (err == ESP_ERR_INVALID_STATE) err = esp_task_wdt_reconfigure(&cfg);
        #else
            err = esp_task_wdt_init(WDT_TIMEOUT_S, true);
        #endif
        if (err == ESP_OK) err = esp_task_wdt_add(nullptr);
        if (err == ESP_OK || err == ESP_ERR_INVALID_ARG) {      // INVALID_ARG: la tarea ya estaba apuntada
            wdtTask = xTaskGetCurrentTaskHandle();
            esp_task_wdt_reset();
            Serial.println("Watchdog: main loop supervised (" + String(WDT_TIMEOUT_S) + " s)");
        } else {
            Serial.println("Watchdog: could not be started (" + String((int)err) + ")");
        }
    }

    void feedWatchdog() {
        if (wdtTask != nullptr && xTaskGetCurrentTaskHandle() == wdtTask) esp_task_wdt_reset();
    }

    bool watchdogActive() { return wdtTask != nullptr; }

    // Se llama desde el servidor web (otra tarea): solo lee
    void toJson(JsonObject obj) {
        obj["reset"]        = resetReason();
        obj["wdt"]          = watchdogActive();
        obj["heap"]         = (uint32_t)ESP.getFreeHeap();
        obj["heapMin"]      = (uint32_t)ESP.getMinFreeHeap();
        obj["heapBlock"]    = (uint32_t)ESP.getMaxAllocHeap();
        obj["heapSize"]     = (uint32_t)ESP.getHeapSize();
        const STATION_Utils::TxQueueStats q = STATION_Utils::txQueueStats();
        obj["txq"]          = (uint32_t)q.size;
        obj["txqCap"]       = (uint32_t)q.capacity;
        obj["txqMax"]       = (uint32_t)q.highWater;
        obj["txqExpired"]   = q.expired;
        obj["txqFull"]      = q.full;
    }

}

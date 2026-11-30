/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 */
#include "variant.h"
#include "nrf.h"
#include "wiring_constants.h"
#include "wiring_digital.h"

// Numeracion directa: P0.00 - P0.31 = 0 - 31, P1.00 - P1.15 = 32 - 47
const uint32_t g_ADigitalPinMap[] = {
     0,  1,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47
};

void initVariant() {
    pinMode(PIN_3V3_EN, OUTPUT);            // alimentacion del modulo LoRa
    digitalWrite(PIN_3V3_EN, HIGH);
    pinMode(PIN_LED1, OUTPUT);
    digitalWrite(PIN_LED1, !LED_STATE_ON);
}

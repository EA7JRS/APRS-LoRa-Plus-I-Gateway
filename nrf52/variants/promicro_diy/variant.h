/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of APRS LoRa+ iGate. GPL-3.0-or-later.
 *
 * Variante "ProMicro DIY" (nRF52840 ProMicro / SuperMini / nice!nano con un modulo LoRa SX126x): la FakeTec y parecidas.
 * Los pines son los de la variante nrf52_promicro_diy de Meshtastic (variants/nrf52840/diy/nrf52_promicro_diy_tcxo),
 * en la que se basa la FakeTec; la numeracion es directa: P0.n = n, P1.n = 32 + n.
 */
#ifndef _VARIANT_PROMICRO_DIY_
#define _VARIANT_PROMICRO_DIY_

#define VARIANT_MCK (64000000ul)        // reloj principal
#define USE_LFRC                        // sin cristal de 32 kHz: oscilador RC

#include "WVariant.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PINS_COUNT              (48)
#define NUM_DIGITAL_PINS        (48)
#define NUM_ANALOG_INPUTS       (1)
#define NUM_ANALOG_OUTPUTS      (0)

// 3,3 V de los perifericos (el modulo LoRa cuelga de aqui): siempre encendido
#define PIN_3V3_EN              (0 + 13)    // P0.13

// LED de la ProMicro
#define PIN_LED1                (0 + 15)    // P0.15
#define PIN_LED2                PIN_LED1
#define LED_BUILTIN             PIN_LED1
#define LED_CONN                PIN_LED2
#define LED_RED                 PIN_LED1
#define LED_BLUE                PIN_LED2
#define LED_STATE_ON            1

// Boton
#define PIN_BUTTON1             (32 + 0)    // P1.00

// Analogico: bateria
#define PIN_A0                  (0 + 31)    // P0.31
#define BATTERY_PIN             PIN_A0
static const uint8_t A0 = PIN_A0;
#define ADC_RESOLUTION          14

#define PIN_NFC1                (9)
#define PIN_NFC2                (10)

// UART (conector del GPS)
#define PIN_SERIAL1_RX          (0 + 22)    // P0.22
#define PIN_SERIAL1_TX          (0 + 20)    // P0.20

// SPI: modulo LoRa
#define SPI_INTERFACES_COUNT    1
#define PIN_SPI_MISO            (0 + 2)     // P0.02
#define PIN_SPI_MOSI            (32 + 15)   // P1.15
#define PIN_SPI_SCK             (32 + 11)   // P1.11
#define LORA_CS                 (32 + 13)   // P1.13
#define LORA_DIO1               (0 + 10)    // P0.10
#define LORA_BUSY               (0 + 29)    // P0.29
#define LORA_RESET              (0 + 9)     // P0.09
#define LORA_RXEN               (0 + 17)    // P0.17 (el cambio a emision lo hace DIO2)
static const uint8_t SS   = LORA_CS;
static const uint8_t MOSI = PIN_SPI_MOSI;
static const uint8_t MISO = PIN_SPI_MISO;
static const uint8_t SCK  = PIN_SPI_SCK;

// I2C (pantalla OLED opcional)
#define WIRE_INTERFACES_COUNT   1
#define PIN_WIRE_SDA            (32 + 4)    // P1.04
#define PIN_WIRE_SCL            (0 + 11)    // P0.11

#ifdef __cplusplus
}
#endif

#endif

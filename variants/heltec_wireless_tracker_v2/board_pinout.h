/* Copyright (C) 2026 Manuel - EA7JRS
 *
 * This file is part of LoRa APRS iGate.
 *
 * LoRa APRS iGate is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * LoRa APRS iGate is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with LoRa APRS iGate. If not, see <https://www.gnu.org/licenses/>.
 */

// Heltec Wireless Tracker V2 (ESP32-S3, 8 MB): electricamente la V1.1 + un front-end de RF KCT8103L (U10) en
// GPIO4/5/46. Mismos pines que la V1.1 del iGate (SX1262, TFT ST7735, GNSS, bateria, Vext, ADC_Ctrl, LED, I2C 6/7).
// Datos de la hoja de datos oficial "Wireless Tracker v2" y del esquema HTIT-Tracker-FEM_V2.3 (Manuel, EA7JRS).
// Sin sensores a bordo (ni IMU, ni giroscopio, ni magnetometro, ni BME280). Sin probar en placa. (EA7JRS)
#ifndef BOARD_PINOUT_H_
#define BOARD_PINOUT_H_

    //  LoRa Radio (igual que la V1.1)
    #define HAS_SX1262
    #define HAS_TCXO
    #define RADIO_SCLK_PIN          9       // SX1262 SCK
    #define RADIO_MISO_PIN          11      // SX1262 MISO
    #define RADIO_MOSI_PIN          10      // SX1262 MOSI
    #define RADIO_CS_PIN            8       // SX1262 NSS
    #define RADIO_RST_PIN           12      // SX1262 RST
    #define RADIO_DIO1_PIN          14      // SX1262 DIO1
    #define RADIO_BUSY_PIN          13      // SX1262 BUSY
    #define RADIO_WAKEUP_PIN        RADIO_DIO1_PIN
    #define GPIO_WAKEUP_PIN         (1ULL << 14)

    //  Front-end de RF KCT8103L (U10): lo NUEVO de la V2 frente a la V1.1.
    //  CSD = habilitacion del chip, CPS = seleccion de camino de RX (LNA / bypass), CTX = habilitacion de TX.
    //  CSD y CPS se fijan en lora_utils (setup); CTX lo conmuta RadioLib (setRfSwitchPins) en cada TX/RX.
    //  OJO: la hoja de datos del KCT8103L no es publica; POLARIDADES y el pin de CTX (GPIO5) son best-effort y hay que
    //  confirmarlos en banco (ver nota en lora_utils.cpp). Hoja de datos V2: CSD=GPIO4, CPS=GPIO46.
    #define RADIO_FEM_CSD           4
    #define RADIO_FEM_CPS           46
    #define RADIO_FEM_CTX           5

    //  I2C (libre; el FEM no lo ocupa; sin sensores a bordo)
    #define SENSOR_I2C_BUS          Wire
    #define BOARD_I2C_SDA           7
    #define BOARD_I2C_SCL           6

    //  Display (TFT ST7735 80x160; los pines concretos van en platformio.ini con TFT_eSPI)
    #define HAS_DISPLAY
    #define HAS_TFT

    //  Aditional Config
    #define INTERNAL_LED_PIN        18
    #define BATTERY_PIN             1

    #define ADC_CTRL_PIN            2   // ADC_CTRL = HIGH alimenta el divisor para leer BatteryPin
    #define ADC_CTRL_ON_STATE       HIGH
    #define VEXT_CTRL_PIN           3   // enciende GPS y TFT
    #define VEXT_CTRL_ON_STATE      HIGH

    //  GPS
    #define HAS_GPS
    #define GPS_BAUDRATE            115200
    #define GPS_RX                  34
    #define GPS_TX                  33

#endif

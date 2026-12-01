/* Copyright (C) 2026 Ricardo Guzman - CA2RXU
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

#include <Adafruit_INA219.h>
#include "battery_utils.h"
#include "configuration.h"
#include "board_pinout.h"
#include "power_utils.h"
#include "utils.h"


extern  Configuration                   Config;
extern  uint32_t                        lastBatteryCheck;

bool    shouldSleepLowVoltage           = false;

float   adcReadingTransformation        = (3.3/4095);
int     adcReadings                     = 20;
float   voltageDividerCorrection        = 0.288;
float   readingCorrection               = 0.125;
float   multiplyCorrection              = 0.035;

float   voltageDividerTransformation    = 0.0;

uint8_t externalI2CSensorAddress        = 0x00;
int     externalI2CSensorType           = 0; // 0 = None | 1 = INA219

Adafruit_INA219     ina219;

bool calibrationEnable = false;


namespace BATTERY_Utils {

    float mapVoltage(float voltage, float in_min, float in_max, float out_min, float out_max) {
        return (voltage - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
    }

    void adcCalibration() {
        #ifdef HAS_ADC_CALIBRATION
            if (calibrationEnable) {
                analogReadResolution(12);
                analogSetAttenuation(ADC_11db);
            }
        #endif
    }

    void adcCalibrationCheck() {
        #ifdef HAS_ADC_CALIBRATION
            // En Arduino-ESP32 3.x, analogReadMilliVolts() usa driver_ng con calibracion eFuse integrada
            calibrationEnable = true;
        #endif
    }

    void getI2CVoltageSensorAddress() {
        uint8_t err, addr;
        for(addr = 1; addr < 0x7F; addr++) {
            #ifdef SENSOR_I2C_BUS
                SENSOR_I2C_BUS.beginTransmission(addr);
                err = SENSOR_I2C_BUS.endTransmission();
            #else
                Wire.beginTransmission(addr);
                err = Wire.endTransmission();
            #endif
            delay(5);
            if (err == 0) {
                if (addr == 0x40) { // INA219
                    externalI2CSensorAddress = addr;
                }
            }
        }
    }

    bool detectINA219(uint8_t addr) {
        ina219 = Adafruit_INA219(addr);
        return ina219.begin();
    }

    void setup() {
        if ((Config.battery.sendExternalVoltage || Config.battery.monitorExternalVoltage) && Config.battery.voltageDividerR2 != 0) voltageDividerTransformation = (Config.battery.voltageDividerR1 + Config.battery.voltageDividerR2) / Config.battery.voltageDividerR2;

        #if defined(HAS_ADC_CALIBRATION)
            if (Config.battery.sendInternalVoltage || Config.battery.monitorInternalVoltage || Config.battery.sendExternalVoltage || Config.battery.monitorExternalVoltage) {
                adcCalibrationCheck();
                adcCalibration();
            }
        #endif

        getI2CVoltageSensorAddress();
        if (externalI2CSensorAddress != 0x00) {
            if (detectINA219(externalI2CSensorAddress)) {
                Serial.println("INA219 sensor found");
                externalI2CSensorType = 1;  // INA219
            }
        }
    }

    float checkInternalVoltage() {
        #if defined(HAS_AXP192) || defined(HAS_AXP2101)
            if(POWER_Utils::isBatteryConnected()) {
                return POWER_Utils::getBatteryVoltage();
            } else {
                return 0.0;
            }
        #else

            #ifdef ADC_CTRL_PIN
                POWER_Utils::adc_ctrl_ON();
            #endif

            uint32_t sampleSum = 0;
            for (int i = 0; i < adcReadings; i++) {
                #if defined(ESP32_DIY_LoRa_SX1278) || defined(ESP32_DIY_LoRa_915_SX1276) || defined(ESP32_DIY_1W_LoRa_E22_400M30S) || defined(ESP32_DIY_1W_LoRa_915_E22_900M30S) || defined(ESP32_DIY_1W_LoRa_E32_400M30S) || defined(ESP32C3_SuperMini_DIY_LoRa_SX1278)
                    sampleSum = 0;
                #else
                    #ifdef HAS_ADC_CALIBRATION
                        if (calibrationEnable) {
                            #ifdef BATTERY_PIN
                                sampleSum += analogReadMilliVolts(BATTERY_PIN);
                            #endif
                        } else {
                            #ifdef BATTERY_PIN
                                sampleSum += analogRead(BATTERY_PIN);
                            #endif
                        }
                    #else
                        #ifdef BATTERY_PIN
                            sampleSum += analogRead(BATTERY_PIN);
                        #else
                            sampleSum += 0;
                        #endif
                    #endif
                #endif
                delay(3);
            }

            #ifdef ADC_CTRL_PIN
                POWER_Utils::adc_ctrl_OFF();

                #ifdef HELTEC_WP_V1
                double inputDivider = (1.0 / (10.0 + 10.0)) * 10.0;
                #else
                double inputDivider = (1.0 / (390.0 + 100.0)) * 100.0;
                #endif
                return (((sampleSum/adcReadings) * adcReadingTransformation) / inputDivider) + 0.285;
            #else
                #ifdef HAS_ADC_CALIBRATION
                    if (calibrationEnable) {
                        float voltage = (sampleSum / (float)adcReadings) * 2.0f / 1000.0f; // 100K/100K voltage divider
                        return voltage;
                    } else {
                        return (2 * (sampleSum/adcReadings) * adcReadingTransformation) + voltageDividerCorrection;
                    }
                #else
                    #ifdef LIGHTGATEWAY_PLUS_1_0
                        double inputDivider = (1.0 / (560.0 + 100.0)) * 100.0;
                        return (((sampleSum/adcReadings) * adcReadingTransformation) / inputDivider) + 0.41;
                    #elif defined(RAK3112)
                        return (sampleSum/adcReadings) * adcReadingTransformation * (3 * 1.73 * 1.187 / 3.3);
                    #elif defined(RAK3312)
                        return (sampleSum/adcReadings) * adcReadingTransformation * (3 * 1.73 * 1.187 / 3.3) * (1.667 / 2.11);
                    #else
                        return (2 * (sampleSum/adcReadings) * adcReadingTransformation) + voltageDividerCorrection;
                    #endif
                #endif
            #endif
        #endif
    }

    float checkExternalVoltage() {
        if (externalI2CSensorType == 0) {
            uint32_t sample = 0;
            uint32_t sampleSum = 0;
            for (int i = 0; i < 100; i++) {
                #ifdef HAS_ADC_CALIBRATION
                    if (calibrationEnable) {
                        sample = analogReadMilliVolts(Config.battery.externalVoltagePin);
                    } else {
                        sample = analogRead(Config.battery.externalVoltagePin);
                    }
                #else
                    sample = analogRead(Config.battery.externalVoltagePin);
                #endif
                sampleSum += sample;
                delayMicroseconds(50);
            }

            float extVoltage;
            #ifdef HAS_ADC_CALIBRATION
                if (calibrationEnable) {
                    extVoltage = ((sampleSum / 100.0f) * voltageDividerTransformation) / 1000.0f;
                } else {
                    extVoltage = ((((sampleSum/100.0)* adcReadingTransformation) + readingCorrection) * voltageDividerTransformation) - multiplyCorrection;
                }
            #else
                extVoltage = ((((sampleSum/100.0)* adcReadingTransformation) + readingCorrection) * voltageDividerTransformation) - multiplyCorrection;
            #endif

            return extVoltage;
        } else if (externalI2CSensorType == 1) { // INA219
            int sampleSum = 0;
            for (int i = 0; i < 100; i++) {
                sampleSum += ina219.getBusVoltage_V() * 1000.0;
                delayMicroseconds(50);
            }
            float extVoltage = sampleSum/100.0;
            return extVoltage/1000.0;
        } else {
            return 0.0;
        }
    }

    void startupBatteryHealth() {
        #ifdef BATTERY_PIN
            if (Config.battery.monitorInternalVoltage && checkInternalVoltage() < Config.battery.internalSleepVoltage + 0.1) {
                shouldSleepLowVoltage = true;
            }
        #endif
        #ifndef HELTEC_WP_V1
            if (Config.battery.monitorExternalVoltage && checkExternalVoltage() < Config.battery.externalSleepVoltage + 0.1) {
                shouldSleepLowVoltage = true;
            }
        #endif
        if (shouldSleepLowVoltage) {
            Utils::checkSleepByLowBatteryVoltage(0);
        }
    }

}

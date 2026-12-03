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

#ifndef UTILS_H_
#define UTILS_H_

#include <APRSPacketLib.h>
#include <Arduino.h>

class ReceivedPacket {
public:
    String  rxDate;
    String  rxTime;
    String  packet;
    int     RSSI;
    int     freqError;      // Hz, lo que mide el chip en esa trama
    float   SNR;
    const char* format = "lora";    // "lora", "fsk" o "ais" (RxModes::format)
};

namespace Utils {

    bool    callsignVerified();     // indicativo validado con DMR ID / CCS7: sin eso el equipo solo recibe (EA7JRS)

    void    processStatus();
    String  getLocalIP();
    void    setupDisplay();
    void    showActiveStations();
    void    checkBeaconInterval();
    int     utcSource(int& hour, int& minute, int& second);    // 1 = GPS, 2 = NTP, 0 = sin hora fiable
    bool    utcNow(int& hour, int& minute, int& second);
    void    checkDisplayInterval();
    void    validateFreqs();
    String  padForDisplay(const String& text);
    void    updateLoRaPacketDisplayInfo(APRSPacket& aprsPacket, const uint8_t packetType);
    void    updateAPRSISPacketDisplayInfo(const String& packet);
    void    print(const String& text);
    void    println(const String& text);
    void    checkRebootMode();
    void    checkRebootTime();
    void    checkSleepByLowBatteryVoltage(uint8_t mode);
    bool    callsignIsValid(const String& callsign);
    void    startupDelay();

}

#endif
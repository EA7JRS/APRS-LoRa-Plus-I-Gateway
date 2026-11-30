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

#include <Arduino.h>

#include "network_manager.h"

 // Constructor
NetManager::NetManager() { }

// Destructor
NetManager::~NetManager() { }

// Private methods

int NetManager::_findWiFiNetworkIndex(const String& ssid) const {
    for (size_t i = 0; i < _wifiNetworks.size(); i++) {
        if (_wifiNetworks[i].ssid == ssid) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool NetManager::_connectWiFi(const WiFiNetwork& network) {
    if (network.ssid.isEmpty()) {
        return false;
    }

    _wifiSTAmode = true;

    if (!_hostName.isEmpty()) {
        WiFi.setHostname(_hostName.c_str());
    }

    WiFi.mode(_wifiAPmode ? WIFI_AP_STA : WIFI_STA);

    Serial.println("[NM] Attempting to connect to WiFi: " + network.ssid);
    _lastWiFiDisconnectReason = 0;
    WiFi.begin(network.ssid.c_str(), network.psk.c_str());

    Serial.print("[NM] Connecting ");

    int attempts = 0;
    while (!isWiFiConnected() && attempts < 10) {
        if (_lastWiFiDisconnectReason == WIFI_REASON_AUTH_FAIL) break;
        delay(500);
        #ifdef INTERNAL_LED_PIN
            digitalWrite(INTERNAL_LED_PIN,HIGH);
        #endif
        Serial.print('.');
        delay(500);
        #ifdef INTERNAL_LED_PIN
            digitalWrite(INTERNAL_LED_PIN,LOW);
        #endif
        attempts++;
    }
    Serial.println();

    if (isWiFiConnected()) return true;

    if (_isWiFiAuthFailure()) {
        Serial.println("[NM] Wrong WiFi password for SSID: " + network.ssid);
        if (_wifiAuthFailSSID.isEmpty()) _wifiAuthFailSSID = network.ssid;
    }
    Serial.println("[NM] Failed to connect to WiFi after " + String(attempts) + " attempts. SSID: " + network.ssid);
    return false;
}

bool NetManager::_isWiFiAuthFailure() const {
    uint8_t reason = _lastWiFiDisconnectReason;
    return reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || reason == WIFI_REASON_HANDSHAKE_TIMEOUT;
}

void NetManager::_processAPTimeout() {
    if (!_wifiAPmode || _apTimeout == 0) {
        return;
    }

    // If any station is connected, reset the timer
    if (WiFi.softAPgetStationNum() > 0) {
        _apStartup = millis();
        return;
    }

    if (millis() - _apStartup > _apTimeout) {
        Serial.println("[NM] AP timeout reached. Disabling AP mode.");
        disableAP();
    }
}

void NetManager::_onNetworkEvent(arduino_event_id_t event, arduino_event_info_t info) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            _lastWiFiDisconnectReason = info.wifi_sta_disconnected.reason;
            break;
        case ARDUINO_EVENT_ETH_START:
            Serial.println("[NM] ETH Started");
            if (!_hostName.isEmpty()) {
                Serial.println("[NM] ETH Setting Hostname: " + _hostName);
                ETH.setHostname(_hostName.c_str());
            }
        break;
        case ARDUINO_EVENT_ETH_CONNECTED:
            Serial.println("[NM] ETH Connected");
            break;
        case ARDUINO_EVENT_ETH_GOT_IP:
            Serial.println("[NM] ETH Got IP");
            _ethernetConnected = true;
            break;
        case ARDUINO_EVENT_ETH_DISCONNECTED:
            Serial.println("[NM] ETH Disconnected");
            _ethernetConnected = false;
            break;
        case ARDUINO_EVENT_ETH_STOP:
            Serial.println("[NM] ETH Stopped");
            _ethernetConnected = false;
            break;
        default:
            break;
    }
}

// Initialize
bool NetManager::setup() {
    Serial.println("[NM] Initializing Networking...");

    WiFi.onEvent(
        [this](arduino_event_id_t event, arduino_event_info_t info) {
            _onNetworkEvent(event, info);
        });

    return true;
}

void NetManager::loop() {
    if (_wifiAPmode) {
        _processAPTimeout();
    }
}

void NetManager::setHostName(const String& hostName) {
    _hostName = hostName;
}

// WiFi methods

bool NetManager::setupAP(String apName, String apPsk) {
    _wifiAPmode = true;

    Serial.println("[NM] Starting AP mode: " + apName);

    // Full WiFi reset sequence
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(200);

    // Set up AP mode with optimized settings
    WiFi.mode(WIFI_AP);

    bool apStarted = WiFi.softAP(apName.c_str(), apPsk.c_str());
    delay(1000); // Give AP time to fully initialize

    if (apStarted) {
        Serial.println("[NM] AP setup successful");
        _apStartup = millis();
    }
    else {
        Serial.println("[NM] AP setup failed");
        return false;
    }

    IPAddress apIP = getWiFiAPIP();
    Serial.println("[NM] AP IP assigned: " + apIP.toString());

    return true;
}

bool NetManager::disableAP() {
    WiFi.mode(_wifiSTAmode ? WIFI_STA : WIFI_OFF);
    _wifiAPmode = false;

    return true;
}

void NetManager::setAPTimeout(unsigned long timeout) {
    Serial.println("[NM] Setting AP timeout to " + String(timeout / 1000) + " sec");
    _apTimeout = timeout;
}

void NetManager::addWiFiNetwork(const String& ssid, const String& psk) {
    if (ssid.isEmpty()) {
        return;
    }

    int index = _findWiFiNetworkIndex(ssid);
    if (index >= 0) {
        Serial.println("[NM] Updating WiFi network: " + ssid);
        _wifiNetworks[static_cast<size_t>(index)].psk = psk;
        return;
    }

    Serial.println("[NM] Adding WiFi network: " + ssid);
    WiFiNetwork network;
    network.ssid = ssid;
    network.psk = psk;
    _wifiNetworks.push_back(network);
}

void NetManager::clearWiFiNetworks() {
    _wifiNetworks.clear();
}

bool NetManager::hasWiFiNetworks() const {
    return !_wifiNetworks.empty();
}

size_t NetManager::getWiFiNetworkCount() const {
    return _wifiNetworks.size();
}

bool NetManager::connectWiFi() {
    if (_wifiNetworks.empty()) {
        return false;
    }
    _wifiAuthFailSSID = "";

    for (size_t i = 0; i < _wifiNetworks.size(); i++) {
        disconnectWiFi();
        if (_connectWiFi(_wifiNetworks[i])) {
            return true;
        }
    }

    return false;
}

bool NetManager::connectWiFi(const String& ssid, const String& psk) {
    addWiFiNetwork(ssid, psk);
    return connectWiFi();
}

bool NetManager::disconnectWiFi() {
    WiFi.disconnect(true);
    WiFi.mode(_wifiAPmode ? WIFI_AP : WIFI_OFF);

    _wifiSTAmode = false;
    return true;
}

String NetManager::getWiFiSSID() const {
    return WiFi.SSID();
}

String NetManager::getWiFiAPSSID() const {
    return WiFi.softAPSSID();
}

String NetManager::getWiFiAuthFailSSID() const {
    return _wifiAuthFailSSID;
}

IPAddress NetManager::getWiFiIP() const {
    return WiFi.localIP();
}

IPAddress NetManager::getWiFiAPIP() const {
    return WiFi.softAPIP();
}

wifi_mode_t NetManager::getWiFiMode() const {
    return WiFi.getMode();
}

uint8_t* NetManager::getWiFimacAddress(uint8_t* mac) {
    return WiFi.macAddress(mac);
}

String NetManager::getWiFimacAddress(void) const {
    return WiFi.macAddress();
}

// Ethernet methods
// (la conexion Ethernet RMII de la base no la usa ninguna placa ESP32 de este proyecto: retirada)

bool NetManager::setEthernetIP(const String& staticIP, const String& gateway, const String& subnet, const String& dns1, const String& dns2) {
    if (staticIP.isEmpty()) {
        return false;
    }

    IPAddress ip, gw, sn, d1, d2;
    if (!ip.fromString(staticIP) || !gw.fromString(gateway) || !sn.fromString(subnet)) {
        Serial.println("[NM] Invalid static IP configuration");
        return false;
    }

    if (!dns1.isEmpty() && d1.fromString(dns1)) {
        if (!dns2.isEmpty() && d2.fromString(dns2)) {
            ETH.config(ip, gw, sn, d1, d2);
        } else {
            ETH.config(ip, gw, sn, d1);
        }
    } else {
        ETH.config(ip, gw, sn);
    }

    Serial.println("[NM] Ethernet static IP: " + staticIP);
    return true;
}

IPAddress NetManager::getEthernetIP() const {
    return ETH.localIP();
}

String NetManager::getEthernetMACAddress() const {
    return ETH.macAddress();
}

// Check if network is available
bool NetManager::isConnected() const {
    return isWiFiConnected() || isEthernetConnected() || isModemConnected();
}

// Check if WiFi is connected
bool NetManager::isWiFiConnected() const {
    return _wifiSTAmode ? WiFi.status() == WL_CONNECTED : false;
}

bool NetManager::isWifiAPActive() const {
    return _wifiAPmode;
}

bool NetManager::hasActiveInterface() const {
    return _wifiSTAmode || _wifiAPmode || _ethernetMode;
}

// Check if Ethernet is connected
bool NetManager::isEthernetConnected() const {
    return _ethernetMode && _ethernetConnected && ETH.linkUp();
}

// Check if Modem is connected
bool NetManager::isModemConnected() const {
    // Implement Modem connection check logic here
    return false;
}

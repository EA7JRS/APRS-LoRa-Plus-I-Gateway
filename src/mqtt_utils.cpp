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

#include <WiFiClient.h>
#include <PubSubClient.h>
#include "configuration.h"
#include "station_utils.h"
#include "mqtt_utils.h"
#include "net_connector.h"


extern          Configuration   Config;
extern          WiFiClient      mqttClient;

PubSubClient    pubSub;


namespace MQTT_Utils {

    void sendToMqtt(const String& packet) {
        if (!pubSub.connected()) {
            Serial.println("Can not send to MQTT because it is not connected");
            return;
        }
        const String cleanPacket    = packet.substring(3);
        const String sender         = cleanPacket.substring(0, cleanPacket.indexOf(">"));
        const String topic          = String(Config.mqtt.topic + "/" + sender);

        const bool result           = pubSub.publish(topic.c_str(), cleanPacket.c_str());
        if (result) {
            Serial.print("Packet sent to MQTT topic "); Serial.println(topic);
        } else {
            Serial.println("Packet not sent to MQTT (check connection)");
        }
    }

    bool publish(const String& subtopic, const String& payload) {
        if (!pubSub.connected()) return false;
        const String topic = Config.mqtt.topic + "/" + subtopic;
        return pubSub.publish(topic.c_str(), payload.c_str());
    }

    void receivedFromMqtt(char* topic, byte* payload, unsigned int length) {
        Serial.print("Received from MQTT topic "); Serial.print(topic); Serial.print(": ");
        for (int i = 0; i < length; i++) {
            Serial.print((char)payload[i]);
        }
        Serial.println();
        STATION_Utils::addToOutputPacketBuffer(String(payload, length));
    }

    // The TCP connection (DNS and connect, up to 3 s or longer) is made by a separate task (net_connector) so the main loop keeps reading the
    // radio; here the connected socket is picked up and only the MQTT handshake (CONNECT / CONNACK, up to 5 s) runs in the loop.
    // After a failed attempt wait 15 s before the next one, then twice as long each time, up to 5 minutes (a success starts over at 15 s).
    static const uint32_t   RETRY_FIRST_MS  = 15000;
    static const uint32_t   RETRY_MAX_MS    = 300000;
    static uint32_t         nextTry         = 0;            // earliest time of the next connect attempt
    static uint32_t         retryDelayMs    = RETRY_FIRST_MS;

    static void attemptFailed() {
        nextTry         = millis() + retryDelayMs;              // counted from the end of the attempt
        Serial.println(" -> Not Connected (retry in " + String(retryDelayMs / 1000) + " s)");
        retryDelayMs    = (retryDelayMs * 2 > RETRY_MAX_MS) ? RETRY_MAX_MS : retryDelayMs * 2;
    }

    void connect() {
        if (pubSub.connected()) return;
        if (Config.mqtt.server.isEmpty() || Config.mqtt.port <= 0) {
            Serial.println("Connect to MQTT server KO because no host or port given");
            return;
        }
        const NetConnector::Result r = NetConnector::take(NetConnector::MQTT, mqttClient);
        if (r == NetConnector::PENDING) return;
        if (r == NetConnector::FAILED) {
            Serial.print("MQTT Server " + String(Config.mqtt.server) + ":" + String(Config.mqtt.port) + " not reachable");
            attemptFailed();
            return;
        }
        if (r == NetConnector::IDLE) {
            if ((int32_t)(millis() - nextTry) < 0) return;      // still waiting after a failed attempt
            mqttClient.stop();
            Serial.println("Trying to connect with MQTT Server: " + String(Config.mqtt.server) + " MqttServerPort: " + String(Config.mqtt.port));
            if (!NetConnector::start(NetConnector::MQTT, Config.mqtt.server, (uint16_t)Config.mqtt.port, 3000)) attemptFailed();
            return;
        }

        // DONE: the socket is already open, PubSubClient reuses it and only sends CONNECT and waits for CONNACK
        pubSub.setServer(Config.mqtt.server.c_str(), Config.mqtt.port);
        pubSub.setSocketTimeout(5);                             // seconds: wait for the broker's CONNACK, and for the rest of a partly received packet (default 15)
        Serial.print("MQTT TCP connected, logging in");
        bool connected = false;
        if (!Config.mqtt.username.isEmpty()) {
            connected = pubSub.connect(Config.callsign.c_str(), Config.mqtt.username.c_str(), Config.mqtt.password.c_str());
        } else {
            connected = pubSub.connect(Config.callsign.c_str());
        }

        if (connected) {
            retryDelayMs = RETRY_FIRST_MS;                      // the next drop starts again at 15 s
            Serial.println(" -> Connected !");
            const String subscribedTopic = Config.mqtt.topic + "/" + Config.callsign + "/#";
            if (!pubSub.subscribe(subscribedTopic.c_str())) {
                Serial.println("Subscribed to MQTT Failed");
            }
            Serial.print("Subscribed to MQTT topic : ");
            Serial.println(subscribedTopic);
        } else {
            mqttClient.stop();
            attemptFailed();
        }
    }

    void loop() {
        if (!Config.mqtt.active) return;
        if (!pubSub.connected()) return;
        pubSub.loop();
    }

    void setup() {
        if (!Config.mqtt.active) return;
        pubSub.setClient(mqttClient);
        pubSub.setCallback(receivedFromMqtt);
    }

}
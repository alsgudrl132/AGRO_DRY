#include <WiFi.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "config.h"

const char* TOPIC_SENSOR = "agrodry/sensor";
const char* TOPIC_CMD    = "agrodry/command";

WiFiClientSecure net;
PubSubClient     mqtt(net);
String           stm_buf = "";

void onCommand(char* topic, byte* payload, unsigned int len) {
    String msg = "";
    for (int i = 0; i < len; i++) msg += (char)payload[i];
    Serial.println("CMD 수신: " + msg);

    if (msg.indexOf("SET") > -1) {
        StaticJsonDocument<64> doc;
        deserializeJson(doc, msg);
        int val = doc["value"];
        Serial2.printf("SET:%d\n", val);
    }
    if (msg.indexOf("RELAY_ON")  > -1) Serial2.print("RELAY:1\n");
    if (msg.indexOf("RELAY_OFF") > -1) Serial2.print("RELAY:0\n");
}

void connectMQTT() {
    net.setInsecure();
    while (!mqtt.connected()) {
        Serial.print("MQTT 연결 중...");
        if (mqtt.connect("ESP32-AgroDry", MQTT_USER, MQTT_PASS)) {
            Serial.println("연결 성공!");
            mqtt.subscribe(TOPIC_CMD);
        } else {
            Serial.printf("실패 rc=%d, 5초 후 재시도\n", mqtt.state());
            delay(5000);
        }
    }
}

void setup() {
    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1, 16, 17);

    WiFi.begin(WIFI_SSID, WIFI_PASS);
    Serial.print("WiFi 연결 중");
    while (WiFi.status() != WL_CONNECTED) {
        delay(500); Serial.print(".");
    }
    Serial.println("\nWiFi 연결됨: " + WiFi.localIP().toString());

    mqtt.setServer(MQTT_HOST, MQTT_PORT);
    mqtt.setCallback(onCommand);
    mqtt.setBufferSize(512);
    connectMQTT();
}

void loop() {
    if (!mqtt.connected()) connectMQTT();
    mqtt.loop();

    while (Serial2.available()) {
        char c = Serial2.read();
        if (c == '\n') {
            stm_buf.trim();
            if (stm_buf.length() > 5) {
                bool ok = mqtt.publish(TOPIC_SENSOR, stm_buf.c_str());
                Serial.println(ok ? "Published: " + stm_buf : "Publish 실패");
            }
            stm_buf = "";
        } else {
            stm_buf += c;
        }
    }
}
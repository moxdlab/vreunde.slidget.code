#include "vreunde_tooling.h"

WiFiClient wifi_client;
WiFiManager wifi_manager;
MQTTClient mqtt_client;


String getDeviceId() {
    String deviceId = WiFi.macAddress();
    deviceId.replace(":", "");
    return deviceId;
}

String getDeviceName() {
    #if defined DEVICE_TYP
    return DEVICE_TYP + "-" + getDeviceId();
    #else
    Serial.println("\nDEVICE_TYP not defined!");
    #endif
}

String getVreundeTopicForDevice() {
    return "VREUNDE/" + getDeviceName() + "/" + getDeviceId();
}

void saveConfigCallback() {
    Serial.println("\nStored successful");
}

void setupWiFiManager() {
    wifi_manager.setSaveConfigCallback(saveConfigCallback);
    wifi_manager.setConfigPortalTimeout(180);
  
    if (!wifi_manager.autoConnect(getDeviceName().c_str())) {
      Serial.println("Failed to connect and hit timeout");
      delay(3000);
      ESP.restart();
    }
  
    Serial.print("Checking WiFi...");
    while (WiFi.status() != WL_CONNECTED) {
      Serial.print(".");
      delay(1000);
    }
    Serial.println("\nWiFi connected!");
}

WiFiManager& getWiFiManager() {
    return wifi_manager;
}

void addCaptivePortalParameter(WiFiManagerParameter parameter) {
    wifi_manager.addParameter(&parameter);
}

String getMqttServerAddress() {
    #if defined MQTT_SERVER_ADDRESS
    return MQTT_SERVER_ADDRESS
    #else
    Serial.println("\nMQTT_SERVER not defined!");
    #endif
    
}

void setupMqtt() {
    mqtt_client.begin(getMqttServerAddress().c_str(), wifi_client);
    Serial.println("\nConnecting to MQTT");
  
    int attempts = 0;
    const int maxAttempts = 5;
  
    while (!mqtt_client.connect(getDeviceName().c_str())) {
      Serial.print(".");
      delay(1000);
      attempts++;
      if (attempts >= maxAttempts) {
        Serial.println("\nMQTT connection failed! Restarting ESP");
        delay(2000);
        ESP.restart();
      }
    }
  
    Serial.println("\nMQTT connected!");
}

MQTTClient& getMqttClient() {
    return mqtt_client;
}

void ensureMqttConnected() {
    if (!mqtt_client.connected()) {
      Serial.println("MQTT connection lost, trying to connect again");
      setupMqtt();
    }
}

void subscribeToTopic(String topic) {
    mqtt_client.subscribe(topic.c_str(), 2);
    Serial.println("\nListening on Topic: ");
    Serial.print(topic);
}
#ifndef WIFI_MODULE_H
#define WIFI_MODULE_H

#include <WiFi.h>
#include <WiFiManager.h>
#include <MQTT.h>

String getDeviceId();
String getDeviceName();
String getVreundeTopicForDevice();
void setupWiFiManager();
WiFiManager& getWiFiManager();
void addCaptivePortalParameter(WiFiManagerParameter parameter);
void setupMqtt();
MQTTClient& getMqttClient();
void ensureMqttConnected();
void subscribeToTopic(String topic);

#endif
#ifndef WIFI_MODULE_H
#define WIFI_MODULE_H

#include <WiFi.h>
#include <WiFiManager.h>
#include <MQTT.h>

String getDeviceId();
String getDeviceName();
String getVreundeTopicForDevice();
void setupWiFiManager(String deviceType);
void addWiFiManagerParameter(WiFiManagerParameter &parameter);
void setupMqtt(String mqttServerAddress);
void ensureMqttConnected();
void mqttOnMessage(MQTTClientCallbackSimpleFunction);
void subscribeToTopic(String topic);
void publishToTopic(String message);
void mqttLoop();

#endif
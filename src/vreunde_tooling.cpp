#include "vreunde_tooling.h"

WiFiClient wifi_client;
WiFiManager wifi_manager;
MQTTClient mqtt_client;

String deviceType;

String getDeviceId()
{
    String deviceId = WiFi.macAddress();
    deviceId.replace(":", "");
    return deviceId;
}

String getDeviceName()
{
    return deviceType + "-" + getDeviceId();
}

String getVreundeTopicForDevice()
{
    return "VREUNDE/" + deviceType + "/" + getDeviceId();
}

void saveConfigCallback()
{
    Serial.println("\nStored successful");
}

void setupWiFiManager(String deviceTypeName)
{
    deviceType = deviceTypeName;

    WiFi.persistent(true);
    WiFi.setAutoReconnect(true);

    wifi_manager.setWiFiAutoReconnect(true);
    wifi_manager.setConnectRetries(10); // More attempts before giving up
    wifi_manager.setConnectTimeout(20); // Seconds per attempt
    wifi_manager.setSaveConfigCallback(saveConfigCallback);
    wifi_manager.setConfigPortalTimeout(180);

    if (!wifi_manager.autoConnect(getDeviceName().c_str()))
    {
        Serial.println("Failed to connect and hit timeout");
        delay(3000);
        ESP.restart();
    }

    Serial.print("Checking WiFi...");
    while (WiFi.status() != WL_CONNECTED)
    {
        Serial.print(".");
        delay(1000);
    }
    Serial.println("\nWiFi connected!");
}

void addWiFiManagerParameter(WiFiManagerParameter &parameter)
{
    wifi_manager.addParameter(&parameter);
}

void setupMqtt(String mqttServerAddress)
{
    mqtt_client.begin(mqttServerAddress.c_str(), wifi_client);
    Serial.println("\nConnecting to MQTT");

    int attempts = 0;
    const int maxAttempts = 5;

    while (!mqtt_client.connect(getDeviceName().c_str()))
    {
        Serial.print(".");
        delay(1000);
        attempts++;
        if (attempts >= maxAttempts)
        {
            Serial.println("\nMQTT connection failed! Restarting ESP");
            delay(2000);
            ESP.restart();
        }
    }

    Serial.println("\nMQTT connected!");
}

void ensureMqttConnected()
{
    if (!mqtt_client.connected())
    {
        Serial.println("MQTT connection lost, trying to connect again");
        ESP.restart();
    }
}

void mqttOnMessage(MQTTClientCallbackSimpleFunction messageReceived)
{
    mqtt_client.onMessage(messageReceived);
}

void subscribeToTopic(String topic)
{
    mqtt_client.subscribe(topic.c_str(), 2);
    Serial.println("\nListening on Topic: ");
    Serial.print(topic);
}

void publishToTopic(String message)
{
    mqtt_client.publish(getVreundeTopicForDevice().c_str(), message);
}

void mqttLoop()
{
    mqtt_client.loop();
}
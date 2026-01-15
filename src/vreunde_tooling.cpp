#include "vreunde_tooling.h"
#include <Preferences.h>

WiFiClient wifi_client;
WiFiManager wifi_manager;
MQTTClient mqtt_client;
static bool mqtt_enabled = true;
static String last_sub_topic;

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
    wifi_manager.setConnectRetries(2); // Quick attempts before opening portal
    wifi_manager.setConnectTimeout(8); // Seconds per attempt
    wifi_manager.setSaveConfigCallback(saveConfigCallback);
    wifi_manager.setConfigPortalTimeout(180);

    // Try connecting to any saved networks from Preferences (append-only list)
    Preferences prefs;
    prefs.begin("wifi_config", true);
    int count = prefs.getInt("net_count", 0);
    prefs.end();

    bool connected = false;

    if (count > 0)
    {
        WiFi.mode(WIFI_STA);
        WiFi.disconnect(true);
        delay(100);

        int n = WiFi.scanNetworks();
        int bestIdx = -1;
        int bestRssi = -1000;

        // Find strongest known SSID present
        for (int i = 0; i < n; i++)
        {
            String ssidFound = WiFi.SSID(i);
            Preferences rp;
            rp.begin("wifi_config", true);
            int total = rp.getInt("net_count", 0);
            for (int k = 0; k < total; k++)
            {
                String keySsid = String("ssid_") + k;
                String savedSsid = rp.getString(keySsid.c_str(), "");
                if (savedSsid.length() && savedSsid == ssidFound)
                {
                    int rssi = WiFi.RSSI(i);
                    if (rssi > bestRssi)
                    {
                        bestRssi = rssi;
                        bestIdx = k;
                    }
                }
            }
            rp.end();
        }

        // Try best match first, then the rest sequentially
        auto tryConnectIndex = [&](int idx) -> bool
        {
            Preferences rp;
            rp.begin("wifi_config", true);
            String ssid = rp.getString((String("ssid_") + idx).c_str(), "");
            String pass = rp.getString((String("pass_") + idx).c_str(), "");
            rp.end();
            if (!ssid.length())
                return false;
            Serial.printf("Attempt WiFi: %s\n", ssid.c_str());
            WiFi.begin(ssid.c_str(), pass.length() ? pass.c_str() : nullptr);
            unsigned long start = millis();
            const unsigned long timeoutMs = 8000;
            while (millis() - start < timeoutMs && WiFi.status() != WL_CONNECTED)
            {
                delay(250);
                Serial.print(".");
            }
            Serial.println();
            return WiFi.status() == WL_CONNECTED;
        };

        if (bestIdx >= 0)
        {
            connected = tryConnectIndex(bestIdx);
        }
        if (!connected)
        {
            for (int i = 0; i < count && !connected; i++)
            {
                if (i == bestIdx)
                    continue;
                connected = tryConnectIndex(i);
            }
        }
    }

    if (!connected)
    {
        // Fall back to captive portal; after success, append new network to our list
        if (!wifi_manager.autoConnect(getDeviceName().c_str()))
        {
            Serial.println("Failed to connect and hit timeout");
            delay(3000);
            ESP.restart();
        }

        // Append currently connected network to list (if new)
        String newSsid = WiFi.SSID();
        String newPass;
#if defined(ARDUINO_ARCH_ESP32)
        newPass = WiFi.psk();
#endif
        Preferences wp;
        wp.begin("wifi_config", false);
        int total = wp.getInt("net_count", 0);
        bool exists = false;
        for (int i = 0; i < total; i++)
        {
            String ssidI = wp.getString((String("ssid_") + i).c_str(), "");
            if (ssidI == newSsid)
            {
                exists = true;
                break;
            }
        }
        if (!exists && newSsid.length())
        {
            wp.putString((String("ssid_") + total).c_str(), newSsid);
            wp.putString((String("pass_") + total).c_str(), newPass);
            wp.putInt("net_count", total + 1);
            Serial.printf("Added WiFi network to list: %s\n", newSsid.c_str());
        }
        wp.end();
        connected = true;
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
    if (!mqtt_enabled)
    {
        return;
    }
    if (!mqtt_client.connected())
    {
        Serial.println("MQTT connection lost, reconnecting (no restart)...");
        // Try a few quick attempts without rebooting
        for (int i = 0; i < 3 && !mqtt_client.connected(); ++i)
        {
            mqtt_client.connect(getDeviceName().c_str());
            delay(300);
        }
        if (mqtt_client.connected())
        {
            if (last_sub_topic.length())
            {
                mqtt_client.subscribe(last_sub_topic.c_str(), 2);
            }
            Serial.println("MQTT reconnected");
        }
    }
}

void mqttOnMessage(MQTTClientCallbackSimpleFunction messageReceived)
{
    mqtt_client.onMessage(messageReceived);
}

void subscribeToTopic(String topic)
{
    mqtt_client.subscribe(topic.c_str(), 2);
    last_sub_topic = topic;
    Serial.println("\nListening on Topic: ");
    Serial.print(topic);
}

void publishToTopic(String message)
{
    if (!mqtt_enabled)
        return;
    mqtt_client.publish(getVreundeTopicForDevice().c_str(), message);
}

void mqttLoop()
{
    if (!mqtt_enabled)
        return;
    mqtt_client.loop();
}

void setMqttEnabled(bool enabled)
{
    mqtt_enabled = enabled;
}

bool getMqttEnabled()
{
    return mqtt_enabled;
}
#include <Config.h>
#include <WiFiManager.h>
#include <WiFi.h>
#include <MQTT.h>
#include <PID_v1.h>
#include <Preferences.h>

volatile unsigned long buttonPressStartTime = 0;

unsigned long lastUpdateTime = 0;
int currentPos = 0;
int lastPos = 0;

double Setpoint, Input, Output;
double Kp = .2, Ki = 0.0, Kd = 0.0;
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

WiFiClient wifi_client;
MQTTClient mqtt_client;
WiFiManager wifi_manager;
String deviceId;
String deviceName;
String localMqttTopic;
Preferences preferences;

void saveConfigCallback() {
  Serial.println("Speicherung erforderlich");
}

void generateDeviceId() {
  deviceId = WiFi.macAddress();
  deviceId.replace(":", "");
}

void generateDeviceName() {
  deviceName = "Slidget-" + deviceId;
}

void generateLocalMqttTopic() {
  localMqttTopic = "VREUNDE/slidget/" + deviceId;
}

void connectWiFi(WiFiManagerParameter &custom_mqtt_server, WiFiManagerParameter &custom_remote_mqtt_topic) {
  wifi_manager.addParameter(&custom_mqtt_server);
  wifi_manager.addParameter(&custom_remote_mqtt_topic);
  wifi_manager.setSaveConfigCallback(saveConfigCallback);
  wifi_manager.setConfigPortalTimeout(180);

  if (!wifi_manager.autoConnect(deviceName.c_str())) {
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

  String newRemoteMqttTopic = String(custom_remote_mqtt_topic.getValue());
  if (newRemoteMqttTopic != "" && newRemoteMqttTopic != preferences.getString("remoteMqttTopic")) {
    Serial.println("Neuer Remote MQTT Topic gespeichert: " + newRemoteMqttTopic);
    preferences.putString("remoteMqttTopic", newRemoteMqttTopic);
  }
}

void connectMQTT(const char *mqttServer, String remoteMqttTopic) {
  mqtt_client.begin(mqttServer, wifi_client);
  Serial.print("Connecting to MQTT...");

  int attempts = 0;
  const int maxAttempts = 5;

  while (!mqtt_client.connect(deviceName.c_str())) {
    Serial.print(".");
    delay(1000);
    attempts++;
    if (attempts >= maxAttempts) {
      Serial.println("\nMQTT connection failed! Restarting ESP...");
      delay(2000);
      wifi_manager.resetSettings();
      ESP.restart();
    }
  }

  mqtt_client.subscribe(remoteMqttTopic.c_str(), 2);
  Serial.println("\nMQTT connected!");
  Serial.print("Listening on Topic: ");
  Serial.println(remoteMqttTopic);
}


void performReset()
{
  Serial.print("resetting");
  wifi_manager.erase();
  ESP.restart();
}

void IRAM_ATTR handleResetInterrupt()
{
    if (digitalRead(BOOT_BUTTON_PIN) == LOW)
    {
        buttonPressStartTime = millis();
    }
    else
    {
        if (millis() - buttonPressStartTime >= RESET_TIME)
        {
            performReset();
        }
    }
}

void ensureMQTTConnected() {
  if (!mqtt_client.connected()) {
    Serial.println("MQTT-Verbindung verloren, versuche erneut...");
    connectMQTT(preferences.getString("mqtt_server").c_str(), preferences.getString("remoteMqttTopic"));
  }
}

void messageReceived(String &topic, String &payload) {
  Serial.println("\nIncoming: " + topic + " - " + payload);
  Setpoint = payload.toInt();
}

int readFilteredPot() {
  const int numSamples = 1;
  long sum = 0;
  for (int i = 0; i < numSamples; i++) {
    sum += analogRead(POT_PIN);
    delayMicroseconds(200);
  }
  return sum / numSamples;
}

void setup() {
  Serial.begin(115200);
  
  pinMode(POT_PIN, INPUT);
  pinMode(PWM_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(BOOT_BUTTON_PIN), handleResetInterrupt, CHANGE);

  Serial.println(">clear");

  preferences.begin("wifi_config", false);

  String savedMqttServer = preferences.getString("mqtt_server", "");
  String savedRemoteMqttTopic = preferences.getString("remoteMqttTopic", "default_topic");

  WiFiManagerParameter custom_mqtt_server("mqtt_server", "MQTT Server", savedMqttServer.c_str(), 40);
  WiFiManagerParameter custom_remote_mqtt_topic("incoming_mqtt_topic", "Incoming MQTT Topic", savedRemoteMqttTopic.c_str(), 40);

  generateDeviceId();
  generateDeviceName();
  generateLocalMqttTopic();

  connectWiFi(custom_mqtt_server, custom_remote_mqtt_topic);
  connectMQTT(custom_mqtt_server.getValue(), custom_remote_mqtt_topic.getValue());

  mqtt_client.onMessage(messageReceived);
  myPID.SetMode(AUTOMATIC);
  myPID.SetOutputLimits(-MAX_SPEED, MAX_SPEED);
}

void updateMotor() {
  if (abs(Output) < 50) {
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, LOW);
    analogWrite(PWM_PIN, 0);
    return;
  }

  digitalWrite(IN1_PIN, Output > 0);
  digitalWrite(IN2_PIN, Output < 0);
  analogWrite(PWM_PIN, min(abs(int(Output)), 255));
}

void loop() {
  mqtt_client.loop();
  ensureMQTTConnected();

  Input = readFilteredPot();
  myPID.Compute();
  updateMotor();

  //Serial.print(">Input:");
  //Serial.println(Input);

  //Serial.print(">Output:");
  //Serial.println(Output);


  unsigned long now = millis();
  if (now - lastUpdateTime >= RATE_LIMIT) {
    lastUpdateTime = now;
    if (abs(Input - lastPos) > THRESHOLD) {
      mqtt_client.publish(localMqttTopic.c_str(), String(Input));
      lastPos = Input;
    }
  }
}

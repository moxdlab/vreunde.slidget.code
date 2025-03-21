#include "vreunde_tooling.h"
#include <Config.h>
#include <PID_v1.h>
#include <Preferences.h>

unsigned long lastUpdateTime = 0;
int currentPos = 0;
int lastPos = 0;

double Setpoint, Input, Output;
double Kp = .2, Ki = 0.0, Kd = 0.0;
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

Preferences preferences;

int readFilteredPot() {
  const int numSamples = 1;
  long sum = 0;
  for (int i = 0; i < numSamples; i++) {
    sum += analogRead(POT_PIN);
    delayMicroseconds(200);
  }
  return sum / numSamples;
}

void messageReceived(String &topic, String &payload) {
  Serial.println("\nIncoming: " + topic + " - " + payload);
  Setpoint = payload.toInt();
}

void setup() {
  Serial.begin(115200);
  
  pinMode(POT_PIN, INPUT);
  pinMode(PWM_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);

  Serial.println(">clear");

  preferences.begin("wifi_config", false);

  String savedMqttServer = preferences.getString("mqtt_server", "");
  String savedRemoteMqttTopic = preferences.getString("remoteMqttTopic", "VREUNDE/Slidget/");

  WiFiManagerParameter custom_mqtt_server("mqtt_server", "MQTT Server", savedMqttServer.c_str(), 40);
  WiFiManagerParameter custom_remote_mqtt_topic("incoming_mqtt_topic", "Incoming MQTT Topic", savedRemoteMqttTopic.c_str(), 40);

  addWiFiManagerParameter(custom_mqtt_server);
  addWiFiManagerParameter(custom_remote_mqtt_topic);
  setupWiFiManager("Slidget");

  String newRemoteMqttTopic = String(custom_remote_mqtt_topic.getValue());
  if (newRemoteMqttTopic != "" && newRemoteMqttTopic != preferences.getString("remoteMqttTopic")) {
    Serial.println("New Remote MQTT Topic saved: " + newRemoteMqttTopic);
    preferences.putString("remoteMqttTopic", newRemoteMqttTopic);
  }

  setupMqtt(custom_mqtt_server.getValue());
  subscribeToTopic(custom_remote_mqtt_topic.getValue());
  mqttOnMessage(messageReceived);
 
  myPID.SetMode(AUTOMATIC);
  myPID.SetOutputLimits(-MAX_SPEED, MAX_SPEED);

  Serial.println("\nListening on Topic: ");
  Serial.print(preferences.getString("remoteMqttTopic"));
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
  mqttLoop();
  ensureMqttConnected();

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
      publishToTopic(String(Input));
      lastPos = Input;
    }
  }
}

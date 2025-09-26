#include "vreunde_tooling.h"
#include <Config.h>
#include <PID_v1.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>

#define LED_COUNT 1

Adafruit_NeoPixel px(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

unsigned long lastUpdateTime = 0;
int currentPos = 0;
int lastPos = 0;
int TCHInput = 0;

double Setpoint, Input, Output;
double Kp = .09, Ki = 0, Kd = 0;
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

Preferences preferences;

void messageReceived(String &topic, String &payload) {
  Serial.println("\nIncoming: " + topic + " - " + payload);
  Setpoint = payload.toInt();
}

void setup() {
  Serial.begin(115200);

  px.begin();
  px.setBrightness(100);
  px.show();
  px.setPixelColor(0, px.Color(255,0,0)); px.show();

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(TCH_PIN, INPUT);
  pinMode(POT_PIN, INPUT);
  pinMode(PWM_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);

  Serial.println(">clear");

  preferences.begin("wifi_config", false);

  String savedMqttServer = preferences.getString("mqtt_server", "");
  String savedRemoteMqttTopic = preferences.getString("remoteMqttTopic", "VREUNDE/Slidget/test");

  WiFiManagerParameter custom_mqtt_server("mqtt_server", "MQTT Server", savedMqttServer.c_str(), 40);
  WiFiManagerParameter custom_remote_mqtt_topic("incoming_mqtt_topic", "Incoming MQTT Topic", savedRemoteMqttTopic.c_str(), 40);

  addWiFiManagerParameter(custom_mqtt_server);
  //addWiFiManagerParameter(custom_remote_mqtt_topic);
  setupWiFiManager("Slidget");

  //String newRemoteMqttTopic = String(custom_remote_mqtt_topic.getValue());
  //if (newRemoteMqttTopic != "" && newRemoteMqttTopic != preferences.getString("remoteMqttTopic")) {
  //  Serial.println("New Remote MQTT Topic saved: " + newRemoteMqttTopic);
  //  preferences.putString("remoteMqttTopic", newRemoteMqttTopic);
  //}

  setupMqtt(custom_mqtt_server.getValue());
  //subscribeToTopic(custom_remote_mqtt_topic.getValue());
  subscribeToTopic("VREUNDE/Slidget/test2");
  mqttOnMessage(messageReceived);
 
  myPID.SetMode(AUTOMATIC);
  myPID.SetOutputLimits(-MAX_SPEED, MAX_SPEED);
}

void updateMotor() {
  if (abs(Output) < 20) {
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

  int buttonState = analogRead(TCH_PIN);
  Serial.println(buttonState);

  //if (buttonState == LOW) {
  //  Serial.println("Button gedrückt!");
  //} else {
  //  Serial.println("Button losgelassen!");
  //}

  //TCHInput = analogRead(TCH_PIN);
  //Serial.println(TCHInput);
  //delay(250);

  Input = analogRead(POT_PIN);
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

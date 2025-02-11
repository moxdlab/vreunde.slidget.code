#include <Config.h>
#include <WiFiManager.h>
#include <WiFi.h>
#include <MQTT.h>
#include <PID_v1.h>

unsigned long lastUpdateTime = 0;
int currentPos = 0;
int lastPos = 0;

double Setpoint, Input, Output;
double Kp=.11, Ki=.001, Kd=.003;
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

WiFiClient wifi_client;
MQTTClient mqtt_client; 
WiFiManager wifi_manager;


String deviceName = "Slidget-" + ESP.getEfuseMac();
const char* DEVICE_NAME = deviceName.c_str();

String deviceName = "VREUNDE/slidget/" + deviceName;
const char* LOCAL_MQTT_TOPIC = deviceName.c_str();

const char* REMOTE_MQTT_TOPIC = "VREUNDE/slidget/remoteValue";

WiFiManagerParameter custom_device_name("device_name", "device name", DEVICE_NAME, 40);
WiFiManagerParameter custom_mqtt_server("mqtt_server", "mqtt server", MQTT_SERVER, 40);
WiFiManagerParameter custom_remote_mqtt_topic("incoming_mqtt_topic", "incoming mqtt topic", REMOTE_MQTT_TOPIC, 40);
WiFiManagerParameter custom_local_mqtt_topic("local_mqtt_topic", "local mqtt topic", LOCAL_MQTT_TOPIC, 40);

void connectWiFi() {
  String deviceUUID = "ESP-" + ESP.getEfuseMac();
  wifi_manager.addParameter(&custom_device_name);
  wifi_manager.addParameter(&custom_mqtt_server);
  wifi_manager.addParameter(&custom_remote_mqtt_topic);
  wifi_manager.addParameter(&custom_local_mqtt_topic);
  wifi_manager.setConfigPortalTimeout(180);

  if (!wifi_manager.autoConnect(custom_device_name.getValue())) {
    Serial.println("failed to connect and hit timeout");
    delay(3000);
    ESP.restart();
    delay(5000);
  } 

  Serial.print("Checking WiFi...");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(1000);
  }
  Serial.println("\nWiFi connected!");
}

void connectMQTT() {
  mqtt_client.begin(custom_mqtt_server.getValue(), wifi_client);

  Serial.print("Connecting to MQTT...");
  while (!mqtt_client.connect(custom_device_name.getValue())) {
    Serial.print(".");
    delay(1000);
  }
  mqtt_client.subscribe(custom_remote_mqtt_topic.getValue(), 2);
  Serial.println("\nMQTT connected!");
}

void messageReceived(String &topic, String &payload) {
  Serial.println("Incoming: " + topic + " - " + payload);
  Setpoint = payload.toInt();
}

void setup() {
  pinMode(POT_PIN, INPUT);
  pinMode(PWM_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  Serial.begin(115200);

  connectWiFi();
  connectMQTT();

  mqtt_client.onMessage(messageReceived);

  myPID.SetMode(AUTOMATIC);
  myPID.SetOutputLimits(-MAX_SPEED, MAX_SPEED);
}

void updateMotor() {
  Serial.println(Output);
  if (Output > 50) {
    digitalWrite(IN1_PIN, HIGH);
    digitalWrite(IN2_PIN, LOW);
    analogWrite(PWM_PIN, int(Output));
  } else if (Output < -50)
  {
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, HIGH);
    analogWrite(PWM_PIN, abs(int(Output)));
  } else
  {
    analogWrite(PWM_PIN, 0);
  }
}

void loop() {
  mqtt_client.loop();

  Input = analogRead(POT_PIN);
  myPID.Compute();
  updateMotor();

  unsigned long now = millis();
  if (now - lastUpdateTime >= RATE_LIMIT) {
    lastUpdateTime = now;
    if (abs(Input - lastPos) > THRESHOLD) {
      mqtt_client.publish(custom_local_mqtt_topic.getValue(), String(Input));
      lastPos = Input;
    }
  }
}
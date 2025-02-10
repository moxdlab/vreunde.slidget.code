#ifndef CONFIG_H
#define CONFIG_H

const int POT_PIN = 4;
const int PWM_PIN = 3;
const int IN1_PIN = 5;
const int IN2_PIN = 6;

const int THRESHOLD = 50;
const int MAX_SPEED = 255;
const int MAX_POT_VALUE = 4095;
const int RATE_LIMIT = 20;

const char* MQTT_SERVER = "";
const int MQTT_PORT = 1883;

#endif
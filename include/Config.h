#ifndef CONFIG_H
#define CONFIG_H

// Pin Configuration
const int BOOT_BUTTON_PIN = 9;
const int BUTTON_PIN = 10;
const int LED_PIN = 20;
const int TCH_PIN = 3;
const int POT_PIN = 4;
const int PWM_PIN = 6;
const int IN1_PIN = 7;
const int IN2_PIN = 21;

// LEDC Configuration for silent PWM
const int PWM_CHANNEL = 0;
const int PWM_FREQUENCY = 25000;  // 25kHz - above human hearing
const int PWM_RESOLUTION = 8;      // 8-bit resolution (0-255)

// Motor Control
const int MAX_SPEED = 255;
const int MOTOR_DEADZONE = 20;

// Position Thresholds
const int THRESHOLD = 10;
const int VELOCITY_THRESHOLD = 50;  // Threshold to detect active user movement

// Timing Configuration (milliseconds)
const int PID_UPDATE_INTERVAL = 20;      // 50Hz PID loop
const int MQTT_PUBLISH_INTERVAL = 100;   // 10Hz MQTT publish rate
const int MQTT_CHECK_INTERVAL = 10;      // Check MQTT frequently

#endif
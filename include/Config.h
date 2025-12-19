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
const int PWM_FREQUENCY = 25000; // 25kHz - above human hearing
const int PWM_RESOLUTION = 8;    // 8-bit resolution (0-255)

// Motor Control
const int MAX_SPEED = 255;
const int MOTOR_DEADZONE = 15; // Slightly reduced from 20, but not too aggressive

// Position Thresholds
// ADC range: 0-4095 over ~60mm = ~68 counts/mm
const int THRESHOLD = 50;           // ~0.7mm - balanced accuracy
const int VELOCITY_THRESHOLD = 300; // ~4.4mm/s - detect intentional movement

// Timing Configuration (milliseconds)
const int PID_UPDATE_INTERVAL = 20;    // 50Hz PID loop
const int MQTT_PUBLISH_INTERVAL = 100; // 10Hz MQTT publish rate
const int MQTT_CHECK_INTERVAL = 10;    // Check MQTT frequently

// Remote inactivity timeout: revert REMOTE_SYNC to IDLE if no
// remote movement updates arrive within this window (milliseconds)
const int REMOTE_IDLE_TIMEOUT = 500;

// Touch detection thresholds with hysteresis
// Untouched: ~50020-50682; Touched: ~41680-46826
const uint32_t TOUCH_ON = 48000;               // Enter touched when measurement < 48000
const uint32_t TOUCH_OFF = 49500;              // Exit touched when measurement > 49500
const uint32_t TOUCH_MEASUREMENT_SAMPLES = 50; // Number of samples to average

#endif
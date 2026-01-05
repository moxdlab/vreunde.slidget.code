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
const int MOTOR_DEADZONE = 12; // Balance between precision and noise immunity

// Position Thresholds
// ADC range: 0-4095 over ~60mm = ~68 counts/mm
const int THRESHOLD = 50;           // ~0.74mm - prevent spurious updates from noise/drift
const int VELOCITY_THRESHOLD = 300; // ~4.4mm/s - detect intentional movement

// Timing Configuration (milliseconds)
const int PID_UPDATE_INTERVAL = 20;    // 50Hz PID loop
const int MQTT_PUBLISH_INTERVAL = 100; // 10Hz MQTT publish rate
const int MQTT_CHECK_INTERVAL = 10;    // Check MQTT frequently

// Remote inactivity timeout: revert REMOTE_SYNC to IDLE if no
// remote movement updates arrive within this window (milliseconds)
const int REMOTE_IDLE_TIMEOUT = 500;

// Touch detection thresholds with hysteresis
// Logic: Lower value = Touched (User acts as pullup/noise source)
// Values are sum of microseconds over samples
// Max value (Untouched) = SAMPLES * TIMEOUT_PER_SAMPLE
const uint32_t TOUCH_TIMEOUT_US = 3000;       // Timeout per sample in microseconds
const uint32_t TOUCH_MEASUREMENT_SAMPLES = 5; // Reduced samples to minimize blocking time (was 20)

// Thresholds (Scaled for 5 samples)
// Untouched: Hits timeout (5 * 3000 = 15000)
// Touched: Charges faster (e.g. ~13250)
const uint32_t TOUCH_ON = 14000;  // Enter touched when measurement < 14000
const uint32_t TOUCH_OFF = 14500; // Exit touched when measurement > 14500

#endif
#include "vreunde_tooling.h"
#include <Config.h>
#include <PID_v1.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>

#define LED_COUNT 1

// Movement states
enum MovementState
{
  IDLE,         // No movement, synchronized
  USER_CONTROL, // Local user is actively moving
  REMOTE_SYNC   // Following remote slider position
};

Adafruit_NeoPixel px(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// Timing variables
unsigned long lastPIDUpdate = 0;
unsigned long lastMQTTPublish = 0;
unsigned long lastMQTTCheck = 0;
unsigned long lastVelocityUpdate = 0;
unsigned long lastRemoteUMessageTime = 0; // Last time we received a remote 'U' (movement) update
unsigned long lastTouchCheck = 0;         // Last time we measured touch

// Touch detection
uint32_t lastTouchMeasurement = 50000; // Last measured capacitance index
bool isTouching = false;               // Current touch state
int touchDebounceCounter = 0;          // Debounce counter: require 2 consecutive touched samples

// Position and velocity tracking
int currentPos = 0;
int lastPos = 0;
int remotePos = 0;
float velocity = 0.0;
int lastVelocityPos = 0;

// State machine
MovementState currentState = IDLE;
bool remoteBothMoving = false;   // Track if remote slider detects simultaneous movement
int errorHistory[3] = {0, 0, 0}; // Track last 3 error samples for trend
int errorHistoryIndex = 0;

// PID Controller
double Setpoint, Input, Output;
double Kp = .09, Ki = 0, Kd = 0; // Pure P controller - most stable
double normalKp = 0.09;          // Normal operation gain
double resistanceKp = 0.18;      // Resistance mode gain (2x stronger)
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

Preferences preferences;

void messageReceived(String &topic, String &payload)
{
  Serial.println("\nIncoming: " + topic + " - " + payload);

  // Parse message format: "position:velocity:state"
  int firstColon = payload.indexOf(':');
  int secondColon = payload.indexOf(':', firstColon + 1);

  if (firstColon > 0 && secondColon > 0)
  {
    remotePos = payload.substring(0, firstColon).toInt();
    float remoteVelocity = payload.substring(firstColon + 1, secondColon).toFloat();
    char remoteState = payload.charAt(secondColon + 1);

    // Detect simultaneous movement (both in USER_CONTROL)
    bool wasBothMoving = remoteBothMoving;
    remoteBothMoving = (remoteState == 'U' && currentState == USER_CONTROL);

    // Track last time we saw remote movement updates
    if (remoteState == 'U')
    {
      lastRemoteUMessageTime = millis();
    }

    // Handle remote IDLE state first - even in resistance mode
    if (remoteState == 'I')
    {
      if (currentState == REMOTE_SYNC || remoteBothMoving)
      {
        // Remote went idle, we should too
        currentState = IDLE;
        Serial.println("State: IDLE (remote released)");
        remoteBothMoving = false;

        // Restore normal PID gain if we were in resistance mode
        if (Kp != normalKp)
        {
          Kp = normalKp;
          myPID.SetTunings(Kp, Ki, Kd);
        }
        return;
      }
    }

    if (remoteBothMoving)
    {
      if (!wasBothMoving)
      {
        Serial.println("*** BOTH MOVING - Resistance Mode ***");
      }
      // In resistance mode: actively fight by trying to reach remote's position
      // This creates real physical resistance!
      Setpoint = remotePos;

      // Increase PID gain for stronger resistance
      if (Kp != resistanceKp)
      {
        Kp = resistanceKp;
        myPID.SetTunings(Kp, Ki, Kd);
      }
      return;
    }

    // Clear resistance mode when it ends
    if (wasBothMoving && !remoteBothMoving)
    {
      Serial.println("Resistance mode ended");
      // Restore normal PID gain
      if (Kp != normalKp)
      {
        Kp = normalKp;
        myPID.SetTunings(Kp, Ki, Kd);
      }
    }

    // Only update setpoint if remote is in USER_CONTROL or if we're IDLE
    if (remoteState == 'U' || currentState == IDLE)
    {
      Setpoint = remotePos;

      // Transition to REMOTE_SYNC if we're not in USER_CONTROL
      // Remove velocity check - we should always follow when remote is moving
      if (currentState != USER_CONTROL)
      {
        currentState = REMOTE_SYNC;
      }
    }
  }
  else
  {
    // Fallback: old format (just position)
    remotePos = payload.toInt();
    Setpoint = remotePos;
    if (currentState != USER_CONTROL)
    {
      currentState = REMOTE_SYNC;
    }
    // Treat any legacy position update as movement
    lastRemoteUMessageTime = millis();
  }
}

uint32_t measureTouchCapacitance()
{
  uint32_t measurement = 0;

  for (int i = 0; i < TOUCH_MEASUREMENT_SAMPLES; i++)
  {
    // Discharge capacitor
    pinMode(TCH_PIN, OUTPUT);
    digitalWrite(TCH_PIN, LOW);
    delayMicroseconds(5);

    // Switch to input (WITHOUT pullup - let external pullup charge it)
    pinMode(TCH_PIN, INPUT);
    uint32_t start = micros();

    // Measure time for pin to go HIGH
    while (digitalRead(TCH_PIN) == LOW && (micros() - start) < 1000)
      ;

    measurement += (micros() - start);
  }

  return measurement;
}

// Hysteresis-based touch detection with debounce
bool updateTouchState()
{
  bool rawTouched = false;

  if (!isTouching && lastTouchMeasurement < TOUCH_ON)
  {
    // Not yet touched, but measurement below ON threshold
    rawTouched = true;
  }
  else if (isTouching && lastTouchMeasurement <= TOUCH_OFF)
  {
    // Already touched, and measurement still below OFF threshold (hysteresis)
    rawTouched = true;
  }

  // Debounce: require 2 consecutive rawTouched samples
  if (rawTouched)
  {
    touchDebounceCounter++;
    if (touchDebounceCounter >= 2)
    {
      isTouching = true;
      touchDebounceCounter = 2; // Cap to avoid overflow
    }
  }
  else
  {
    touchDebounceCounter = 0;
    isTouching = false;
  }

  return isTouching;
}

void setup()
{
  Serial.begin(115200);

  px.begin();
  px.setBrightness(100);
  px.show();
  px.setPixelColor(0, px.Color(255, 0, 0));
  px.show();

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(TCH_PIN, INPUT_PULLUP);
  pinMode(POT_PIN, INPUT);
  pinMode(PWM_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);

  // Configure LEDC for silent PWM motor control
  ledcSetup(PWM_CHANNEL, PWM_FREQUENCY, PWM_RESOLUTION);
  ledcAttachPin(PWM_PIN, PWM_CHANNEL);

  Serial.println(">clear");

  preferences.begin("wifi_config", false);

  String savedMqttServer = preferences.getString("mqtt_server", "");
  String savedRemoteMqttTopic = preferences.getString("remoteMqttTopic", "VREUNDE/Slidget/test");

  WiFiManagerParameter custom_mqtt_server("mqtt_server", "MQTT Server", savedMqttServer.c_str(), 40);
  WiFiManagerParameter custom_remote_mqtt_topic("incoming_mqtt_topic", "Incoming MQTT Topic", savedRemoteMqttTopic.c_str(), 40);

  addWiFiManagerParameter(custom_mqtt_server);
  addWiFiManagerParameter(custom_remote_mqtt_topic);
  setupWiFiManager("Slidget");

  String newRemoteMqttTopic = String(custom_remote_mqtt_topic.getValue());
  if (newRemoteMqttTopic != "" && newRemoteMqttTopic != preferences.getString("remoteMqttTopic"))
  {
    Serial.println("New Remote MQTT Topic saved: " + newRemoteMqttTopic);
    preferences.putString("remoteMqttTopic", newRemoteMqttTopic);
  }

  setupMqtt(custom_mqtt_server.getValue());
  subscribeToTopic(custom_remote_mqtt_topic.getValue());
  mqttOnMessage(messageReceived);

  myPID.SetMode(AUTOMATIC);
  myPID.SetOutputLimits(-MAX_SPEED, MAX_SPEED);

  // Initialize position
  currentPos = analogRead(POT_PIN);
  lastPos = currentPos;
  lastVelocityPos = currentPos;
  Setpoint = currentPos;
  Input = currentPos;

  px.setPixelColor(0, px.Color(0, 255, 0)); // Green - ready
  px.show();
}

void updateMotor()
{
  if (abs(Output) < MOTOR_DEADZONE)
  {
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, LOW);
    ledcWrite(PWM_CHANNEL, 0);
    return;
  }

  digitalWrite(IN1_PIN, Output > 0);
  digitalWrite(IN2_PIN, Output < 0);
  ledcWrite(PWM_CHANNEL, min(abs(int(Output)), MAX_SPEED));
}

void updateLED()
{
  // Check for resistance mode first (both moving)
  if (remoteBothMoving)
  {
    // Orange - both users pushing against each other
    px.setPixelColor(0, px.Color(255, 100, 0));
  }
  else
  {
    switch (currentState)
    {
    case IDLE:
      // Green - synchronized and idle
      px.setPixelColor(0, px.Color(0, 255, 0));
      break;
    case USER_CONTROL:
      // Blue - user is actively controlling
      px.setPixelColor(0, px.Color(0, 0, 255));
      break;
    case REMOTE_SYNC:
      // Yellow - following remote position
      px.setPixelColor(0, px.Color(255, 255, 0));
      break;
    }
  }
  px.show();
}

void loop()
{
  unsigned long now = millis();

  // MQTT connection check (high frequency)
  if (now - lastMQTTCheck >= MQTT_CHECK_INTERVAL)
  {
    lastMQTTCheck = now;
    mqttLoop();
    ensureMqttConnected();
  }

  // Calculate velocity (every 50ms for smooth calculation)
  if (now - lastVelocityUpdate >= 50)
  {
    unsigned long deltaTime = now - lastVelocityUpdate;
    lastVelocityUpdate = now;

    int posChange = currentPos - lastVelocityPos;

    // Apply deadband to filter out sensor noise
    if (abs(posChange) < 20)
    { // ~0.3mm - ignore tiny fluctuations
      posChange = 0;
    }

    velocity = (posChange * 1000.0) / deltaTime; // units per second
    lastVelocityPos = currentPos;
  }

  // Measure touch capacitance (every 100ms)
  if (now - lastTouchCheck >= 100)
  {
    lastTouchCheck = now;
    lastTouchMeasurement = measureTouchCapacitance();
    updateTouchState(); // Apply hysteresis and debounce

    // Debug: log touch state changes
    static bool lastTouchState = false;
    if (isTouching != lastTouchState)
    {
      Serial.print("Touch: ");
      Serial.println(isTouching ? "TOUCHED" : "RELEASED");
      lastTouchState = isTouching;
    }
  }

  // PID update loop
  if (now - lastPIDUpdate >= PID_UPDATE_INTERVAL)
  {
    lastPIDUpdate = now;

    // Read current position
    currentPos = analogRead(POT_PIN);
    Input = currentPos;

    // State machine transitions
    int positionError = abs(currentPos - Setpoint);

    if (abs(velocity) > VELOCITY_THRESHOLD)
    {
      // High velocity detected - but is it user or motor?
      // Also require that slider is being physically touched

      if (currentState == IDLE)
      {
        // From IDLE, high velocity + touch means user is moving
        if (isTouching)
        {
          currentState = USER_CONTROL;
          Serial.println("State: USER_CONTROL (velocity + touch)");
        }
      }
      else if (currentState == REMOTE_SYNC)
      {
        // In REMOTE_SYNC with high velocity - check if user is fighting motor
        // Use multi-sample error trend to avoid false positives
        // Also require physical touch to confirm user intent

        // Check if error is consistently increasing over last 3 samples
        bool errorIncreasing = true;
        for (int i = 0; i < 2; i++)
        {
          int idx1 = (errorHistoryIndex + i) % 3;
          int idx2 = (errorHistoryIndex + i + 1) % 3;
          if (errorHistory[idx2] <= errorHistory[idx1] + 20)
          {
            errorIncreasing = false;
            break;
          }
        }

        if (errorIncreasing && positionError > 100 && isTouching)
        {
          // Error consistently increasing + large error + touch = user is fighting motor!
          currentState = USER_CONTROL;
          Serial.println("State: USER_CONTROL (fighting motor - error trend + touch)");
        }
        // Otherwise stay in REMOTE_SYNC - motor is moving us toward target
      }

      // Keep updating setpoint while user is actively moving
      if (currentState == USER_CONTROL)
      {
        Setpoint = currentPos;
      }
    }
    else if (currentState == USER_CONTROL)
    {
      // Velocity dropped - user stopped moving
      // Lock in the final position as setpoint
      Setpoint = currentPos;
      currentState = IDLE;
      Serial.println("State: IDLE (user released)");

      // Immediately send IDLE message so remote slider can also go idle
      String idleMessage = String(currentPos) + ":0:I";
      publishToTopic(idleMessage);
      lastPos = currentPos;
      Serial.println("Sent IDLE notification to remote");
    }
    else if (currentState == REMOTE_SYNC)
    {
      // Check if we've reached the remote position
      // More lenient check - just position error, velocity will naturally be low when stopped
      if (positionError < THRESHOLD)
      {
        currentState = IDLE;
        Serial.println("State: IDLE (synced)");
      }
      else
      {
        // In REMOTE_SYNC with no fresh remote movement updates for a while -> revert to IDLE
        if (now - lastRemoteUMessageTime > REMOTE_IDLE_TIMEOUT)
        {
          currentState = IDLE;
          Serial.println("State: IDLE (remote inactive timeout)");
        }
      }
    }

    // Store error in circular buffer for trend analysis
    errorHistoryIndex = (errorHistoryIndex + 1) % 3;
    errorHistory[errorHistoryIndex] = positionError;

    // Run PID controller
    myPID.Compute();
    updateMotor();
    updateLED();
  }

  // MQTT publish loop
  if (now - lastMQTTPublish >= MQTT_PUBLISH_INTERVAL)
  {
    lastMQTTPublish = now;

    // Only publish when in USER_CONTROL
    if (currentState == USER_CONTROL && abs(currentPos - lastPos) > THRESHOLD)
    {
      // Format: "position:velocity:state"
      char stateChar = 'U';
      String message = String(currentPos) + ":" + String(velocity, 0) + ":" + stateChar;
      publishToTopic(message);
      lastPos = currentPos;

      Serial.print("Published: ");
      Serial.print(message);
      Serial.print(" | State: ");
      Serial.println(stateChar);
    }
  }
}

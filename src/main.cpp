#include "vreunde_tooling.h"
#include <Config.h>
#include <PID_v1.h>
#include <Preferences.h>
#include <Adafruit_NeoPixel.h>
#include <slidget_log.h>

#define LED_COUNT 1

// Movement states
enum MovementState
{
  IDLE,         // No movement, synchronized
  USER_CONTROL, // Local user is actively moving
  REMOTE_SYNC   // Following remote slider position
};

Adafruit_NeoPixel px(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
const uint8_t LED_BRIGHTNESS = 32; // Lower global brightness to reduce glare

// Timing variables
unsigned long lastPIDUpdate = 0;
unsigned long lastMQTTPublish = 0;
unsigned long lastMQTTCheck = 0;
unsigned long lastVelocityUpdate = 0;
unsigned long lastRemoteUMessageTime = 0;           // Last time we received a remote 'U' (movement) update
unsigned long lastTouchCheck = 0;                   // Last time we measured touch
unsigned long bootTime = 0;                         // Track startup time for stabilization
const unsigned long BOOT_STABILIZATION_TIME = 3000; // 3 seconds to stabilize
unsigned long userControlStartTime = 0;             // Track when USER_CONTROL started
const unsigned long USER_CONTROL_TIMEOUT = 10000;   // 10 seconds max in USER_CONTROL without movement
unsigned long lastTimeoutExit = 0;                  // Track last forced timeout exit
const unsigned long TIMEOUT_COOLDOWN = 2000;        // 2 seconds cooldown after timeout
// Standby (timeout) mode via button long-press
bool standbyMode = false;
unsigned long buttonPressStart = 0;
bool buttonWasPressed = false;
bool longPressHandled = false;
const unsigned long STANDBY_LONG_PRESS_MS = 5000;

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
int lastDistanceToRemote = 0; // Track last distance to detect if moving together or apart

// State helpers
const char *movementStateToString(MovementState s)
{
  switch (s)
  {
  case IDLE:
    return "IDLE";
  case USER_CONTROL:
    return "USER_CONTROL";
  case REMOTE_SYNC:
    return "REMOTE_SYNC";
  default:
    return "UNKNOWN";
  }
}

void setState(MovementState newState, const char *reason = nullptr)
{
  if (currentState == newState)
  {
    return;
  }
  currentState = newState;
  if (reason)
  {
    LOG_INFO(String("State: ") + movementStateToString(newState) + " (" + reason + ")");
  }
  else
  {
    LOG_INFO(String("State: ") + movementStateToString(newState));
  }
}

// PID Controller
double Setpoint, Input, Output;
double Kp = .09, Ki = 0.008, Kd = 0; // Pure P controller - most stable
double normalKp = 0.09;              // Normal operation gain
double normalKi = 0.008;             // Normal operation integral
double resistanceKp = 0.50;          // Resistance mode gain (5.5x stronger)
double resistanceKi = 0.0;           // Disable integral in resistance mode (prevents windup oscillation)
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT);

Preferences preferences;

void messageReceived(String &topic, String &payload)
{
  if (standbyMode)
  {
    return; // ignore incoming while in standby
  }
  LOG_DEBUG(String("Incoming: ") + topic + " - " + payload);

  // Parse message format: "position:state"
  int firstColon = payload.indexOf(':');

  if (firstColon > 0)
  {
    remotePos = payload.substring(0, firstColon).toInt();
    char remoteState = payload.charAt(firstColon + 1);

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
      // Remote went idle, we should snap to its last position regardless of our state
      Setpoint = remotePos;
      setState(IDLE, "remote released");
      remoteBothMoving = false;

      // Restore normal PID gains if we were in resistance mode
      if (Kp != normalKp || Ki != normalKi)
      {
        Kp = normalKp;
        Ki = normalKi;
        myPID.SetTunings(Kp, Ki, Kd);
      }
      return;
    }

    if (remoteBothMoving)
    {
      if (!wasBothMoving)
      {
        LOG_INFO("*** BOTH MOVING - Resistance Mode ***");
        // Lock setpoint to CURRENT position - motor will fight any movement away from here
        Setpoint = currentPos;
        lastDistanceToRemote = abs(currentPos - remotePos);
      }

      // Direction-aware resistance: check if users are moving together or apart
      int currentDistance = abs(currentPos - remotePos);
      bool movingApart = currentDistance > lastDistanceToRemote;
      lastDistanceToRemote = currentDistance;

      if (movingApart)
      {
        // Users moving in OPPOSITE directions (distance increasing)
        // Apply FULL resistance - motor tries to hold current position
        // Don't update setpoint - keep it locked!

        // Increase PID gain and disable integral for stronger, stable resistance
        if (Kp != resistanceKp || Ki != resistanceKi)
        {
          Kp = resistanceKp;
          Ki = resistanceKi; // Disable integral to prevent windup oscillation
          myPID.SetTunings(Kp, Ki, Kd);
        }
      }
      else
      {
        // Users moving in SAME direction (distance stable or decreasing)
        // Apply MINIMAL resistance - just normal control
        // Update setpoint to follow movement
        Setpoint = currentPos;

        // Use normal gains - no extra resistance
        if (Kp != normalKp || Ki != normalKi)
        {
          Kp = normalKp;
          Ki = normalKi;
          myPID.SetTunings(Kp, Ki, Kd);
        }
      }
      return;
    }

    // Clear resistance mode when it ends
    if (wasBothMoving && !remoteBothMoving)
    {
      LOG_INFO("Resistance mode ended");
      // Restore normal PID gains (both P and I)
      if (Kp != normalKp || Ki != normalKi)
      {
        Kp = normalKp;
        Ki = normalKi;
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
        setState(REMOTE_SYNC, "remote moving");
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
      setState(REMOTE_SYNC, "legacy remote update");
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
    // Discharge capacitor by pulling pin LOW
    pinMode(TCH_PIN, OUTPUT);
    digitalWrite(TCH_PIN, LOW);
    delayMicroseconds(5);

    // Return to INPUT mode (Floating) and measure time to go HIGH
    // User's body acts as the pull-up/noise source
    pinMode(TCH_PIN, INPUT);

    uint32_t start = micros();
    // Wait for pin to go HIGH or timeout
    while (digitalRead(TCH_PIN) == LOW && (micros() - start) < TOUCH_TIMEOUT_US)
      ;

    measurement += (micros() - start);
  }
  // Measurement logging removed to avoid serial spam; enable only if needed.
  return measurement;
}

// Hysteresis-based touch detection with debounce
bool updateTouchState()
{
  bool rawTouched = false;

  // Logic: Lower value = Touched (Faster charge/noise trigger)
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

  // Debounce: require 2 consecutive rawTouched samples (200ms)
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
  px.setBrightness(LED_BRIGHTNESS);
  px.show();
  px.setPixelColor(0, px.Color(255, 0, 0));
  px.show();

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(TCH_PIN, INPUT); // Set once here, don't change mode in loop
  pinMode(POT_PIN, INPUT);
  pinMode(PWM_PIN, OUTPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);

  // Configure LEDC for silent PWM motor control
  ledcSetup(PWM_CHANNEL, PWM_FREQUENCY, PWM_RESOLUTION);
  ledcAttachPin(PWM_PIN, PWM_CHANNEL);

  Serial.println(">clear");

  preferences.begin("wifi_config", false);

  // MQTT server
  const char *HARDCODED_MQTT_SERVER = "";

  // TODO: CHANGE THIS FOR EACH CONTROLLER - Set the remote device's MQTT topic
  const char *HARDCODED_REMOTE_MQTT_TOPIC = "VREUNDE/Slidget/test";

  setupWiFiManager("Slidget");

  setupMqtt(HARDCODED_MQTT_SERVER);
  subscribeToTopic(HARDCODED_REMOTE_MQTT_TOPIC);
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

  // Record boot time for stabilization period
  bootTime = millis();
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
  if (standbyMode)
  {
    // Magenta for standby mode
    px.setPixelColor(0, px.Color(255, 0, 255));
    px.show();
    return;
  }

  // Red when WiFi is disconnected
  if (WiFi.status() != WL_CONNECTED)
  {
    px.setPixelColor(0, px.Color(255, 0, 0));
    px.show();
    return;
  }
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
  if (!standbyMode && (now - lastMQTTCheck >= MQTT_CHECK_INTERVAL))
  {
    lastMQTTCheck = now;
    mqttLoop();
    ensureMqttConnected();
  }

  // Handle button long-press to toggle standby mode
  {
    bool pressed = digitalRead(BUTTON_PIN) == LOW; // active low
    if (pressed && !buttonWasPressed)
    {
      buttonPressStart = now;
      longPressHandled = false;
    }
    if (pressed && !longPressHandled && (now - buttonPressStart >= STANDBY_LONG_PRESS_MS))
    {
      standbyMode = !standbyMode;
      setMqttEnabled(!standbyMode);
      if (standbyMode)
      {
        // Quiesce control
        currentPos = analogRead(POT_PIN);
        Input = currentPos;
        Setpoint = currentPos;
        setState(IDLE, "standby enabled");
      }
      else
      {
        setState(IDLE, "standby disabled");
      }
      longPressHandled = true; // prevent repeat until release
    }
    if (!pressed && buttonWasPressed)
    {
      longPressHandled = false;
    }
    buttonWasPressed = pressed;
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
      LOG_INFO(String("Touch: ") + (isTouching ? "TOUCHED" : "RELEASED"));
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

    // During boot stabilization, don't allow state transitions
    if (millis() - bootTime < BOOT_STABILIZATION_TIME)
    {
      // Keep slider in IDLE during startup
      Setpoint = currentPos;
      setState(IDLE, "boot stabilization");
    }
    // During timeout cooldown, prevent re-entry to USER_CONTROL
    else if ((now - lastTimeoutExit) < TIMEOUT_COOLDOWN && isTouching)
    {
      // Ignore touch during cooldown period
      LOG_DEBUG("Cooldown active - ignoring touch");
      isTouching = false;
      touchDebounceCounter = 0;
    }
    // Touch-based state machine: primary gate is physical contact
    else if (isTouching && currentState == IDLE)
    {
      // Touch detected from IDLE state
      setState(USER_CONTROL, "touch detected");
      userControlStartTime = now; // Track when we entered USER_CONTROL
    }
    else if (isTouching && currentState == REMOTE_SYNC)
    {
      // Touch detected while in REMOTE_SYNC - user is interfering with motor
      // Seize control and lock to current position
      Setpoint = currentPos;
      setState(USER_CONTROL, "user interfering with motor");
      userControlStartTime = now; // Track when we entered USER_CONTROL
    }
    else if (!isTouching && currentState == USER_CONTROL)
    {
      // Touch released - user has let go
      // Lock in the final position as setpoint (fresh read)
      currentPos = analogRead(POT_PIN);
      Input = currentPos;
      Setpoint = currentPos;
      setState(IDLE, "touch released");

      // If we were in resistance mode, restore PID gains
      if (remoteBothMoving)
      {
        remoteBothMoving = false;
        if (Kp != normalKp || Ki != normalKi)
        {
          Kp = normalKp;
          Ki = normalKi;
          myPID.SetTunings(Kp, Ki, Kd);
        }
      }

      // Immediately send IDLE message so remote slider can also go idle
      String idleMessage = String(currentPos) + ":I";
      publishToTopic(idleMessage);
      lastPos = currentPos;
      LOG_DEBUG("Sent IDLE notification to remote");
    }
    // Stuck detector: Force exit USER_CONTROL if stuck for too long without movement
    else if (currentState == USER_CONTROL && (now - userControlStartTime) > USER_CONTROL_TIMEOUT)
    {
      LOG_WARN("WARNING: USER_CONTROL timeout - forcing to IDLE (possible noise)");
      isTouching = false; // Force reset touch state
      touchDebounceCounter = 0;
      setState(IDLE, "user_control timeout");
      Setpoint = currentPos;
      lastTimeoutExit = now; // Start cooldown period

      // Send IDLE message
      String idleMessage = String(currentPos) + ":I";
      publishToTopic(idleMessage);
      lastPos = currentPos;
    }

    // While in USER_CONTROL, continuously update setpoint to current position
    // EXCEPT when in resistance mode (both users moving)
    if (currentState == USER_CONTROL && !remoteBothMoving)
    {
      Setpoint = currentPos;
    }
    else if (currentState == REMOTE_SYNC)
    {
      // Check if we've reached the remote position
      // More lenient check - just position error, velocity will naturally be low when stopped
      if (positionError < THRESHOLD)
      {
        setState(IDLE, "synced");
      }
      else
      {
        // In REMOTE_SYNC with no fresh remote movement updates for a while -> revert to IDLE
        if (now - lastRemoteUMessageTime > REMOTE_IDLE_TIMEOUT)
        {
          setState(IDLE, "remote inactive timeout");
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
  if (!standbyMode && (now - lastMQTTPublish >= MQTT_PUBLISH_INTERVAL))
  {
    lastMQTTPublish = now;

    // Publish when in USER_CONTROL (movement OR holding)
    if (currentState == USER_CONTROL)
    {
      // Publish if position changed significantly OR if just holding (send periodic updates)
      bool positionChanged = abs(currentPos - lastPos) > THRESHOLD;
      bool holdingInPlace = (now - userControlStartTime) > 500; // Holding for 500ms+

      if (positionChanged || holdingInPlace)
      {
        // Format: "position:state"
        char stateChar = 'U';
        String message = String(currentPos) + ":" + stateChar;
        publishToTopic(message);
        lastPos = currentPos;

        // Reset timeout timer - we're actively in control
        userControlStartTime = now;

        LOG_DEBUG(String(positionChanged ? "Published (moved): " : "Published (holding): ") + message + " | State: " + stateChar);
      }
    }
  }
}

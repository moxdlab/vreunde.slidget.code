#include "vreunde_tooling.h"   // Eigene Header-Datei
#include <Config.h>            // Enthält Pins, Konstanten wie MAX_SPEED, THRESHOLD, RATE_LIMIT etc.
#include <PID_v1.h>            // Bibliothek für den PID-Regler
#include <Preferences.h>       // Bibliothek für nichtflüchtigen Speicher (NVS) auf dem ESP32

// Zeitstempel für Rate-Limit bei MQTT-Publishes
unsigned long lastUpdateTime = 0;

// Variablen für Positionsmessung
int currentPos = 0;
int lastPos = 0;

// PID-Variablen
double Setpoint, Input, Output;         // Sollwert (Zielposition), Istwert (gemessen), Ausgang (Motorsteuerung)
double Kp = .09, Ki = 0, Kd = 0;        // PID-Tuning-Parameter
PID myPID(&Input, &Output, &Setpoint, Kp, Ki, Kd, DIRECT); // Initialisierung des PID-Reglers

Preferences preferences; // Objekt zum Speichern/Laden von Konfigurationen im Flash

// Callback wenn eine MQTT-Nachricht empfangen wird
void messageReceived(String &topic, String &payload) {
  Serial.println("\nIncoming: " + topic + " - " + payload);
  Setpoint = payload.toInt();  // Konvertiere empfangene Nachricht in Integer und setze als Sollwert
}

void setup() {
  Serial.begin(115200); // Serielle Konsole starten

  // Pins initialisieren (aus Config.h)
  pinMode(POT_PIN, INPUT);   // Potentiometer als Positionssensor
  pinMode(PWM_PIN, OUTPUT);  // PWM für Motor
  pinMode(IN1_PIN, OUTPUT);  // Richtung Motor (vorwärts)
  pinMode(IN2_PIN, OUTPUT);  // Richtung Motor (rückwärts)

  Serial.println(">clear"); // Debug-Ausgabe

  // NVS öffnen (Namespace = "wifi_config")
  preferences.begin("wifi_config", false);

  // Gespeicherte MQTT-Server- und Topic-Werte auslesen (mit Default)
  String savedMqttServer = preferences.getString("mqtt_server", "");
  String savedRemoteMqttTopic = preferences.getString("remoteMqttTopic", "VREUNDE/Slidget/");

  // Parameter für WiFiManager (Portal für WLAN + MQTT-Konfig)
  WiFiManagerParameter custom_mqtt_server("mqtt_server", "MQTT Server", savedMqttServer.c_str(), 40);
  WiFiManagerParameter custom_remote_mqtt_topic("incoming_mqtt_topic", "Incoming MQTT Topic", savedRemoteMqttTopic.c_str(), 40);

  // Zusätzliche Eingabefelder ins Captive Portal einfügen
  addWiFiManagerParameter(custom_mqtt_server);
  addWiFiManagerParameter(custom_remote_mqtt_topic);

  // Startet WiFiManager Captive Portal (SSID = "Slidget")
  setupWiFiManager("Slidget");

  // Falls neues Topic gespeichert wurde → ins NVS schreiben
  String newRemoteMqttTopic = String(custom_remote_mqtt_topic.getValue());
  if (newRemoteMqttTopic != "" && newRemoteMqttTopic != preferences.getString("remoteMqttTopic")) {
    Serial.println("New Remote MQTT Topic saved: " + newRemoteMqttTopic);
    preferences.putString("remoteMqttTopic", newRemoteMqttTopic);
  }

  // MQTT-Verbindung aufbauen
  setupMqtt(custom_mqtt_server.getValue());
  // Topic abonnieren
  subscribeToTopic(custom_remote_mqtt_topic.getValue());
  // Callback für einkommende MQTT-Nachrichten setzen
  mqttOnMessage(messageReceived);
 
  // PID-Regler starten
  myPID.SetMode(AUTOMATIC);
  myPID.SetOutputLimits(-MAX_SPEED, MAX_SPEED); // Begrenzung des Outputs (Motorleistung)
}

// Funktion zur Motorsteuerung basierend auf PID-Output
void updateMotor() {
  // Wenn Output sehr klein ist → Motor stoppen (Totzone)
  if (abs(Output) < 20) {
    digitalWrite(IN1_PIN, LOW);
    digitalWrite(IN2_PIN, LOW);
    analogWrite(PWM_PIN, 0);
    return;
  }

  // Richtung je nach Vorzeichen von Output
  digitalWrite(IN1_PIN, Output > 0);  // Vorwärts
  digitalWrite(IN2_PIN, Output < 0);  // Rückwärts
  // Geschwindigkeit = Betrag des Outputs, max. 255 (8-Bit PWM)
  analogWrite(PWM_PIN, min(abs(int(Output)), 255));
}

void loop() {
  // MQTT-Verbindung am Leben halten
  mqttLoop();
  ensureMqttConnected();

  // Aktuelle Position vom Poti lesen
  Input = analogRead(POT_PIN);

  // PID-Regelung berechnen
  myPID.Compute();

  // Motor mit Output steuern
  updateMotor();

  // Debug (auskommentiert)
  // Serial.print(">Input:");
  // Serial.println(Input);
  // Serial.print(">Output:");
  // Serial.println(Output);

  // Rate-Limiting: Publish nur alle RATE_LIMIT ms
  unsigned long now = millis();
  if (now - lastUpdateTime >= RATE_LIMIT) {
    lastUpdateTime = now;

    // Nur publishen, wenn sich Position signifikant verändert hat
    if (abs(Input - lastPos) > THRESHOLD) {
      publishToTopic(String(Input)); // Position an MQTT senden
      lastPos = Input;
    }
  }
}

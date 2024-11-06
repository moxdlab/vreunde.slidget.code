#include <Config.h>
#include <WiFiManager.h>
#include <WiFi.h>
#include <MQTT.h>

int lastSpeed = 0;              //Zuletzt vorgegebene Geschwindigkeit
int speed = 0;                  //Aktuell vorgegebene Geschwindigkeit (Sollgeschwindigkeit)
int setPosFromMQTT = 0;         //Sollwert via MQTT empfangen
int setPos = 0;                 //Sollposition
int actPos = 0;                 //Istposition des Sliders
int actPosOld = 0;              //Letze eingelesene aktuelle Ist-Position
int loopCount = 0;              //Loop Counter für Zyklusabhängige Programmbearbeitung
boolean fSliderActive = false;  //Flag: Slider Positionierung aktiv
boolean fStartNextPos = false;  //Flag: Start in Sollposition von MQTT
boolean fReturn = false;        //Start Slider zurück aktiv 
boolean fForward = false;       //Start Slider vor aktiv
boolean fNewSpeed = false;      //Neue Geschwindigkeitsvorgabe

WiFiClient wifi_client;
MQTTClient mqtt_client; 
WiFiManager wifi_manager;

WiFiManagerParameter custom_device_name("device_name", "device name", DEVICE_NAME, 40);
WiFiManagerParameter custom_mqtt_server("mqtt_server", "mqtt server", MQTT_SERVER, 40);
WiFiManagerParameter custom_mqtt_topic_incoming("mqtt_topic_incoming", "mqtt topic incoming", MQTT_SET_POS, 40);
WiFiManagerParameter custom_mqtt_topic_outgoing("mqtt_topic_outgoing", "mqtt topic outgoing", MQTT_ACT_POS, 40);

void connectWiFi() {
  wifi_manager.addParameter(&custom_device_name);
  wifi_manager.addParameter(&custom_mqtt_server);
  wifi_manager.addParameter(&custom_mqtt_topic_incoming);
  wifi_manager.addParameter(&custom_mqtt_topic_outgoing);
  wifi_manager.setConfigPortalTimeout(180);

  if (!wifi_manager.autoConnect(DEVICE_NAME)) {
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
  while (!mqtt_client.connect(DEVICE_NAME)) {
    Serial.print(".");
    delay(1000);
  }
  mqtt_client.subscribe(MQTT_SET_POS, 2);
  Serial.println("\nMQTT connected!");
}

void messageReceived(String &topic, String &payload) {
  Serial.println("Incoming: " + topic + " - " + payload);
  String s = String(payload);
  setPosFromMQTT = s.toInt();
  fStartNextPos = true; 
}

void setup() {
  pinMode(POT_PIN, INPUT);
  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  Serial.begin(115200);

  connectWiFi();
  connectMQTT();

  mqtt_client.onMessage(messageReceived);
}


void actposToMQTT(boolean fSliderActive){
  loopCount +=1;
  if(loopCount > 1){
    loopCount = 0;
    actPos = analogRead(POT_PIN);
    if(abs(actPos - actPosOld) > PUBLISH_THRESHOLD){
      actPosOld = actPos;
      Serial.println(actPos);
      mqtt_client.publish(MQTT_ACT_POS, String(actPos));
    }
  }
}

int provideSpeed(){
  int varSpeed = 0;
  if(abs(actPos - setPos) > 3000){
     varSpeed = MAX_SPEED - 20;
  }
  else if(abs(actPos - setPos) > 2000){
    varSpeed = MAX_SPEED - 100;
  }
  else if(abs(actPos - setPos) > 1000){
    varSpeed = MAX_SPEED - 130;
  }
  else{
    varSpeed = MAX_SPEED - 155;
  }

  if(varSpeed != lastSpeed){
    lastSpeed = varSpeed;
    fNewSpeed = true;
  }
  return varSpeed;
}

void SliderToPos(int targetValue, int valocity){
   if(abs(actPos - targetValue) > MOVE_THRESHOLD){
       fSliderActive = true;
        if(actPos > targetValue){
             if(!fReturn || fNewSpeed){
                fReturn = true;
                fForward = false;
                fNewSpeed = false;
                analogWrite(IN1_PIN, 0);
                analogWrite(IN2_PIN, valocity);
              }    
       }else{
              if(!fForward || fNewSpeed){
                 fForward = true;
                 fReturn = false;
                 fNewSpeed = false;
                 analogWrite(IN1_PIN, valocity);
                 analogWrite(IN2_PIN, 0); 
              }    
       }
   }else{
       fSliderActive = false;
       fForward = false;
       fReturn = false;
       fNewSpeed = false;
       analogWrite(IN1_PIN, 0);
       analogWrite(IN2_PIN, 0);  
   }
}

void toSetposFromMQTT(){
   if(fStartNextPos){
         if(setPosFromMQTT > 4095){
            setPosFromMQTT = 4095;
          }
          else if(setPosFromMQTT < 0){
            setPosFromMQTT = 0;
          }
          setPos = setPosFromMQTT;
          fSliderActive = true;
          fStartNextPos = false;
    }
    else if(!fSliderActive && (abs(actPos - setPos) > 100)){
          fSliderActive = true;
    }
   if(fSliderActive == true){
      speed = provideSpeed();
      SliderToPos(setPos, speed * 10);
   }
}

void loop() {
  mqtt_client.loop();

  actposToMQTT(!fSliderActive || fSliderActive);
  toSetposFromMQTT();
}
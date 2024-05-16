//Version mit geänderter Ansteuerung des Motor-Treibers u. MQTT
//=============================================================
//******************Code für Slider X**************************
#include "EspMQTTClient.h"
#include <Config.h>
//###############################################
//Slider hier definieren:
#define SliderName "Slider1"                          //Eindeutiger Name für MQTT Connection
#define OwnMQTTsetPos "VREUNDE/slider1/remoteValue"   //Sollposition Topic = VREUNDE/id/remoteValue
#define OwnMQTTactPos "VREUNDE/slider1/localValue"    //Istposition Topic =  VREUNDE/id/localValue
#define HoldPosition 1                                //1 = Version: Letzte Sollposition halten
#define WithoutNodeRed 0                              //1 ==> Wenn Sollwertvorgabe der remote Slider nicht via NodeRed (Optional)
//###############################################

#define potPin    34 
//#define enA     25 //unbenutzt, digitale Reglerfreigabe per Jumper auf high!
#define in1       25 
#define in2       26 
#define scan      32
//----------------------------------------------------------------------------------------------
//Deklaration der Variablen:
//==========================

int val = 0;                    //Eingelesene Istpos. vom Geber 
int maxSpeed = 250;             //Maximale Geschwindigkeit 
int lastSpeed = 0;              //Zuletzt vorgegebene Geschwindigkeit
int speed = 0;                  //Aktuell vorgegebene Geschwindigkeit (Sollgeschwindigkeit)
int setSpeed = 100;             //Optional: Sollgeschwindigkeit zum Positionieren (fix)
int homeSpeed = 125;            //Optional: Sollgeschwindigkeit beim Fahren in Grundstellung (fix)
int setPosFromMQTT = 0;         //Sollwert via MQTT empfangen
int setPos = 0;                 //Sollposition
int actPos = 0;                 //Istposition des Sliders
int actPosOld = 0;              //Letze eingelesene aktuelle Ist-Position
int homePos = 50;               //Optional: Grundstellungsposition
int loopCount = 0;              //Loop Counter für Zyklusabhängige Programmbearbeitung
boolean fSliderActive = false;  //Flag: Slider Positionierung aktiv
boolean fToggle = false;        //Scan Time Toggle Flag
boolean fStartNextPos = false;  //Flag: Start in Sollposition von MQTT
boolean fReturn = false;        //Start Slider zurück aktiv 
boolean fForward = false;       //Start Slider vor aktiv
boolean fNewSpeed = false;      //Neue Geschwindigkeitsvorgabe
//----------------------------------------------------------------------------------------------
//Deklaration der Prototypen:
//==========================
void actposToMQTT(boolean);
void toSetposFromMQTT();
int provideSpeed();
void SliderToPos(int, int);
void controlRemoteSlider(int);
//----------------------------------------------------------------------------------------------
//MQTT client Objekt erstellen mittels überladenem Konstruktor aufruf:
//===================================================================
//(Stellt auch direkt die TCP Verbindung mittels WLAN her)
EspMQTTClient client(
  ssid,                     // ssid des WLAN
  password,                 // Credentials des WLAN
  mqtt_server,              // MQTT Broker server ip
  //"MQTTUsername",         // Can be omitted if not needed
  //"MQTTPassword",         // Can be omitted if not needed
  SliderName,               // Client name that uniquely identify your device
  mqtt_port                 // The MQTT port, default to 1883. this line can be omitted
);
//----------------------------------------------------------------------------------------------
void setup() {
    pinMode(potPin, INPUT);
    //pinMode(enA, OUTPUT); //unbenutzt, digitale Reglerfreigabe per Jumper auf high!
    pinMode(in1, OUTPUT);
    pinMode(in2, OUTPUT);
    pinMode(scan, OUTPUT);
    Serial.begin(115200);
//----------------------------------------------------------------------------------------------
// MQTT setup Function calls (optional)
// ====================================
  // Optionnal functionnalities of EspMQTTClient : 
  client.enableDebuggingMessages(); // Enable debugging messages sent to serial output ==> Empfangene u. gesendete MQTT messages werden automatisch auf Serial Monitor ausgegeben.
  //client.enableHTTPWebUpdater();  // Enable the web updater. User and password default to values of MQTTUsername and MQTTPassword. These can be overrited with enableHTTPWebUpdater("user", "password").
  client.enableLastWillMessage("slider1/lastwill", "I am going offline");  // You can activate the retain flag by setting the third parameter to true
  
}
//----------------------------------------------------------------------------------------------
//Diese Funktion wird einmalig aufgerufen, wenn Wifi und MQTT verbunden sind u. immer wenn Message arrived for subscribed topic.
//==============================================================================================================================
//Als Besonderheit sind hier, wie sonst nur bei Java üblich (Interface), die Callback Funktionen direkt
//mit im Parameter der Funktionen "subscribe" und "executeDelayed" integriert. D.h. diese Funktionen
//können hier direkt überschrieben werden. 
//Achtung: Wildcards, wie z.B. IoTree/# sind nicht möglich. Dafür kann man sich aber direkt für mehrere Topics
//         subscriben!

// This function is called once everything is connected (Wifi and MQTT)
// WARNING : YOU MUST IMPLEMENT IT IF YOU USE EspMQTTClient
void onConnectionEstablished()
{
  //1.:
  // Subscribe to MQTT Topic and display received message to Serial if desired
  client.subscribe(OwnMQTTsetPos, [](const String & payload) {
    //ToDo when Message from Broker arrived for this Topic:
    //****************************************
    String s = String(payload);
    setPosFromMQTT = s.toInt();        //neue Sollposition von MQTT als String empfangen als int speichern
    fStartNextPos = true;              //Startkommando an Positionier-Funktion
    // Optional
    //Serial.print("Message arrived on topic: ");
    //Serial.print("VreundeTH/Slider1/setPos");
    //Serial.print(". Message: ");
    //Serial.print(payload);
    //Serial.println();
    //**************************************** 
  });

  //2.:
  // Subscribe to other topics if desired
  

  //3.: Publish a message imidiately if desired
  // Publish a message to "VreundeTH/Slider1/currentPos"
  //client.publish("VreundeTH/Slider1/currentPos", "ESP32ProtoSlider1 connected", true); // You can activate the retain flag by setting the third parameter to true


  //4.: Publish a message delayed if desired
  // Execute delayed instructions
  //client.executeDelayed(2 * 1000, []() {
  //  client.publish("VreundeTH/Slider1", "ESP32ProtoSlider1 connected 2 sec. ago", false);
  //});
}
//----------------------------------------------------------------------------------------------
//Zyklische Programmbearbeitung:
//==============================
void loop() {
  client.loop();                 //Cyclicle call of the MQTT Client loop function

  actposToMQTT(!fSliderActive || fSliderActive);  //Einlesen und bereitstellen der aktuellen Position für MQTT alle n Zyklen 
  toSetposFromMQTT();                             //Positionierfunktion: Fahren in Sollposition von MQTT
  //toPosition();                                 //Optional: Eigene Positionsvorgabe ohne MQTT
  //Für ScanTime Messung mit Osca
  fToggle = !fToggle;
  if(fToggle){
      digitalWrite(scan, false);
  }else {
      digitalWrite(scan, true);
  }
}
//----------------------------------------------------------------------------------------------
//Verwendete Funktionen:
//======================

//Aktuelle Position dieses Sliders bereitstelle/senden an MQTT.
void actposToMQTT(boolean fRelease){
    if(fRelease){           //Bearbeitungsfreigabe aktuell permanent
      loopCount +=1;
      if(loopCount > 1){  //Bearbeitung nur alle n Zyklen 
        loopCount = 0;
        actPos = analogRead(potPin);          //Istposition einlesen und global bereitstellen
        if(abs(actPos - actPosOld) > 50){     //Nur wenn Änderung > n inkremente ==> publish to MQTT
          actPosOld = actPos;
          char msg_out[8];
          sprintf(msg_out, "%d", actPos);
          client.publish(OwnMQTTactPos, msg_out, false); //Eigene Istposition bereitstellen für andere Slider
          if(WithoutNodeRed == 1){ 
            controlRemoteSlider(actPos);  //Nur dann, wenn dies nicht via NodeRed verschaltet wird
          }
        }
      }
    }
}
//----------------------------------------------------------------------------------------------
//Slider in Soll-Position von MQTT starten.
void toSetposFromMQTT(){
   if(fStartNextPos){        //Neuer Sollwert von MQTT empfangen
        //speed = setSpeed;  //Geschwindigkeit vorgeben wenn ohne provideSpeed() Funktion
        //Sollpos auf plausibilität prüfen:
         if(setPosFromMQTT > 4095){
            setPosFromMQTT = 4095;
          }
          else if(setPosFromMQTT < 0){
            setPosFromMQTT = 0;
          }
          setPos = setPosFromMQTT; //Sollposition von MQTT übernehmen und vorgeben an Positionierung
          fSliderActive = true;
          fStartNextPos = false;
          //Serial.println("*****Start Slider!*****");  //**** Zum debuggen ausgeben ****
    }
    else if(!fSliderActive && (abs(actPos - setPos) > 100) && HoldPosition == 1){ //Nur wenn Slider in der letzten Position gehalten werden soll!
          fSliderActive = true;
    }
   //..........................
   if(fSliderActive == true){
      speed = provideSpeed();     //Geschwindigkeit in Abhängigkeit der Soll-/Istdifferenz bereitstellen
      SliderToPos(setPos, speed);  //Positionierung in die Sollposition
   }
   //..........................
}
//----------------------------------------------------------------------------------------------
//Geschwindigkeit in Abhängigkeit der Soll-Istpos. Differenz bereitstellen.
//maxSpeed wenn Dif > 3000, maxSpeed/2 wenn Dif > 2000, maxSpeed/3 wenn Dif > 1000, sonst maxSpeed/4
//bei stufenloser Geschwindigkeitsanpassung müsste der analogWrite zyklisch aufgerufen werden,
//das macht jedoch Probleme, da nach jedem Aufruf eine neue Ausgabe gemacht wird, beginnend mit High!
int provideSpeed(){
  int varSpeed = 0;
  if(abs(actPos - setPos) > 3000){
     varSpeed = maxSpeed - 20;
  }
  else if(abs(actPos - setPos) > 2000){
    //varSpeed = maxSpeed/2;
    varSpeed = maxSpeed - 100;
  }
  else if(abs(actPos - setPos) > 1000){
    //varSpeed = maxSpeed/3;
    varSpeed = maxSpeed - 130;
  }
  else{
    //varSpeed = maxSpeed/4;
    varSpeed = maxSpeed - 155;
  }

  if(varSpeed != lastSpeed){
    lastSpeed = varSpeed;
    fNewSpeed = true;
  }
  return varSpeed;
}
///----------------------------------------------------------------------------------------------
//Positionierfunktion für Motor-Slider.
void SliderToPos(int targetValue, int valocity){
    //val = analogRead(potPin);   //Istposition optional selbst hier einlesen
    val = actPos;                 //Istposition von actPosToMQTT Funktion bereitstellen (Optional)
    //Serial.println(val);
   
   if(abs(val - targetValue) > 80){
       fSliderActive = true;
        if(val > targetValue){
             if(!fReturn || fNewSpeed){
                fReturn = true;
                fForward = false;
                fNewSpeed = false;
                //Serial.println("***Slider return active***");      //**** Zum debuggen ausgeben ****
                analogWrite(in1, 0);
                analogWrite(in2, valocity);
                //analogWrite(in2, max(min(abs(val - targetValue), 255), 200)); 
              }    
       }else{
              if(!fForward || fNewSpeed){
                 fForward = true;
                 fReturn = false;
                 fNewSpeed = false;
                 //Serial.println("***Slider forward active***");      //**** Zum debuggen ausgeben ****
                 analogWrite(in1, valocity);
                 analogWrite(in2, 0); 
                 //analogWrite(enA, max(min(abs(val - targetValue), 255), 200));
              }    
       }
   }else{
       // Turn off motor
       //Serial.println("*****Stop Slider!*****"); //**** Zum debuggen ausgeben ****
       fSliderActive = false;
       fForward = false;
       fReturn = false;
       fNewSpeed = false;
       analogWrite(in1, 0);
       analogWrite(in2, 0);  
       //analogWrite(enA, 0);
   }
 }
//----------------------------------------------------------
//Eigenen Istwert für andere Slider via MQTT bereitstellen, nur wenn keine Verschaltung via NodeRed
void controlRemoteSlider(int value){
     char msg_out[8];
     sprintf(msg_out, "%d", value);                         //actPos als String
     client.publish("VREUNDE/slider2/remoteValue", msg_out, false);   //Eigene Istposition als Sollposition für andere(n) Slider bereitstellen
     //client.publish("VREUNDE/slider3/remoteValue", msg_out, false); //Eigene Istposition als Sollposition für andere(n) Slider bereitstellen
     //client.publish("VREUNDE/slider4/remoteValue", msg_out, false); //Eigene Istposition als Sollposition für andere(n) Slider bereitstellen
  }
//----------------------------------------------------------
//Optional: Eigene Positionsvorgabe ohne MQTT
void toPosition(){
  if(!fSliderActive){
      setPos += 300;
      if(setPos > 3500){
      setPos = homePos;
      speed = homeSpeed;
      }
      else{
        speed = setSpeed;
      }
  delay(2000);
  }
  //val = analogRead(potPin);
  //Serial.println(val);
  SliderToPos(setPos, speed);
}
//----------------------------------------------------------
//*********************  ENDE  *************************************
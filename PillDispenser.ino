#include <Wire.h>
#include <RTClib.h>
#include <Stepper.h>
#include <LiquidCrystal_PCF8574.h>
#include <WiFi.h>
#include <HTTPClient.h>


const char* ssid = "MG";
const char* password = "KBNY7151";
String logWebhookURL = "https://script.google.com/macros/s/AKfycbyw1dh0bt1UhQFnU8N_CAu6cEusHAhLPnp8faQke8CxAWhc4sRvsw9ZROOJRj4rwFTk/exec";   // <-- POST endpoint


#define STEPS_PER_REV 2048
Stepper stepperMotor(STEPS_PER_REV, 18, 25, 19, 26);


RTC_DS3231 rtc;


LiquidCrystal_PCF8574 lcd(0x27);


#define BUZZER_PIN 16
#define TOUCH_PIN 17


int pillHours[] = {13, 13, 13, 13, 13, 13};
int pillMinutes[] = {6,7,8, 9, 10, 14};
const int numTimes = 6;
bool dispensedFlags[6] = {false,false,false,false,false,false};


String medicineName = "Vitamin D";


bool pillWaiting = false;
unsigned long dispenseMillis = 0;
const unsigned long TOUCH_TIMEOUT = 120000UL;


int totalDispensed = 0;



void sendLog(String eventName, String extraInfo) {
  if (WiFi.status() != WL_CONNECTED) return;

  HTTPClient http;
  http.begin(logWebhookURL);
  http.addHeader("Content-Type", "application/json");

  String json = "{";
  json += "\"event\":\"" + eventName + "\",";
  json += "\"info\":\"" + extraInfo + "\"";
  json += "}";
  Serial.println("Sending log...");
  http.POST(json);
  http.end();
}



void setup() {
  Serial.begin(115200);
  Wire.begin(23, 22);

  rtc.begin();
  stepperMotor.setSpeed(10);

  lcd.begin(16,2);
  lcd.setBacklight(HIGH);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(TOUCH_PIN, INPUT);

 
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  sendLog("SYSTEM_START", "Device Online");

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print("Pill Dispenser");
  lcd.setCursor(0,1);
  lcd.print("Ready");
  delay(2000);
  lcd.clear();
}



void loop() {
  DateTime now = rtc.now();
  int currentHour = now.hour();
  int currentMinute = now.minute();

  // Check schedule
  for(int i=0;i<numTimes;i++){
    if(currentHour == pillHours[i] && currentMinute == pillMinutes[i]){
      if(!dispensedFlags[i]){
        dispenseOnePill(now);
        dispensedFlags[i] = true;
      }
    } else {
      dispensedFlags[i] = false;
    }
  }

  
  if(pillWaiting){
    bool touched = digitalRead(TOUCH_PIN);
    if(touched){
      pillWaiting = false;
      noTone(BUZZER_PIN);

      Serial.println("Pill taken confirmed by touch!");
      sendLog("PILL_TAKEN", "User confirmed by touch");

      lcd.clear();
      lcd.setCursor(0,0);
      lcd.print("Pill Taken!");
      delay(2000);
      lcd.clear();
    } 
    else if(millis() - dispenseMillis > TOUCH_TIMEOUT){
      tone(BUZZER_PIN, 1000);
      sendLog("PILL_MISSED", "No touch detected - ALARM");
    }
  }

  delay(1000);
}



void dispenseOnePill(DateTime now){
  Serial.println("Dispensing pill...");
  sendLog("PILL_DISPENSED", "Pill release started");

  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print(medicineName);
  lcd.setCursor(0,1);
  lcd.print("Time: ");
  lcd.print(now.hour());
  lcd.print(":");
  if(now.minute()<10) lcd.print("0");
  lcd.print(now.minute());

  for(int i = 0; i < 900; i++){
    stepperMotor.step(1);
    delay(1);
  }

  totalDispensed++;
  Serial.print("Total pills dispensed: ");
  Serial.println(totalDispensed);
  sendLog("COUNT_UPDATE", "Total dispensed=" + String(totalDispensed));

  if(totalDispensed >= 6){
    Serial.println("Returning conveyor...");
    for(int i = 0; i < 900*6; i++){
      stepperMotor.step(1);
      delay(1);
    }
    totalDispensed = 0;
    sendLog("CONVEYOR_RESET", "Pill tray reset");
  }

  tone(BUZZER_PIN, 1000);
  delay(500);
  noTone(BUZZER_PIN);

  pillWaiting = true;
  dispenseMillis = millis();

  Serial.println("Pill dispensed, waiting for touch...");
}

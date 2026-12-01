#include <WiFi.h>  //Wi-Fi connection
#include <PubSubClient.h>  //MQTT messaging with mobile app
#include <ArduinoJson.h>    //for Read and create JSON data
#include <Preferences.h>    //Save schedules inside ESP32 memory (NVS)
#include <Wire.h>     //I2C bus for OLED and RTC
#include <ESP32Servo.h>    //Control Servo motor
#include <Adafruit_GFX.h>   //Graphics library for OLD
#include <Adafruit_SSD1306.h>    //OLED display driver
#include <RTClib.h>    //DS3231 Real-Time clock
#include <DHT.h>    //DHT22 temperature sensor
#include <DFRobotDFPlayerMini.h>    //MP3 voice alert player
#include <time.h>   //For Internet time update

// ---------------- WIFI & MQTT CREDENTIALS ----------------
const char* ssid = "Dialog 5G 669";
const char* password = "320@ASDFGH";

const char* mqtt_server = "broker.hivemq.com";   //MQTT broker address
const int mqtt_port = 1883;     //public MQTT port
const char* base_topic = "aido_box_01";    //MQTT topic

// Sri lankan time : UTC + 5:30 = 19800 seconds)
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 19800;
const int   daylightOffset_sec = 0;

//Used to save schedules even after power off
WiFiClient espClient;
PubSubClient client(espClient);
Preferences preferences;

// ---------------- HARDWARE PINS & OBJECTS ----------------
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
RTC_DS3231 rtc;      //realtime clock object
bool rtcWorking = false;

#define DHTPIN 25
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

const int buttonPin = 26; // SOS Button: Pin 26 to GND  
Servo servo1;
const int servoPin1 = 18;
const int irPin1 = 23;
const int vibPin1 = 19;

DFRobotDFPlayerMini myDFPlayer;
bool dfPlayerOnline = false;

// --- MP3 ගොනු අංක ---
#define SND_POWER_ON        1
#define SND_CONNECTED       2
#define SND_OFFLINE         3
#define SND_MEDICATION_TIME 4
#define SND_BEEP            5
#define SND_NOT_DISPENSE    6
#define SND_WATER_TIME      9
#define SND_BEEP2           11

// ---------------- TIMERS & STATE VARIABLES ----------------
unsigned long previousMillis = 0;
unsigned long tempMillis = 0;
unsigned long heartbeatMillis = 0;
unsigned long beepMillis = 0;
unsigned long sosBeepMillis = 0;
unsigned long lastMqttRetry = 0;
unsigned long wifiReconnectTimer = 0;
unsigned long bootFinishedTime = 0;
const long interval = 1000;

bool isMedicineTimeDisplay = false;
bool isCycleRunning = false;
bool isBeeping = false;
bool isSosActive = false;
int lastTriggeredTimeKey = -1; // (hour * 60 + minute) - 08:00, 13:00, 20:00 නිවැරදිව Run වීමට
int lastWaterTimeKey = -1;
bool wifiWasConnected = false;

// Tracks which hoppers dispensed in the current cycle
bool activeHopperA = false;
bool activeHopperB = false;
bool activeHopperC = false;

// Flags to run MQTT test commands
bool hasPendingTest = false;
int pendingA = 0, pendingB = 0, pendingC = 0;

// SOS Button Strong Debounce Variables
unsigned long buttonPressStartTime = 0;
bool buttonCurrentlyPressed = false;
bool buttonActionTaken = false;

// ---------------- SCHEDULE ----------------
struct ScheduleItem {
  char hopper; 
  int hour;
  int minute;
  int pills;
};

#define MAX_SCHEDULES 20
ScheduleItem scheduleList[MAX_SCHEDULES];
int scheduleCount = 0;

// Function Prototypes
void playSound(int fileNum);
void publishMedicineLog(const char* eventName, const char* hopperId);
void connectToWiFi();
void manageWiFiConnection();
void reconnectMQTT();
void checkSosButton();
void loadScheduleFromNVS();
void startFullMedicationProcess(int countA, int countB, int countC);
void runMechanism1();
void waitForSlaveCompletion(char hopperName);
void handleSlaveMessage(char msg);
void showMedicineTimeDisplay();
void resetToNormalClock();
void updateDisplay();
void parseAndApplySchedule(String jsonStr, bool saveToNVS);
void checkWaterSchedule(int h, int m, int s);
void showBootScreen(String line1, String line2);
void getCurrentTime(int &h, int &m, int &s);
void syncTimeWithNTP();

// ---------------- MQTT JSON LOG PUBLISHER ----------------
void publishMedicineLog(const char* eventName, const char* hopperId) {
  if (!client.connected()) {
    Serial.printf("[MQTT Offline] Could not publish %s for Hopper %s\n", eventName, hopperId ? hopperId : "NONE");
    return;
  }

  StaticJsonDocument<128> doc;
  doc["event"] = eventName;
  if (hopperId != nullptr && strlen(hopperId) > 0) {
    doc["hopper"] = hopperId;
  }

  char jsonBuffer[128];
  serializeJson(doc, jsonBuffer); //JSON convert to text string 

  String topic = String(base_topic) + "/medicine_logs";
  client.publish(topic.c_str(), jsonBuffer);      //Send to MQTT broker
  Serial.printf("[MQTT Published] %s -> %s\n", topic.c_str(), jsonBuffer);
}

// OLED තිරයේ ආරම්භක පණිවිඩ පෙන්වන Function එක
void showBootScreen(String line1, String line2) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);  //display frame
  display.setTextSize(1);
  display.setCursor(10, 18);
  display.print(line1);
  display.setCursor(10, 38);
  display.print(line2);
  display.display();
}

// RTC එකෙන් හෝ NTP (Internal Clock) එකෙන් නිවැරදි වෙලාව 
void getCurrentTime(int &h, int &m, int &s) {
  if (rtcWorking) {
    DateTime now = rtc.now();
    if (now.hour() < 24 && now.minute() < 60 && now.second() < 60 && now.year() >= 2025 && now.year() <= 2035) {
      h = now.hour();
      m = now.minute();
      s = now.second();
      return;
    }
  }
  
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 10)) {
    h = timeinfo.tm_hour;
    m = timeinfo.tm_min;
    s = timeinfo.tm_sec;
  } else {
    unsigned long totalSec = millis() / 1000;
    h = (8 + (totalSec / 3600)) % 24;
    m = (totalSec % 3600) / 60;
    s = totalSec % 60;
  }
}

void syncTimeWithNTP() {
  Serial.println("Syncing time from Internet (NTP)...");
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  struct tm timeinfo;
  if (getLocalTime(&timeinfo, 5000)) {
    Serial.printf("OK: Internet Time is %02d:%02d:%02d\n", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
    if (rtcWorking) {
      rtc.adjust(DateTime(timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                          timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec));
      Serial.println("OK: DS3231 RTC updated with accurate Internet time!");
    }
  } else {
    Serial.println("WARNING: Could not fetch NTP time.");
  }
}
// automatically whenever a new MQTT message arrives from the mobile app
void callback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }   //New medication schedule sent from the mobile app
  
  Serial.print("MQTT Message arrived [");
  Serial.print(topic);
  Serial.print("]: ");
  Serial.println(message);

  String topicStr = String(topic);

  if (topicStr == String(base_topic) + "/schedules") {
    Serial.println("New Schedule received from App! Saving to NVS...");
    parseAndApplySchedule(message, true);
    publishMedicineLog("SCHEDULE_SYNCED", nullptr);
  }
  else if (topicStr == String(base_topic) + "/command") {
    message.trim();
    if (message == "EMERGENCY" && (millis() - bootFinishedTime > 5000)) {
      Serial.println("App Command: EMERGENCY triggered!");
      isSosActive = true;
      sosBeepMillis = millis();
      playSound(SND_BEEP2);
    } else if (message == "STOP_EMERGENCY") {
      Serial.println("App Command: STOP_EMERGENCY received!");
      isSosActive = false;
      if (dfPlayerOnline) myDFPlayer.stop();
    } else if (message == "TEST_A") {
      pendingA = 1; pendingB = 0; pendingC = 0; hasPendingTest = true;
    } else if (message == "TEST_B") {
      pendingA = 0; pendingB = 1; pendingC = 0; hasPendingTest = true;
    } else if (message == "TEST_C") {
      pendingA = 0; pendingB = 0; pendingC = 1; hasPendingTest = true;
    }
  }
}
// array into memory and optionally saves it to NVS flash
void parseAndApplySchedule(String jsonStr, bool saveToNVS) {
  DynamicJsonDocument doc(2048);
  DeserializationError error = deserializeJson(doc, jsonStr);
  if (error) {
    Serial.print("JSON Parse Error: ");
    Serial.println(error.c_str());
    return;
  }

  JsonArray arr = doc.as<JsonArray>();
  scheduleCount = 0;
  for (JsonObject obj : arr) {
    if (scheduleCount >= MAX_SCHEDULES) break;
    const char* hopperStr = obj["hopper"] | "A";
    scheduleList[scheduleCount].hopper = hopperStr[0];
    scheduleList[scheduleCount].hour = obj["hour"] | 0;
    scheduleList[scheduleCount].minute = obj["minute"] | 0;
    scheduleList[scheduleCount].pills = obj["pills"] | 1;
    scheduleCount++;
  }

  Serial.printf("Loaded %d schedules:\n", scheduleCount);
  for (int i = 0; i < scheduleCount; i++) {
    Serial.printf("  -> Hopper %c at %02d:%02d (%d pills)\n", 
                  scheduleList[i].hopper, scheduleList[i].hour, scheduleList[i].minute, scheduleList[i].pills);
  }
// Save to memory so schedules remain if power is lost
  if (saveToNVS) {
    preferences.begin("aido_sched", false);
    preferences.putString("json", jsonStr);
    preferences.end();
    Serial.println("Saved schedule to NVS memory.");
  }
}
// Loads saved schedules from NVS on boot
void loadScheduleFromNVS() {
  preferences.begin("aido_sched", true);
  String savedJson = preferences.getString("json", "");
  preferences.end();

  if (savedJson.length() > 0) {
    Serial.println("Restoring schedule from NVS...");
    parseAndApplySchedule(savedJson, false);
  } else {
    Serial.println("Loading default schedule (08:00, 13:00, 20:00)...");
    String defaultJson = "[{\"hopper\":\"A\",\"hour\":8,\"minute\":0,\"pills\":1},{\"hopper\":\"B\",\"hour\":13,\"minute\":0,\"pills\":1},{\"hopper\":\"C\",\"hour\":20,\"minute\":0,\"pills\":1}]";
    parseAndApplySchedule(defaultJson, false);
  }
}
// Connects/reconnects to the MQTT broker every 5 seconds
void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED) return;
  if (millis() - lastMqttRetry < 5000) return; 
  lastMqttRetry = millis();

  Serial.print("Connecting to MQTT Broker...");
  String clientId = "AIDO_Master_ESP32_" + String(random(0xffff), HEX);
  if (client.connect(clientId.c_str())) {
    Serial.println("Connected!");
    client.subscribe((String(base_topic) + "/schedules").c_str());
    client.subscribe((String(base_topic) + "/command").c_str());
    client.publish((String(base_topic) + "/status").c_str(), "{\"online\": true}");
  } else {
    Serial.print("Failed, rc=");
    Serial.println(client.state());
  }
}

void playSound(int fileNum) {
  if (dfPlayerOnline) {
    myDFPlayer.playMp3Folder(fileNum);
  } else {
    Serial.printf("[Audio Skipped - DFPlayer Offline] Track: %d\n", fileNum);
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n\n==========================================");
  Serial.println("   AIDO MASTER BOARD STARTING UP...       ");
  Serial.println("==========================================");
// COMMUNICATION Serial2 
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  Serial2.setTimeout(100);
  Serial1.begin(9600, SERIAL_8N1, 32, 33); 

  Wire.begin(21, 22);
  Wire.setClock(100000);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("ERROR: OLED Display not found!");
  } else {
    showBootScreen("AIDO SMART CARE", "Starting System...");
  }

  if (!rtc.begin()) {
    Serial.println("ERROR: RTC DS3231 not found! Check Pin 21 (SDA) & Pin 22 (SCL) wires.");
    rtcWorking = false;
  } else {
    rtcWorking = true;
    DateTime now = rtc.now();
    if (now.year() < 2025 || now.hour() > 23 || now.minute() > 59) {
      Serial.println("RTC Time invalid! Setting fallback time until Wi-Fi connects...");
      rtc.adjust(DateTime(2026, 11, 30, 0, 30, 0));
    }
  }

  dht.begin();
  pinMode(buttonPin, INPUT_PULLUP);
  pinMode(irPin1, INPUT);
  pinMode(vibPin1, OUTPUT);
  digitalWrite(vibPin1, LOW);

  // Move Hopper A Servo 1 to home position (180 deg) and detach
  servo1.setPeriodHertz(50);
  servo1.attach(servoPin1, 500, 2400);
  servo1.write(180);
  delay(700);
  servo1.detach();
  pinMode(servoPin1, OUTPUT);
  digitalWrite(servoPin1, LOW);

  loadScheduleFromNVS();

  showBootScreen("AIDO SMART CARE", "Checking Audio...");
  if (myDFPlayer.begin(Serial1, false, true)) {
    dfPlayerOnline = true;
    myDFPlayer.volume(25);
    Serial.println("OK: DFPlayer Online. Playing Power ON sound...");
    delay(200);
    playSound(SND_POWER_ON); 
    delay(3000);
  } else {
    Serial.println("WARNING: DFPlayer Mini NOT detected!");
  }
// Connect to Wi-Fi and configure MQTT client
  connectToWiFi();
  wifiWasConnected = (WiFi.status() == WL_CONNECTED);

  client.setServer(mqtt_server, mqtt_port);
  client.setBufferSize(1024);              // Keep MQTT alive during long dispense cycles
  client.setKeepAlive(60);
  client.setCallback(callback);

  bootFinishedTime = millis();
  isSosActive = false;
  updateDisplay();

  Serial.println("==========================================");
  Serial.println("COMMANDS: 't'=Full Test | '1','2','3'=Motors");
  Serial.println("          'o'=Open Tray | 'k'=Close Tray  ");
  Serial.println("          'u'=Ultrasonic Test | 'p'=Audio ");
  Serial.println("          'b'=Check SOS Button Pin State  ");
  Serial.println("==========================================");
}

void connectToWiFi() {
  Serial.print("Connecting to Wi-Fi: ");
  Serial.println(ssid);
  showBootScreen("CONNECTING WIFI:", ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  unsigned long startAttemptTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttemptTime < 10000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("OK: Wi-Fi Connected!");
    showBootScreen("WIFI CONNECTED!", "Syncing Clock...");
    syncTimeWithNTP();
    playSound(SND_CONNECTED); 
    delay(2500);
  } else {
    Serial.println("WARNING: Wi-Fi Offline! Running on saved schedules.");
    showBootScreen("WIFI OFFLINE!", "Using Saved Sched");
    playSound(SND_OFFLINE);   
    delay(2500);
  }
}
//  Wi-Fi connection in the background and reconnects if dropped
void manageWiFiConnection() {
  if (WiFi.status() != WL_CONNECTED) {
    if (wifiWasConnected) {
      Serial.println("Wi-Fi Lost! Playing Offline sound...");
      playSound(SND_OFFLINE);
      wifiWasConnected = false;
      wifiReconnectTimer = millis();
    }
    // Try reconnecting every 30 seconds
    if (millis() - wifiReconnectTimer >= 30000) {
      wifiReconnectTimer = millis();
      Serial.println("Attempting Wi-Fi Reconnect...");
      WiFi.reconnect();
    }
  } else {
    if (!wifiWasConnected) {
      Serial.println("Wi-Fi Reconnected!");
      syncTimeWithNTP();
      playSound(SND_CONNECTED);
      wifiWasConnected = true;
    }
  }
}
// Reads the physical SOS button with debounce and triggers/stops alarm
void checkSosButton() {
  if (millis() - bootFinishedTime < 5000) return;     //Ignore button during first 5sec after boot

  bool pinLow = (digitalRead(buttonPin) == LOW); //pressed


  if (pinLow) {
    if (!buttonCurrentlyPressed) {
      buttonCurrentlyPressed = true;
      buttonPressStartTime = millis();
      buttonActionTaken = false;
    } else {
      unsigned long holdTime = millis() - buttonPressStartTime;
      // Require a 0.4s to 3s steady press to toggle SOS alarm
      if (!buttonActionTaken && holdTime >= 400 && holdTime < 3000) {
        buttonActionTaken = true;
        isSosActive = !isSosActive;

        if (isSosActive) {
          Serial.println("SOS Button Pressed -> ALARM STARTED!");
          playSound(SND_BEEP2); 
          sosBeepMillis = millis();
          // Send SOS alert to caregiver mobile app via MQTT
          if (client.connected()) {
            client.publish((String(base_topic) + "/alert/sos").c_str(), "{\"alert\": \"SOS_TRIGGERED\"}");
          }
        } else {
          Serial.println("SOS Button Pressed -> ALARM STOPPED!");
          if (dfPlayerOnline) myDFPlayer.stop();
        }
      }
    }
  } else {
    buttonCurrentlyPressed = false;
    buttonActionTaken = false;
  }
}

void loop() {
  manageWiFiConnection();

  if (WiFi.status() == WL_CONNECTED) {
    if (!client.connected()) {
      reconnectMQTT();
    } else {
      client.loop();
    }
  }

  if (hasPendingTest) {
    hasPendingTest = false;
    startFullMedicationProcess(pendingA, pendingB, pendingC);
  }

  if (millis() - heartbeatMillis >= 20000) {
    heartbeatMillis = millis();
    if (client.connected()) {
      client.publish((String(base_topic) + "/status").c_str(), "{\"online\": true}");
    }
  }
// Read DHT22 temperature every 30 seconds
  if (millis() - tempMillis >= 30000) {
    tempMillis = millis();
    float t = dht.readTemperature();
    if (!isnan(t)) {
      Serial.printf("Room Temp: %.1f C\n", t);
      if (client.connected()) {
        String tempPayload = "{\"roomTempC\": " + String(t, 1) + "}";
        client.publish((String(base_topic) + "/sensor/temperature").c_str(), tempPayload.c_str());
      }
    }
  }

  if (millis() - previousMillis >= interval) {
    previousMillis = millis();
    
    int curH, curM, curS;
    getCurrentTime(curH, curM, curS);
    int currentTimeKey = (curH * 60) + curM;
// Refresh normal clock on OLED when not showing medicine alert
    if (!isMedicineTimeDisplay) {
      updateDisplay();
    }
//if current time matches any saved medication schedule
    if (curS <= 5 && currentTimeKey != lastTriggeredTimeKey) {
      int pillsA = 0, pillsB = 0, pillsC = 0;
      bool matchFound = false;

      for (int i = 0; i < scheduleCount; i++) {
        if (curH == scheduleList[i].hour && curM == scheduleList[i].minute) {
          matchFound = true;
          if (scheduleList[i].hopper == 'A' || scheduleList[i].hopper == 'a') pillsA += scheduleList[i].pills;
          else if (scheduleList[i].hopper == 'B' || scheduleList[i].hopper == 'b') pillsB += scheduleList[i].pills;
          else if (scheduleList[i].hopper == 'C' || scheduleList[i].hopper == 'c') pillsC += scheduleList[i].pills;
        }
      }
      if (matchFound) {
        lastTriggeredTimeKey = currentTimeKey;
        startFullMedicationProcess(pillsA, pillsB, pillsC);
      }
    }
    //it is time for a scheduled water reminder
    if (curS <= 5 && currentTimeKey != lastWaterTimeKey) {
      checkWaterSchedule(curH, curM, curS);
    }
  }

  if (isBeeping && !isSosActive) {
    if (millis() - beepMillis >= 2500) { 
      beepMillis = millis();
      playSound(SND_BEEP);
    }
  }
// Check SOS button and repeat SOS alarm sound if active
  checkSosButton();
// Repeat medicine reminder beep every 2.5 seconds
  if (isBeeping && !isSosActive) {
  if (isSosActive && (millis() - sosBeepMillis >= 1500)) {
    sosBeepMillis = millis();
    playSound(SND_BEEP2);
  }

  if (Serial2.available() > 0) {
    char slaveMsg = Serial2.read();
    handleSlaveMessage(slaveMsg);
  }
// Manual commands from USB Serial Monitor
  if (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == '\n' || cmd == '\r') return;

    if (cmd == 't' || cmd == 'T') startFullMedicationProcess(1, 1, 1);
    else if (cmd == 'a' || cmd == 'A') startFullMedicationProcess(1, 0, 0);
    else if (cmd == 'b' || cmd == 'B') {
      Serial.printf("SOS Button (Pin 26) Current State: %s (Should be HIGH when not pressed, LOW when pressed)\n",
                    digitalRead(buttonPin) == HIGH ? "HIGH" : "LOW");
    }
    else if (cmd == 'c' || cmd == 'C') startFullMedicationProcess(0, 0, 1);
    else if (cmd == '1') runMechanism1();
    else if (cmd == '2') { Serial.println("Testing Box 2..."); Serial2.write('B'); waitForSlaveCompletion('B'); }
    else if (cmd == '3') { Serial.println("Testing Box 3..."); Serial2.write('C'); waitForSlaveCompletion('C'); }
    else if (cmd == 'o' || cmd == 'O') { Serial.println("Opening Tray..."); Serial2.write('O'); }
    else if (cmd == 'k' || cmd == 'K') { Serial.println("Closing Tray..."); Serial2.write('K'); }
    else if (cmd == 'u' || cmd == 'U') { Serial.println("Requesting Ultrasonic Test..."); Serial2.write('U'); }
    else if (cmd == 'p' || cmd == 'P') { Serial.println("Testing Speaker..."); playSound(SND_MEDICATION_TIME); }
    else if (cmd == 's' || cmd == 'S') { 
      isSosActive = false; 
      if (dfPlayerOnline) myDFPlayer.stop(); 
      Serial.println("SOS Stopped via Serial Monitor."); 
    }
  }
}
// Plays water reminder audio at fixed daily times
void checkWaterSchedule(int h, int m, int s) {
  if ((h == 6 && m == 0) || (h == 8 && m == 0) || (h == 10 && m == 0) || 
      (h == 12 && m == 0) || (h == 14 && m == 0) || (h == 16 && m == 0) || 
      (h == 18 && m == 0) || (h == 20 && m == 0) || (h == 21 && m == 30)) {
    lastWaterTimeKey = (h * 60) + m;
    Serial.println("Water Schedule Triggered! Playing 0009_Water_time.mp3...");
    playSound(SND_WATER_TIME);
  }
}
// Coordinates a full dispensing cycle across Hopper A ,B,C
void startFullMedicationProcess(int countA, int countB, int countC) {
  display.stopscroll();
  isBeeping = false;
  isMedicineTimeDisplay = false;
  if (dfPlayerOnline) myDFPlayer.stop();

  activeHopperA = (countA > 0);
  activeHopperB = (countB > 0);
  activeHopperC = (countC > 0);

  isCycleRunning = true;
  Serial.println("\n--- Starting Full Medication Process ---");
  Serial2.write('S'); //  Tell Secondary Board to start monitoring tray IRs
  delay(150);

  // කලින් ඉතුරු වුණු Ultrasonic දත්ත තියෙනවා නම් ඉවත් කිරීම
  while (Serial2.available() > 0) {
    Serial2.read();
  }

  for (int i = 0; i < countA; i++) runMechanism1();
  for (int i = 0; i < countB; i++) { Serial2.write('B'); waitForSlaveCompletion('B'); }
  for (int i = 0; i < countC; i++) { Serial2.write('C'); waitForSlaveCompletion('C'); }
  Serial2.write('E'); 
}
// Turn on vibration motor for 5 seconds to align pill into slot
void runMechanism1() {
  Serial.println("Box 1 (Hopper A): Vibrating for 5 seconds...");
  digitalWrite(vibPin1, HIGH);
  delay(5000);
  digitalWrite(vibPin1, LOW);
// Rotate Servo 1 from 180 -> 0 -> 180 while watching IR drop sensor
  Serial.println("Box 1 (Hopper A): Rotating Servo 1 (Reversed)...");
  bool box1Detected = false;
  
  servo1.attach(servoPin1, 500, 2400);  // Move down to drop pill
  servo1.write(0);
  unsigned long startTime = millis();
  while (millis() - startTime < 1000) {
    if (digitalRead(irPin1) == LOW) box1Detected = true;
    delay(5);
  }
  
  servo1.write(180);
  startTime = millis();
  while (millis() - startTime < 1000) {     //Return back to home position
    if (digitalRead(irPin1) == LOW) box1Detected = true;
    delay(5);
  }
  servo1.detach();                    // Detach servo to stop jitter/heating
  pinMode(servoPin1, OUTPUT);
  digitalWrite(servoPin1, LOW);

  if (box1Detected) {
    Serial.println(">>> Box 1: medicine deteced");
    publishMedicineLog("DISPENSED", "A");
  } else {
    Serial.println(">>> Box 1: detect උනේ නෑ");
    publishMedicineLog("INCOMPLETE", "A");
  }
}
//  Waits up to 12 seconds for Secondary Board to finish Hopper B or C
void waitForSlaveCompletion(char hopperName) {
  Serial.printf("Waiting for Secondary Board (Box %c)...\n", hopperName);
  char hopperStr[2] = { hopperName, '\0' };
  unsigned long waitStart = millis();
  while (millis() - waitStart < 12000) {
    if (Serial2.available() > 0) {
      char c = Serial2.read();
      if (c == '1') {           //'1' = Pill detected by Hopper B/C IR sensor
        Serial.printf(">>> Box %c: medicine deteced\n", hopperName);
        publishMedicineLog("DISPENSED", hopperStr);
        return;
      } else if (c == '0') {
        Serial.printf(">>> Box %c: detect උනේ නෑ\n", hopperName);  //'0' = No pill detected
        publishMedicineLog("INCOMPLETE", hopperStr);
        return;
      } else {
        handleSlaveMessage(c);
      }
    }
    delay(10);
  }
  Serial.println("ERROR: Secondary Board Timeout! (Check Pin 16/17 wires & GND)");
}

void handleSlaveMessage(char msg) {
  if (msg == 'D') {
    int dist = Serial2.parseInt();
    Serial.print("   [Ultrasonic Distance]: ");
    if (dist >= 999) Serial.println("Out of range (999 cm)");
    else Serial.printf("%d cm\n", dist);
  }
  else if (msg == 'T') {
    Serial.println("Common Tray: Pills Detected! Alerting user...");
    isMedicineTimeDisplay = true;
    showMedicineTimeDisplay();
    playSound(SND_MEDICATION_TIME); 
    delay(4000);
    isBeeping = true;
    beepMillis = millis();
    playSound(SND_BEEP); 
    Serial2.write('W');    // Tell Secondary Board to wait for user hand
  } 
  else if (msg == 'X') {
    Serial.println("Common Tray: No pills detected in common tray.");
    isCycleRunning = false;
  }
  else if (msg == 'H') {
    Serial.println("User Hand Detected (<20cm)! Opening Tray...");
    isBeeping = false;
    if (dfPlayerOnline) myDFPlayer.stop();
  }
  else if (msg == 'R') {
    Serial.println(">>> Final Status: medicine relesed (COLLECTED)");
    if (activeHopperA) publishMedicineLog("COLLECTED", "A");
    if (activeHopperB) publishMedicineLog("COLLECTED", "B");
    if (activeHopperC) publishMedicineLog("COLLECTED", "C");
    if (!activeHopperA && !activeHopperB && !activeHopperC) publishMedicineLog("COLLECTED", "A");
    resetToNormalClock();
  }
  else if (msg == 'N') {
    Serial.println(">>> Final Status: medicine not relesed (UNCOLLECTED)");
    playSound(SND_NOT_DISPENSE); 
    if (activeHopperA) publishMedicineLog("UNCOLLECTED", "A");
    if (activeHopperB) publishMedicineLog("UNCOLLECTED", "B");
    if (activeHopperC) publishMedicineLog("UNCOLLECTED", "C");
    if (!activeHopperA && !activeHopperB && !activeHopperC) publishMedicineLog("UNCOLLECTED", "A");
    resetToNormalClock();
  }
}
 // "MEDICINE TIME" text on the OLED screen
void showMedicineTimeDisplay() {
  display.stopscroll();
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(15, 14);
  display.print("MEDICINE");
  display.setCursor(35, 36);
  display.print("TIME");
  display.display();
  display.startscrollright(0x00, 0x0F);
}

void resetToNormalClock() {
  display.stopscroll();
  isBeeping = false;
  isMedicineTimeDisplay = false;
  isCycleRunning = false;
  updateDisplay();
}

void updateDisplay() {
  int h, m, s;
  getCurrentTime(h, m, s);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE); 
  bool isEvenSecond = (s % 2 == 0); 
  display.drawRect(0, 0, 128, 64, SSD1306_WHITE);
  display.drawRect(2, 2, 124, 60, SSD1306_WHITE);
  display.setTextSize(4); 
  char timeBuffer[6];
  sprintf(timeBuffer, isEvenSecond ? "%02d:%02d" : "%02d %02d", h, m);
  display.setCursor(6, 18);
  display.print(timeBuffer);
  display.display();
}
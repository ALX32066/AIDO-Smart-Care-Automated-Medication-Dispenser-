#include <ESP32Servo.h>
#include <Stepper.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

const int stepsPerRevolution = 2048; 
Stepper myStepper(stepsPerRevolution, 25, 27, 26, 32);

// =====================================================================
// ට්‍රේ එක එළියට/ඇතුළට යා යුතු පියවර ගණන (මෙම අගය වෙනස් කර දුර හදාගන්න)
// =====================================================================
const int TRAY_TRAVEL_STEPS = 2400; 
const int NUDGE_STEPS = 200; // 'f' සහ 'r' Test keys වලින් වරකට යන පියවර ගණන

int currentTestSteps = 0;

Servo servo2;
Servo servo3;

// Box 2 සහ Box 3 සඳහා Pins
const int servoPin2 = 18;
const int servoPin3 = 19;
const int irPin2 = 4;
const int irPin3 = 15;
const int vibPin2 = 12; 
const int vibPin3 = 14;

// Ultrasonic Pins
const int trigPin = 13;
const int echoPin = 33;

// External IR & Common Tray Inside IR Sensors (දෙකක් - OR Gate ලෙස)
const int extIrPin   = 23;  // පොදු ට්‍රේ එකේ ඉදිරිපස IR සෙන්සරය
const int trayIrPin1 = 34;  // පොදු ට්‍රේ එක ඇතුළත පළමු IR සෙන්සරය
const int trayIrPin2 = 35;  // පොදු ට්‍රේ එක ඇතුළත දෙවන IR සෙන්සරය

bool monitoringTray = false;
bool pillInCommonTray = false;
bool waitingForPerson = false;
unsigned long lastUltrasonicPrint = 0;

// Forward Declarations
void disableStepperCoils();
void moveStepperSafe(int totalSteps);
void sendDistanceToMaster(float dist, bool extIrBlocked);
float getDistance();
bool isPillDetectedInTray();
void runMechanism(Servo &srv, int srvPin, int irPin, int vibPin, String boxName, bool matchBoxA);

// සෙන්සර් දෙක OR Gate එකක් ලෙස ක්‍රියා කරන Function එක
// Pin 34 හෝ Pin 35 දෙකෙන් ඕනෑම එකක් LOW වුණොත් true ලබා දේ
bool isPillDetectedInTray() {
  return (digitalRead(trayIrPin1) == LOW) || (digitalRead(trayIrPin2) == LOW);
}

void disableStepperCoils() {
  digitalWrite(25, LOW);
  digitalWrite(26, LOW);
  digitalWrite(27, LOW);
  digitalWrite(32, LOW);
}

void moveStepperSafe(int totalSteps) {
  int chunk = 128;
  int remaining = abs(totalSteps);
  int dir = (totalSteps > 0) ? 1 : -1;

  while (remaining > 0) {
    int stepNow = (remaining < chunk) ? remaining : chunk;
    myStepper.step(dir * stepNow);
    remaining -= stepNow;
    delay(10);
  }
  disableStepperCoils();
}

void sendDistanceToMaster(float dist, bool extIrBlocked) {
  int dInt = (int)dist;
  if (dInt > 999) dInt = 999;
  Serial2.print('D');
  Serial2.println(dInt);
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  Serial.begin(115200);
  delay(500);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);

  while (Serial2.available() > 0) {
    Serial2.read();
  }

  pinMode(25, OUTPUT);
  pinMode(26, OUTPUT);
  pinMode(27, OUTPUT);
  pinMode(32, OUTPUT);
  disableStepperCoils();
  myStepper.setSpeed(12);

  pinMode(irPin2, INPUT);
  pinMode(irPin3, INPUT);
  pinMode(vibPin2, OUTPUT);
  pinMode(vibPin3, OUTPUT);
  digitalWrite(vibPin2, LOW);
  digitalWrite(vibPin3, LOW);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  pinMode(extIrPin, INPUT);
  pinMode(trayIrPin1, INPUT);
  pinMode(trayIrPin2, INPUT);

  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  servo2.setPeriodHertz(50);
  servo3.setPeriodHertz(50);

  // Box B (Servo 2) ආරම්භයේදීම උඩ (180°) තබා detach කිරීම
  servo2.attach(servoPin2, 500, 2400);
  servo2.write(180);
  delay(600);
  servo2.detach();
  pinMode(servoPin2, OUTPUT);
  digitalWrite(servoPin2, LOW);

  Serial.println("====================================================");
  Serial.println("Secondary Board Ready! (Dual Tray IR OR-Gate + Retry Loop Active)");
  Serial.printf("Current TRAY_TRAVEL_STEPS = %d\n", TRAY_TRAVEL_STEPS);
  Serial.println("CALIBRATION KEYS: 'f' = +200 Out | 'r' = -200 In | 'z' = Reset Counter");
  Serial.println("FULL TEST KEYS  : 'o' = Open | 'k' = Close | 'b' = Box 2 | 'c' = Box 3 | 'i' = Check Tray IRs");
  Serial.println("====================================================");
}

void loop() {
  if (monitoringTray) {
    if (isPillDetectedInTray()) {
      pillInCommonTray = true;
    }
  }

  char cmd = 0;
  if (Serial2.available() > 0) {
    cmd = Serial2.read();
  } else if (Serial.available() > 0) {
    char c = Serial.read();
    if (c == 'b' || c == 'B') cmd = 'B';
    else if (c == 'c' || c == 'C') cmd = 'C';
    else if (c == 'o' || c == 'O') cmd = 'O';
    else if (c == 'k' || c == 'K') cmd = 'K';
    else if (c == 'u' || c == 'U') cmd = 'U';
    else if (c == 'f' || c == 'F') cmd = 'F';
    else if (c == 'r' || c == 'R') cmd = 'R';
    else if (c == 'z' || c == 'Z') cmd = 'Z';
    else if (c == 'i' || c == 'I') cmd = 'I';
  }

  if (cmd != 0) {
    if (cmd == 'S') {
      waitingForPerson = false; // අලුත් බෙහෙත් වෙලාවක් ආවොත් පරණ බලාසිටීමේ ලූප් එක නවත්වයි
      monitoringTray = true;
      pillInCommonTray = isPillDetectedInTray();
      Serial.println("Tray IR monitoring started (Dual Sensor OR mode)...");
    } 
    else if (cmd == 'B') {
      runMechanism(servo2, servoPin2, irPin2, vibPin2, "Box 2", true);  // Box A මෙන් 180 -> 0 -> 180
    } 
    else if (cmd == 'C') {
      runMechanism(servo3, servoPin3, irPin3, vibPin3, "Box 3", false); // Box C පරණ විදිහටම
    } 
    else if (cmd == 'E') {
      unsigned long checkStart = millis();
      while (millis() - checkStart < 1000) {
        if (isPillDetectedInTray()) {
          pillInCommonTray = true;
        }
        delay(10);
      }
      monitoringTray = false;

      if (pillInCommonTray) {
        Serial.println("Pills detected in common tray! Notifying Master ('T')...");
        Serial2.write('T');
      } else {
        Serial.println("No pills detected in common tray ('X').");
        Serial2.write('X');
      }
    } 
    else if (cmd == 'W') {
      waitingForPerson = true;
      lastUltrasonicPrint = 0;
      Serial.println("Waiting for user hand (<20cm)...");
    }
    else if (cmd == 'U') {
      Serial.println("Running 5-second Ultrasonic Test...");
      for (int i = 0; i < 10; i++) {
        float d = getDistance();
        bool ir = (digitalRead(extIrPin) == LOW);
        Serial.printf("Ultrasonic: %.1f cm | Front IR: %s\n", d, ir ? "DETECTED" : "CLEAR");
        sendDistanceToMaster(d, ir);
        delay(500);
      }
    }
    else if (cmd == 'I') {
      bool ir1 = (digitalRead(trayIrPin1) == LOW);
      bool ir2 = (digitalRead(trayIrPin2) == LOW);
      bool combined = ir1 || ir2;
      Serial.printf("Tray IR1 (Pin 34): %s | Tray IR2 (Pin 35): %s | Combined (OR): %s\n",
                    ir1 ? "DETECTED" : "CLEAR",
                    ir2 ? "DETECTED" : "CLEAR",
                    combined ? "PILL IN TRAY" : "EMPTY");
    }
    else if (cmd == 'F') {
      myStepper.setSpeed(12);
      moveStepperSafe(-NUDGE_STEPS);
      currentTestSteps += NUDGE_STEPS;
      Serial.printf("[Nudge OUT] Moved %d steps -> Total Position: %d steps\n", NUDGE_STEPS, currentTestSteps);
    }
    else if (cmd == 'R') {
      myStepper.setSpeed(12);
      moveStepperSafe(NUDGE_STEPS);
      currentTestSteps -= NUDGE_STEPS;
      Serial.printf("[Nudge IN ] Moved %d steps -> Total Position: %d steps\n", NUDGE_STEPS, currentTestSteps);
    }
    else if (cmd == 'Z') {
      currentTestSteps = 0;
      Serial.println("Step counter reset to 0.");
    }
    else if (cmd == 'O') {
      Serial.printf("Manual Test: Opening Tray (%d steps)...\n", TRAY_TRAVEL_STEPS);
      myStepper.setSpeed(12);
      moveStepperSafe(-TRAY_TRAVEL_STEPS); 
      Serial.println("Tray Opened.");
    }
    else if (cmd == 'K') {
      Serial.printf("Manual Test: Closing Tray (%d steps)...\n", TRAY_TRAVEL_STEPS);
      myStepper.setSpeed(12);
      moveStepperSafe(TRAY_TRAVEL_STEPS);  
      Serial.println("Tray Closed.");
    }
  }

  if (waitingForPerson) {
    float distance = getDistance();
    bool extMotion = (digitalRead(extIrPin) == LOW);

    if (millis() - lastUltrasonicPrint >= 500) {
      lastUltrasonicPrint = millis();
      sendDistanceToMaster(distance, extMotion);
    }

    if ((distance > 0 && distance <= 20) || extMotion) {
      waitingForPerson = false;
      sendDistanceToMaster(distance, extMotion);

      Serial2.write('H');
      Serial.println("User detected! Opening tray safely...");

      myStepper.setSpeed(12);
      moveStepperSafe(-TRAY_TRAVEL_STEPS); 

      while (true) {
        float d = getDistance();
        bool irBlocked = (digitalRead(extIrPin) == LOW);
        if (millis() - lastUltrasonicPrint >= 500) {
          lastUltrasonicPrint = millis();
          sendDistanceToMaster(d, irBlocked);
        }
        if ((d == 0 || d > 20) && !irBlocked) {
          break; 
        }
        delay(100);
      }

      Serial.println("Hand removed. Waiting 4 seconds before retracting...");
      delay(4000);

      Serial.println("Retracting tray safely...");
      myStepper.setSpeed(12);
      moveStepperSafe(TRAY_TRAVEL_STEPS); 

      delay(500); 

      // සෙන්සර් දෙකෙන් ඕනෑම එකකට පෙත්තක් තවමත් අහුවෙනවා නම් UNCOLLECTED ('N')
      if (isPillDetectedInTray()) {
        Serial.println("medicine not relesed -> Waiting again for user...");
        Serial2.write('N');
        waitingForPerson = true;        // බෙහෙත් ගන්නකම්ම නැවත ස්කෑන් කරයි
        lastUltrasonicPrint = millis();
      } else {
        Serial.println("medicine relesed");
        Serial2.write('R');
        waitingForPerson = false;       // බෙහෙත් ගත් නිසා ලූප් එක නවත්වයි
      }
    }
  }
}

float getDistance() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long dur = pulseIn(echoPin, HIGH, 30000);
  if (dur == 0) return 999; 
  return dur * 0.034 / 2;
}

void runMechanism(Servo &srv, int srvPin, int irPin, int vibPin, String boxName, bool matchBoxA) {
  Serial.println(boxName + ": Vibrating for 5 seconds...");
  digitalWrite(vibPin, HIGH);
  unsigned long vibStart = millis();
  while (millis() - vibStart < 5000) {
    if (monitoringTray && isPillDetectedInTray()) {
      pillInCommonTray = true;
    }
    delay(10);
  }
  digitalWrite(vibPin, LOW);
  delay(300);

  Serial.println(boxName + ": Rotating Servo...");
  bool medicineDetected = false;

  srv.attach(srvPin, 500, 2400);

  int targetAngle = matchBoxA ? 0   : 170;
  int homeAngle   = matchBoxA ? 180 : 10;

  srv.write(targetAngle);
  unsigned long moveStart = millis();
  while (millis() - moveStart < 1000) {
    if (digitalRead(irPin) == LOW) medicineDetected = true;
    if (monitoringTray && isPillDetectedInTray()) pillInCommonTray = true;
    delay(5);
  }

  srv.write(homeAngle);
  moveStart = millis();
  while (millis() - moveStart < 1000) {
    if (digitalRead(irPin) == LOW) medicineDetected = true;
    if (monitoringTray && isPillDetectedInTray()) pillInCommonTray = true;
    delay(5);
  }

  srv.detach();
  pinMode(srvPin, OUTPUT);
  digitalWrite(srvPin, LOW);

  if (medicineDetected) {
    Serial.println(boxName + ": medicine deteced");
    Serial2.write('1');
  } else {
    Serial.println(boxName + ": detect උනේ නෑ");
    Serial2.write('0');
  }
}
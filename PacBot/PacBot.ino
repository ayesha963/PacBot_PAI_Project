//----------------------------------------
//-----------------PACBOT-----------------
//----------------------------------------
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

const bool USE_LCD = true;
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ---------------- PINS ----------------
const int ENA = 9;    // Left  motor speed (PWM)
const int IN1 = 8;
const int IN2 = 7;
const int ENB = 10;   // Right motor speed (PWM)
const int IN3 = 12;
const int IN4 = 13;

const int IR_LEFT_PIN  = 2;
const int IR_RIGHT_PIN = 3;

const int BUZZER_PIN = 11;
const int TRIG_PIN   = A0;
const int ECHO_PIN   = A1;
const int BUTTON_PIN = A2;
const int REED_PIN   = A3; // reed switch: one lead to A3, other to GND

// ---------------- TUNING ----------------
const bool BLACK_IS_HIGH = true;

const int SPEED_STRAIGHT = 180; // was 200, 180
const int SPEED_TURN     = 190; // was 190

const int RIGHT_TRIM_PCT = 0; // % the right motor is slowed on straights (9% = 18 out of 200)
const int KICK_PWM       = 225; // 255 now 220 short start burst
const int KICK_MS        = 250; //250 n0w 150

const int GHOST_CM       = 15;

const unsigned long FINISH_MS      = 100; // both sensors black this long = finish bar
const unsigned long FINISH_GRACE   = 1500; // ignore the finish bar for the first 1.5 s of a run

const int PELLET_POINTS = 10;
const unsigned long PELLET_COOLDOWN_MS = 450;

// ---------------- STATE ----------------
bool gameStarted = false;
bool needKick = false;
bool sLeft = false, sRight = false;
int  curL = 0, curR = 0;

unsigned long lastDistMs = 0, lastBeepMs = 0, lastPrintMs = 0;
unsigned long finishSince = 0, runStartMs = 0, lastPelletMs = 0;
int distanceCm = 999;
int nearCount = 0;
bool prevGhost = false;
bool finished = false;

int score = 0;
int reedNow = HIGH, lastReed = HIGH; // HIGH = no magnet, LOW = magnet

// ---------------- LCD (optional) ----------------
void lcdText(int row, const char* text) {
  if (!USE_LCD) return;
  char buf[17];
  snprintf(buf, sizeof(buf), "%-16s", text);
  lcd.setCursor(0, row);
  lcd.print(buf);
}

void lcdScore() {
  char l[17];
  snprintf(l, sizeof(l), "Score:%d", score);
  lcdText(1, l);
}

// ---------------- MOTORS ----------------
void driveSide(int en, int a, int b, int speed) {
  if (speed > 0)      { digitalWrite(a, HIGH); digitalWrite(b, LOW);  analogWrite(en, constrain(speed, 0, 255)); }
  else if (speed < 0) { digitalWrite(a, LOW);  digitalWrite(b, HIGH); analogWrite(en, constrain(-speed, 0, 255)); }
  else                { digitalWrite(a, LOW);  digitalWrite(b, LOW);  analogWrite(en, 0); }
}

void setMotors(int left, int right) {
  curL = left; curR = right;
  driveSide(ENA, IN1, IN2, left);
  driveSide(ENB, IN3, IN4, right);
}

void stopMotors() { setMotors(0, 0); }

void goStraight() {
  setMotors(SPEED_STRAIGHT, SPEED_STRAIGHT - SPEED_STRAIGHT * RIGHT_TRIM_PCT / 100);
}
void turnLeft()  { setMotors(-SPEED_TURN * 3 / 4, SPEED_TURN); }
void turnRight() { setMotors(SPEED_TURN, -SPEED_TURN * 3 / 4); }

// ---------------- SENSORS ----------------
void readSensors() {
  int l = digitalRead(IR_LEFT_PIN);
  int r = digitalRead(IR_RIGHT_PIN);
  sLeft  = BLACK_IS_HIGH ? (l == HIGH) : (l == LOW);
  sRight = BLACK_IS_HIGH ? (r == HIGH) : (r == LOW);
}

int readDistanceCm() {
  digitalWrite(TRIG_PIN, LOW);  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH); delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long d = pulseIn(ECHO_PIN, HIGH, 5000); // about 80 cm
  if (d == 0) return 999;
  return (int)(d * 0.034 / 2);
}

// Short start burst, same on both sides, ends early when a sensor sees the line
void startKick() {
  setMotors(KICK_PWM, KICK_PWM - KICK_PWM * RIGHT_TRIM_PCT / 100);
  unsigned long k = millis();
  while (millis() - k < KICK_MS) {
    readSensors();
    if (sLeft || sRight) break;
  }
}

void beep(int ms) {
  tone(BUZZER_PIN, 2000);
  delay(ms);
  noTone(BUZZER_PIN);
  digitalWrite(BUZZER_PIN, LOW);
}

void printStatus(const char* state) {
  Serial.print(millis());
  Serial.print(" ");
  Serial.print(state);
  Serial.print(" L="); Serial.print(sLeft ? 1 : 0);
  Serial.print(" R="); Serial.print(sRight ? 1 : 0);
  Serial.print(" d=");  Serial.print(distanceCm);
  Serial.print(" score="); Serial.print(score);
  Serial.print(" motors "); Serial.print(curL);
  Serial.print("/");        Serial.println(curR);
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);
  Serial.println("=== PacBot BOOT (115200 baud) ===");

  if (USE_LCD) {
    Wire.begin();
    lcd.init();
    lcd.backlight();
  }

  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT); pinMode(ENA, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT); pinMode(ENB, OUTPUT);
  stopMotors();

  pinMode(IR_LEFT_PIN, INPUT);
  pinMode(IR_RIGHT_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  lcdText(0, "PacBot Ready!");
  Serial.println("IDLE - press the button to start.");
}

// ---------------- START / STOP ----------------
void startRun() {
  lcd.init(); lcd.backlight();
  if (finished) { score = 0; finished = false; }   // new game after a finish
  gameStarted = true;
  needKick = true;
  nearCount = 0;
  prevGhost = false;
  distanceCm = 999;
  finishSince = 0;
  runStartMs = millis();
  Serial.println(">>> START");
  lcdText(0, "Running...");
  lcdScore();
}

void stopRun(const char* reason) {
  stopMotors();
  gameStarted = false;
  Serial.print(">>> STOP: ");
  Serial.print(reason);
  Serial.print("  FINAL SCORE = ");
  Serial.println(score);
  lcdText(0, finished ? "FINISH!" : "Stopped");
  lcdScore();
}

// ---------------- MAIN LOOP ----------------
void loop() {
  unsigned long now = millis();

  // ---- 1. Pellet (magnet) detection ----
  reedNow = digitalRead(REED_PIN);
  if (gameStarted && lastReed == HIGH && reedNow == LOW &&
      now - lastPelletMs >= PELLET_COOLDOWN_MS) {
    score += PELLET_POINTS;
    lastPelletMs = now;
    tone(BUZZER_PIN, 1500, 80); // does not block driving
    Serial.print("PELLET! score=");
    Serial.println(score);
    lcdScore();
  }
  lastReed = reedNow;

  // ---- 2. Button (start / stop) ----
  if (digitalRead(BUTTON_PIN) == LOW) {
    delay(50);
    if (digitalRead(BUTTON_PIN) == LOW) {
      beep(100);
      if (gameStarted) stopRun("button");
      else             startRun();
      unsigned long w = millis();
      while (digitalRead(BUTTON_PIN) == LOW && millis() - w < 1500);
      delay(100);
    }
  }

  // ---- 3. Idle ----
  if (!gameStarted) {
    if (now - lastPrintMs >= 500) {
      lastPrintMs = now;
      readSensors();
      distanceCm = readDistanceCm(); // so you can test the ultrasonic while idle
      printStatus("IDLE");
    }
    return;
  }

  // ---- 4. Ghost (obstacle) check ----
  if (now - lastDistMs >= 60) {
    lastDistMs = now;
    distanceCm = readDistanceCm();
    if (distanceCm > 0 && distanceCm < GHOST_CM) nearCount++;
    else nearCount = 0;
  }
  bool ghost = (nearCount >= 2);

  if (ghost != prevGhost) {
    prevGhost = ghost;
    Serial.println(ghost ? "GHOST DETECTED" : "GHOST CLEARED");
    lcdText(0, ghost ? "GHOST ALERT!" : "Running...");
  }

  if (ghost) {
    stopMotors();
    needKick = true; // give a small push when the way is clear again
    finishSince = 0;
    if (now - lastBeepMs >= 250) { lastBeepMs = now; beep(40); }
    return;
  }

  // ---- 5. Line following ----
  readSensors();

  // finish bar: both sensors black for FINISH_MS (ignored right after the start)
  if (sLeft && sRight && now - runStartMs > FINISH_GRACE) {
    if (finishSince == 0) finishSince = now;
    if (now - finishSince >= FINISH_MS) {
      finished = true;
      stopRun("finish bar");
      return;
    }
  } else {
    finishSince = 0;
  }

  if (needKick) {
    startKick();
    needKick = false;
    readSensors();
  }

  if (sLeft && !sRight)      turnLeft();
  else if (sRight && !sLeft) turnRight();
  else                       goStraight();

  // ---- 6. Status (every 0.5 s, short line) ----
  if (now - lastPrintMs >= 500) {
    lastPrintMs = now;
    printStatus("RUN");
  }
}

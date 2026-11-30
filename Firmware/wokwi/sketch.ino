/*
  Microplastic Cleaning Boat - WOKWI SIMULATION version
  Same control logic as boat_controller.ino, but the parts Wokwi doesn't have
  are faked so you can watch the boat "drive" its route in the Serial Monitor:

    GPS + compass  -> a tiny physics model moves the boat from the motor speeds
    INA219 battery -> the potentiometer (turn it down to test low battery)
    Leak probe     -> the slide switch (slide it to simulate water inside)
    Ultrasonic     -> real HC-SR04 part (click it and drag the distance slider)
    Motors         -> green LED = left motor speed, blue LED = right motor speed

  Serial Monitor commands: GO, STOP, HOME, S
*/

// ---------------- Pins (same as the real boat) ----------------
const uint8_t PIN_PWMA = 5,  PIN_AIN1 = 7,  PIN_AIN2 = 4;
const uint8_t PIN_PWMB = 6,  PIN_BIN1 = 11, PIN_BIN2 = 12;
const uint8_t PIN_STBY = 13;
const uint8_t PIN_TRIG = A0, PIN_ECHO = A1;
const uint8_t PIN_LEAK = A2;
const uint8_t PIN_BATT_SIM = A4;      // potentiometer stands in for the INA219

// ---------------- Tuning ----------------
const int   CRUISE_PWM        = 140;
const int   MAX_PWM           = 220;
const float STEER_GAIN        = 2.0;
const float WAYPOINT_RADIUS_M = 4.0;
const int   OBSTACLE_CM       = 80;
const unsigned long AVOID_MS  = 1500;
const float BATT_RETURN_V     = 6.9;
const float BATT_CUTOFF_V     = 6.4;
const int   LEAK_THRESHOLD    = 300;

// ---------------- Mission (demo square, about 40 m per side) ----------------
struct Waypoint { float lat; float lon; };
const Waypoint WAYPOINTS[] = {
  {43.000000, -79.000000},   // 0: HOME
  {43.000360, -79.000000},   // 1: ~40 m north
  {43.000360, -78.999510},   // 2: ~40 m east
  {43.000000, -78.999510},   // 3: ~40 m south
};
const uint8_t NUM_WAYPOINTS = sizeof(WAYPOINTS) / sizeof(WAYPOINTS[0]);

// ---------------- Simulated boat ----------------
float simN = 0, simE = 0;             // metres north/east of HOME (the Uno's floats are too coarse for tiny lat/lon steps)
float simHeading = 90;                // starts facing east
int   cmdLeft = 0, cmdRight = 0;      // last motor commands
const float SIM_MAX_SPEED_MS = 4.0;   // speed at full PWM (time-lapse: real boat ~0.5 m/s)
const float SIM_TURN_DPS     = 90;    // turn rate at full differential

// ---------------- State ----------------
enum Mode { IDLE, RUN, AVOID, RETURN_HOME, FAULT };
const char* const MODE_NAMES[] = { "IDLE", "RUN", "AVOID", "HOME", "FAULT" };
Mode mode = IDLE, resumeMode = IDLE;
uint8_t target = 1;
unsigned long avoidStartMs = 0;
const char* faultReason = "";
float battV = 0, headingDeg = 0, distToWpM = 0;
int sonarCm = -1, leakRaw = 0;
unsigned long lastFastMs = 0, lastSonarMs = 0, lastTelemetryMs = 0;
char radioBuf[16];
uint8_t radioLen = 0;

// ---------------- Geo helpers (replace TinyGPSPlus) ----------------
const float DEG2RAD = 0.017453292519943295;
float distanceM(float lat1, float lon1, float lat2, float lon2) {
  float dLat = (lat2 - lat1) * DEG2RAD;
  float dLon = (lon2 - lon1) * DEG2RAD * cos(lat1 * DEG2RAD);
  return 6371000.0 * sqrt(dLat * dLat + dLon * dLon);
}
float courseTo(float lat1, float lon1, float lat2, float lon2) {
  float dLat = (lat2 - lat1);
  float dLon = (lon2 - lon1) * cos(lat1 * DEG2RAD);
  float c = atan2(dLon, dLat) / DEG2RAD;
  return c < 0 ? c + 360 : c;
}
float wrap180(float a) { while (a > 180) a -= 360; while (a < -180) a += 360; return a; }

// ---------------- Motors ----------------
void setMotor(uint8_t pwmPin, uint8_t in1, uint8_t in2, int speed) {
  speed = constrain(speed, -MAX_PWM, MAX_PWM);
  digitalWrite(in1, speed >= 0 ? HIGH : LOW);
  digitalWrite(in2, speed >= 0 ? LOW : HIGH);
  analogWrite(pwmPin, abs(speed));
}
void drive(int left, int right) {
  cmdLeft = constrain(left, -MAX_PWM, MAX_PWM);
  cmdRight = constrain(right, -MAX_PWM, MAX_PWM);
  digitalWrite(PIN_STBY, HIGH);
  setMotor(PIN_PWMA, PIN_AIN1, PIN_AIN2, cmdLeft);
  setMotor(PIN_PWMB, PIN_BIN1, PIN_BIN2, cmdRight);
}
void motorsOff() {
  cmdLeft = cmdRight = 0;
  analogWrite(PIN_PWMA, 0); analogWrite(PIN_PWMB, 0);
  digitalWrite(PIN_AIN1, LOW); digitalWrite(PIN_AIN2, LOW);
  digitalWrite(PIN_BIN1, LOW); digitalWrite(PIN_BIN2, LOW);
  digitalWrite(PIN_STBY, LOW);
}

// ---------------- Simulation step ----------------
void simStep(float dt) {
  float fwd  = (cmdLeft + cmdRight) / 2.0 / 255.0;      // -1..1
  float turn = (cmdLeft - cmdRight) / 255.0;            // + = turning right
  simHeading += turn * SIM_TURN_DPS * dt;
  while (simHeading >= 360) simHeading -= 360;
  while (simHeading < 0)    simHeading += 360;
  float d = fwd * SIM_MAX_SPEED_MS * dt;                // metres this step
  simN += d * cos(simHeading * DEG2RAD);
  simE += d * sin(simHeading * DEG2RAD);
}

// ---------------- Sensors ----------------
int readSonar() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(4);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(20);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (us == 0) return -1;
  return (int)(us / 58UL);
}
void updateSensors() {
  battV = 6.0 + analogRead(PIN_BATT_SIM) * (8.4 - 6.0) / 1023.0;
  headingDeg = simHeading;
  leakRaw = analogRead(PIN_LEAK);
}

void fault(const char* reason) {
  if (mode != FAULT) { mode = FAULT; faultReason = reason; Serial.print(F("FAULT: ")); Serial.println(reason); }
}

// ---------------- Control (same logic as the real boat) ----------------
void steerTo(const Waypoint& wp) {
  float wpN = (wp.lat - WAYPOINTS[0].lat) * 111320.0;
  float wpE = (wp.lon - WAYPOINTS[0].lon) * 111320.0 * cos(WAYPOINTS[0].lat * DEG2RAD);
  float dN = wpN - simN, dE = wpE - simE;
  distToWpM = sqrt(dN * dN + dE * dE);
  float bearing = atan2(dE, dN) / DEG2RAD;
  if (bearing < 0) bearing += 360;
  float err = wrap180(bearing - headingDeg);
  int base = (abs(err) > 60) ? CRUISE_PWM / 2 : CRUISE_PWM;
  int turn = constrain((int)(STEER_GAIN * err), -CRUISE_PWM, CRUISE_PWM);
  drive(base + turn, base - turn);
}

void control() {
  if (leakRaw > LEAK_THRESHOLD)  fault("LEAK");
  else if (battV < BATT_CUTOFF_V) fault("BATTERY FLAT");

  switch (mode) {
    case IDLE: case FAULT:
      motorsOff(); break;
    case AVOID:
      if (millis() - avoidStartMs < AVOID_MS) drive(CRUISE_PWM, -CRUISE_PWM / 2);
      else mode = resumeMode;
      break;
    case RUN: case RETURN_HOME:
      if (sonarCm > 0 && sonarCm < OBSTACLE_CM) {
        Serial.print(F("Obstacle at ")); Serial.print(sonarCm); Serial.println(F(" cm, swerving"));
        resumeMode = mode; mode = AVOID; avoidStartMs = millis(); break;
      }
      if (mode == RUN && battV < BATT_RETURN_V) { Serial.println(F("Battery low, heading home")); mode = RETURN_HOME; }
      if (mode == RETURN_HOME) target = 0;
      steerTo(WAYPOINTS[target]);
      if (distToWpM < WAYPOINT_RADIUS_M) {
        if (mode == RETURN_HOME) { Serial.println(F("Home reached")); mode = IDLE; motorsOff(); }
        else {
          target++; if (target >= NUM_WAYPOINTS) target = 1;
          Serial.print(F(">>> Reached waypoint, next: ")); Serial.println(target);
        }
      }
      break;
  }
}

// ---------------- Radio / Serial ----------------
void sendTelemetry() {
  Serial.print(MODE_NAMES[mode]);
  if (mode == FAULT) { Serial.print(':'); Serial.print(faultReason); }
  Serial.print(F(" wp="));    Serial.print(target);
  Serial.print(F(" dist="));  Serial.print(distToWpM, 1);
  Serial.print(F("m pos=")); Serial.print(simN, 0); Serial.print(','); Serial.print(simE, 0);
  Serial.print(F(" hdg="));  Serial.print(headingDeg, 0);
  Serial.print(F(" L="));     Serial.print(cmdLeft);
  Serial.print(F(" R="));     Serial.print(cmdRight);
  Serial.print(F(" batt="));  Serial.print(battV, 2);
  Serial.print(F("V sonar=")); Serial.print(sonarCm);
  Serial.print(F(" leak="));  Serial.println(leakRaw > LEAK_THRESHOLD ? "WET" : "dry");
}

void handleCommand(char* cmd) {
  for (char* p = cmd; *p; p++) *p = toupper(*p);
  if (strcmp(cmd, "STOP") == 0)      { mode = IDLE; motorsOff(); Serial.println(F("Stopped")); }
  else if (strcmp(cmd, "GO") == 0) {
    if (leakRaw > LEAK_THRESHOLD)    Serial.println(F("Refused: leak detected"));
    else if (battV < BATT_RETURN_V)  Serial.println(F("Refused: battery low"));
    else { mode = RUN; target = 1; Serial.println(F("Mission started")); }
  }
  else if (strcmp(cmd, "HOME") == 0) { if (mode != FAULT) { mode = RETURN_HOME; Serial.println(F("Returning home")); } }
  else if (strcmp(cmd, "S") == 0)    sendTelemetry();
  else                               Serial.println(F("Commands: GO, STOP, HOME, S"));
}

void readRadio() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      radioBuf[radioLen] = '\0';
      if (radioLen > 0) handleCommand(radioBuf);
      radioLen = 0;
    } else if (radioLen < sizeof(radioBuf) - 1) radioBuf[radioLen++] = c;
  }
}

// ---------------- Main ----------------
void setup() {
  pinMode(PIN_PWMA, OUTPUT); pinMode(PIN_AIN1, OUTPUT); pinMode(PIN_AIN2, OUTPUT);
  pinMode(PIN_PWMB, OUTPUT); pinMode(PIN_BIN1, OUTPUT); pinMode(PIN_BIN2, OUTPUT);
  pinMode(PIN_STBY, OUTPUT); pinMode(PIN_TRIG, OUTPUT); pinMode(PIN_ECHO, INPUT);
  motorsOff();
  Serial.begin(9600);
  Serial.println(F("BOAT SIMULATOR READY. Starting the demo route in 2 s (send STOP to stop)."));
  delay(2000);
  updateSensors();
  char go[] = "GO";
  handleCommand(go);
}

void loop() {
  readRadio();
  unsigned long now = millis();
  if (now - lastSonarMs >= 200) { lastSonarMs = now; sonarCm = readSonar(); }
  if (now - lastFastMs >= 100) {
    lastFastMs = now;
    simStep(0.1);
    updateSensors();
    control();
  }
  if (now - lastTelemetryMs >= 1000) { lastTelemetryMs = now; sendTelemetry(); }
}

/*
  Autonomous Microplastic Cleaning Boat working boat. 
  
  Features: 
    - Follows a list of GPS waypoints using the compass for heading
    - Steers by running the two motors at different speeds (no rudder)
    - Swerves away from obstacles seen by the ultrasonic sensor
    - Heads home when the battery gets low, stops on a leak or flat battery
    - Takes commands and sends status over the HC-12 radio

  Libraries needed to operate: 
    - TinyGPSPlus      by Mikal Hart
    - AltSoftSerial    by Paul Stoffregen
    - QMC5883LCompass  by MPrograms
    - Adafruit INA219  by Adafruit

  Radio commands: 
    GO    start the mission        STOP  motors off
    HOME  return to waypoint 0     S     send status now

  NOTE: the HC-12 uses D0/D1 (the same pins as USB).
  Unplug the HC-12 while uploading, then plug it back in.
*/

#include <Wire.h>
#include <AltSoftSerial.h>     // GPS on D8 (RX) and D9 (TX), pins are fixed by the library
#include <TinyGPSPlus.h>
#include <QMC5883LCompass.h>
#include <Adafruit_INA219.h>

// Pins
const uint8_t PIN_PWMA = 5,  PIN_AIN1 = 7,  PIN_AIN2 = 4;   // left motor  (TB6612 channel A)
const uint8_t PIN_PWMB = 6,  PIN_BIN1 = 11, PIN_BIN2 = 12;  // right motor (TB6612 channel B)
const uint8_t PIN_STBY = 13;                                // driver enable; onboard LED lights when motors are live
const uint8_t PIN_TRIG = A0, PIN_ECHO = A1;                 // JSN-SR04T ultrasonic sensor
const uint8_t PIN_LEAK = A2;                                // leak probe inside the enclosure

// Tuning (adjust during testing) 
const int   CRUISE_PWM        = 140;    // base motor speed, 0-255
const int   MAX_PWM           = 220;    // never drive harder than this
const float STEER_GAIN        = 2.0;    // extra PWM per degree of heading error
const float WAYPOINT_RADIUS_M = 4.0;    // GPS is only accurate to about 2-5 m
const int   OBSTACLE_CM       = 80;     // swerve when something is closer than this
const unsigned long AVOID_MS  = 1500;   // how long to swerve
const float BATT_RETURN_V     = 6.9;    // 2S Li-ion: go home below this
const float BATT_CUTOFF_V     = 6.4;    // stop below this to protect the cells
const int   LEAK_THRESHOLD    = 300;    // analog reading that means "wet" (calibrate)
const float MAG_DECLINATION   = 0.0;    // degrees; look up the value for your location
const bool  INVERT_LEFT       = false;  // flip if a motor spins the wrong way
const bool  INVERT_RIGHT      = false;

// Tasks operation
// Waypoint 0 is HOME (where you launch). The boat refuses to start until you
// replace these placeholders with real coordinates from your pond or lake.
struct Waypoint { float lat; float lon; };
const Waypoint WAYPOINTS[] = {
  {0.000000, 0.000000},   // 0: HOME   <- set before launch
  {0.000000, 0.000000},   // 1: sweep start
  {0.000000, 0.000000},   // 2
  {0.000000, 0.000000},   // 3
};
const uint8_t NUM_WAYPOINTS = sizeof(WAYPOINTS) / sizeof(WAYPOINTS[0]);

//Hardware 
AltSoftSerial   gpsSerial;
TinyGPSPlus     gps;
QMC5883LCompass compass;
Adafruit_INA219 ina219;

// ---------------- State ----------------
enum Mode { IDLE, RUN, AVOID, RETURN_HOME, FAULT };
const char* const MODE_NAMES[] = { "IDLE", "RUN", "AVOID", "HOME", "FAULT" };

Mode mode = IDLE;
Mode resumeMode = IDLE;          // where to go back to after swerving
uint8_t target = 1;              // current waypoint index
unsigned long avoidStartMs = 0;
const char* faultReason = "";

float battV = 0, battmA = 0, headingDeg = 0, distToWpM = 0;
int   sonarCm = -1, leakRaw = 0;
bool  inaOk = false;

unsigned long lastFastMs = 0, lastSonarMs = 0, lastTelemetryMs = 0;
char radioBuf[16];
uint8_t radioLen = 0;

// ---------------- Helpers ----------------
float wrap180(float a) {
  while (a > 180)  a -= 360;
  while (a < -180) a += 360;
  return a;
}

bool waypointsSet() {
  return !(WAYPOINTS[0].lat == 0.0 && WAYPOINTS[0].lon == 0.0);
}

bool gpsOk() {
  return gps.location.isValid() && gps.location.age() < 2000;
}

void setMotor(uint8_t pwmPin, uint8_t in1, uint8_t in2, int speed, bool invert) {
  if (invert) speed = -speed;
  speed = constrain(speed, -MAX_PWM, MAX_PWM);
  digitalWrite(in1, speed >= 0 ? HIGH : LOW);
  digitalWrite(in2, speed >= 0 ? LOW : HIGH);
  analogWrite(pwmPin, abs(speed));
}

void drive(int left, int right) {
  digitalWrite(PIN_STBY, HIGH);
  setMotor(PIN_PWMA, PIN_AIN1, PIN_AIN2, left,  INVERT_LEFT);
  setMotor(PIN_PWMB, PIN_BIN1, PIN_BIN2, right, INVERT_RIGHT);
}

void motorsOff() {
  analogWrite(PIN_PWMA, 0);
  analogWrite(PIN_PWMB, 0);
  digitalWrite(PIN_AIN1, LOW); digitalWrite(PIN_AIN2, LOW);
  digitalWrite(PIN_BIN1, LOW); digitalWrite(PIN_BIN2, LOW);
  digitalWrite(PIN_STBY, LOW);
}

void fault(const char* reason) {
  if (mode != FAULT) {
    mode = FAULT;
    faultReason = reason;
    Serial.print(F("FAULT: "));
    Serial.println(reason);
  }
}

// Returns distance in cm, or -1 if nothing echoed back.
int readSonar() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(4);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(20);            // JSN-SR04T wants a longer trigger than the HC-SR04
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);   // ~5 m max
  if (us == 0) return -1;
  return (int)(us / 58UL);
}

// ---------------- Sensors ----------------
void readGps() {
  while (gpsSerial.available()) gps.encode(gpsSerial.read());
}

void updateSensors() {
  if (inaOk) {
    battV  = ina219.getBusVoltage_V() + ina219.getShuntVoltage_mV() / 1000.0;
    battmA = ina219.getCurrent_mA();
  }
  compass.read();
  headingDeg = compass.getAzimuth() + MAG_DECLINATION;
  if (headingDeg < 0)    headingDeg += 360;
  if (headingDeg >= 360) headingDeg -= 360;
  leakRaw = analogRead(PIN_LEAK);
}

// ---------------- Control ----------------
void steerTo(const Waypoint& wp) {
  double lat = gps.location.lat(), lon = gps.location.lng();
  distToWpM = TinyGPSPlus::distanceBetween(lat, lon, wp.lat, wp.lon);
  float bearing = TinyGPSPlus::courseTo(lat, lon, wp.lat, wp.lon);
  float err = wrap180(bearing - headingDeg);              // + means target is to the right
  int base = (abs(err) > 60) ? CRUISE_PWM / 2 : CRUISE_PWM; // slow down for sharp turns
  int turn = constrain((int)(STEER_GAIN * err), -CRUISE_PWM, CRUISE_PWM);
  drive(base + turn, base - turn);                        // left faster = turn right
}

void control() {
  // Safety checks first. These override everything else.
  if (leakRaw > LEAK_THRESHOLD)                fault("LEAK");
  else if (inaOk && battV > 1.0 && battV < BATT_CUTOFF_V) fault("BATTERY FLAT");

  switch (mode) {
    case IDLE:
    case FAULT:
      motorsOff();
      break;

    case AVOID:
      if (millis() - avoidStartMs < AVOID_MS) drive(CRUISE_PWM, -CRUISE_PWM / 2);  // pivot right
      else mode = resumeMode;
      break;

    case RUN:
    case RETURN_HOME:
      if (!gpsOk()) { motorsOff(); break; }     // hold still until the GPS has a fix
      if (sonarCm > 0 && sonarCm < OBSTACLE_CM) {
        resumeMode = mode;
        mode = AVOID;
        avoidStartMs = millis();
        break;
      }
      if (mode == RUN && inaOk && battV > 1.0 && battV < BATT_RETURN_V) {
        Serial.println(F("Battery low, heading home"));
        mode = RETURN_HOME;
      }
      if (mode == RETURN_HOME) target = 0;
      steerTo(WAYPOINTS[target]);
      if (distToWpM < WAYPOINT_RADIUS_M) {
        if (mode == RETURN_HOME) {
          Serial.println(F("Home reached"));
          mode = IDLE;
          motorsOff();
        } else {
          target++;
          if (target >= NUM_WAYPOINTS) target = 1;   // repeat the sweep
          Serial.print(F("Next waypoint: "));
          Serial.println(target);
        }
      }
      break;
  }
}

// ---------------- Radio ----------------
void sendTelemetry() {
  Serial.print(MODE_NAMES[mode]);
  if (mode == FAULT) { Serial.print(':'); Serial.print(faultReason); }
  Serial.print(F(" wp="));   Serial.print(target);
  Serial.print(F(" dist="));  Serial.print(distToWpM, 1);
  Serial.print(F(" lat="));   Serial.print(gps.location.lat(), 6);
  Serial.print(F(" lon="));   Serial.print(gps.location.lng(), 6);
  Serial.print(F(" sats="));  Serial.print(gps.satellites.value());
  Serial.print(F(" hdg="));   Serial.print(headingDeg, 0);
  Serial.print(F(" batt="));  Serial.print(battV, 2);
  Serial.print(F("V "));      Serial.print(battmA, 0);
  Serial.print(F("mA sonar=")); Serial.print(sonarCm);
  Serial.print(F(" leak="));  Serial.println(leakRaw);
}

void handleCommand(char* cmd) {
  for (char* p = cmd; *p; p++) *p = toupper(*p);

  if (strcmp(cmd, "STOP") == 0) {
    mode = IDLE; motorsOff();
    Serial.println(F("Stopped"));
  } else if (strcmp(cmd, "GO") == 0) {
    if (!waypointsSet())            Serial.println(F("Set real WAYPOINTS in the code first"));
    else if (leakRaw > LEAK_THRESHOLD) Serial.println(F("Refused: leak detected"));
    else if (inaOk && battV > 1.0 && battV < BATT_RETURN_V) Serial.println(F("Refused: battery low"));
    else { mode = RUN; target = 1; Serial.println(F("Mission started")); }
  } else if (strcmp(cmd, "HOME") == 0) {
    if (waypointsSet() && mode != FAULT) { mode = RETURN_HOME; Serial.println(F("Returning home")); }
  } else if (strcmp(cmd, "S") == 0) {
    sendTelemetry();
  } else {
    Serial.println(F("Commands: GO, STOP, HOME, S"));
  }
}

void readRadio() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      radioBuf[radioLen] = '\0';
      if (radioLen > 0) handleCommand(radioBuf);
      radioLen = 0;
    } else if (radioLen < sizeof(radioBuf) - 1) {
      radioBuf[radioLen++] = c;
    }
  }
}

// ---------------- Main ----------------
void setup() {
  pinMode(PIN_PWMA, OUTPUT); pinMode(PIN_AIN1, OUTPUT); pinMode(PIN_AIN2, OUTPUT);
  pinMode(PIN_PWMB, OUTPUT); pinMode(PIN_BIN1, OUTPUT); pinMode(PIN_BIN2, OUTPUT);
  pinMode(PIN_STBY, OUTPUT);
  pinMode(PIN_TRIG, OUTPUT); pinMode(PIN_ECHO, INPUT);
  motorsOff();

  Serial.begin(9600);        // HC-12 default baud rate
  gpsSerial.begin(9600);     // NEO-6M / NEO-M8N default baud rate
  Wire.begin();

  compass.init();
  // After running the library's calibration example, paste its values here, e.g.:
  // compass.setCalibrationOffsets(...);  compass.setCalibrationScales(...);

  inaOk = ina219.begin();
  if (!inaOk) Serial.println(F("INA219 not found: battery checks disabled"));

  Serial.println(F("BOAT READY. Send GO to start, STOP to stop."));
}

void loop() {
  readGps();
  readRadio();

  unsigned long now = millis();
  if (now - lastSonarMs >= 200) {         // the sonar blocks for up to 30 ms, so not too often
    lastSonarMs = now;
    sonarCm = readSonar();
  }
  if (now - lastFastMs >= 100) {          // 10 times a second
    lastFastMs = now;
    updateSensors();
    control();
  }
  if (now - lastTelemetryMs >= 2000) {    // status every 2 seconds
    lastTelemetryMs = now;
    sendTelemetry();
  }
}

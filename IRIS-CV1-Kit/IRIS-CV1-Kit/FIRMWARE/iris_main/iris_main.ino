// =====================================================================
//  IRIS-CV1 — main ESP32 firmware (ACEBOTT QD001 V2 chassis)
//
//  - Wi-Fi access point "IRIS-CV1" at 192.168.4.1 (the camera joins it too)
//  - Dashboard page on http://192.168.4.1/
//  - JSON WebSocket control on ws://192.168.4.1:81/  (see PROTOCOL.md)
//  - Mecanum drive through the shield's UART motor chip, 5-gear speed system
//  - Ultrasonic + 3 line sensors -> telemetry at 10 Hz
//  - LED, buzzer, camera tilt servo, on-board modes: track (line follow), avoid, follow
//
//  Settings: config.h.   Libraries: see SETUP.md.
//  Board: "ESP32 Dev Module", esp32 core 2.0.x.
// =====================================================================
#include <WiFi.h>
#include <WebServer.h>
#include <WebSocketsServer.h>   // "WebSockets" by Markus Sattler
#include <ArduinoJson.h>        // "ArduinoJson" by Benoit Blanchon, v7
#include <ESP32Servo.h>         // vendor zip (3.Library File/ESP32Servo.zip)
#include <Preferences.h>        // built in: remembers the tilt angle across power-off

#include "config.h"
#include "drive_math.h"
#include "dashboard_html.h"

WebServer http(HTTP_PORT);
WebSocketsServer ws(WS_PORT);
HardwareSerial& MotorSerial = Serial2;
Servo tiltServo;
Preferences prefs;

static const DriveParams DP = {GEAR_CEIL, MOTOR_MIN, MOTOR_MAX, WHEEL_DEADZONE};

// ---------------------------------------------------------------- state
// LANE and PARK are driven by the laptop autopilot (tools/autopilot.py) over the same
// drive messages as "auto"; the car only relays the autopilot's status to the dashboard.
enum Mode { MODE_MANUAL, MODE_AUTO, MODE_TRACK, MODE_AVOID, MODE_FOLLOW, MODE_LANE, MODE_PARK };
static const char* MODE_NAMES[] = {"manual", "auto", "track", "avoid", "follow", "lane", "park"};
#define MODE_COUNT 7
bool laptopMode(int m) { return m == MODE_AUTO || m == MODE_LANE || m == MODE_PARK; }
String pilotJson;          // last status sent by the laptop autopilot (relayed in telemetry)
uint32_t pilotMs = 0;
Mode mode = MODE_MANUAL;
int gear = DEFAULT_GEAR;

float cmdVx = 0, cmdVy = 0, cmdW = 0;   // last drive command (-1..1)
uint32_t lastCmdMs = 0;
int wheelTest = -1;                     // 0..3 while the wheel-test is spinning one wheel
float wheelTestVal = 0;

int motorNow[4] = {0, 0, 0, 0};         // last speeds sent to the chip (-100..100)
uint32_t lastMotorSendMs = 0;

float distCm = -1;                      // -1 = no echo (nothing within ~4 m)
uint32_t lastUltraMs = 0, lastLineMs = 0, lastTeleMs = 0;
int lineRaw[3] = {0, 0, 0};
bool lineBlack[3] = {false, false, false};
bool lifted = false;
bool ledOn = false;

#define MAX_WS_CLIENTS 8
bool clientOn[MAX_WS_CLIENTS] = {false};

// ------------------------------------------------------------- motors
// Motor chip packet (from vendor ACB_SmartCar_V2): [motor 1..4][dir 1|2][speed 0..100]\r\n
// Left motors (1,2): dir 1 = forward. Right motors (3,4) are mirrored: dir 2 = forward.
void sendMotorPacket(uint8_t motor, int speed) {
  if (MOTOR_INVERT[motor - 1]) speed = -speed;
  uint8_t dir = (motor <= 2) ? (speed > 0 ? 1 : 2) : (speed > 0 ? 2 : 1);
  int mag = abs(speed);
  if (mag > 100) mag = 100;
  if (mag == 40) mag = 41;   // vendor libs never send exactly 40 (they treat it as stop)
  uint8_t pkt[5] = {motor, dir, (uint8_t)mag, '\r', '\n'};
  MotorSerial.write(pkt, 5);
}

void applyMotors(const int m[4], bool force = false) {
  bool changed = false, moving = false;
  for (int i = 0; i < 4; i++) {
    if (m[i] != motorNow[i]) changed = true;
    if (m[i] != 0) moving = true;
  }
  uint32_t now = millis();
  if (changed || force || (moving && now - lastMotorSendMs > MOTOR_REFRESH_MS)) {
    for (int i = 0; i < 4; i++) {
      sendMotorPacket(i + 1, m[i]);
      motorNow[i] = m[i];
    }
    lastMotorSendMs = now;
  }
}

void stopMotors(bool force = false) {
  int z[4] = {0, 0, 0, 0};
  applyMotors(z, force);
}

int effectiveGear() {
  return mode == MODE_MANUAL ? gear : min(gear, AUTO_MAX_GEAR);
}

// ------------------------------------------------------------ self-braking
bool brakeOn = true;
int brakeCm = BRAKE_CM;
bool braking = false;          // forward motion currently blocked
int nearCount = 0;             // consecutive readings inside the brake distance (filters glitches)
uint32_t lastBrakeBeepMs = 0;

// parking needs to get close to the back line/wall, so self-braking is off in PARK
bool brakeApplies() { return brakeOn && (mode == MODE_MANUAL || mode == MODE_AUTO || mode == MODE_TRACK || mode == MODE_LANE); }

float brakeForward(float vy) {
  if (vy <= 0 || !brakeApplies()) return vy;
  if (braking) return 0;
  if (distCm > 0 && distCm < brakeCm * BRAKE_SLOW_ZONE) {          // ease off as it gets closer
    float k = (distCm - brakeCm) / (brakeCm * (BRAKE_SLOW_ZONE - 1));
    return vy * constrain(k, 0.0f, 1.0f);
  }
  return vy;
}

void driveVec(float vx, float vy, float w) {
  vy = brakeForward(vy);
  int m[4];
  dm_mix(vx, vy, w, effectiveGear(), DP, m);
  applyMotors(m);
}

// --------------------------------------------------------- camera tilt
// The servo eases toward tiltTarget at TILT_SPEED_DPS (no sudden current spikes),
// and the angle is saved to flash a moment after it stops moving, so the camera
// comes back where you left it after power-off.
float tiltNow = TILT_DEFAULT;
int tiltTarget = TILT_DEFAULT;
int tiltWritten = -1;
int laneTilt = -1;                      // saved "lane view" angle, -1 = none yet
int tiltSaved = -1;
uint32_t lastTiltStepMs = 0, tiltSettledMs = 0;

// calibration (saved in flash): servo angle when the camera is at its lowest / highest,
// and when it looks straight ahead. Lowest > highest is allowed (servo mounted the other way).
int calLow  = TILT_INVERT ? TILT_MAX : TILT_MIN;
int calHigh = TILT_INVERT ? TILT_MIN : TILT_MAX;
int calCenter = TILT_DEFAULT;
bool tiltUnlocked = false;     // setup mode: full 0..180 range, slower

int tiltLo() { return tiltUnlocked ? 0 : min(calLow, calHigh); }
int tiltHi() { return tiltUnlocked ? 180 : max(calLow, calHigh); }
int tiltUp() { return calHigh >= calLow ? 1 : -1; }      // servo direction that moves the camera UP
int clampTilt(int a) { return constrain(a, tiltLo(), tiltHi()); }
void setTiltTarget(int a) { tiltTarget = clampTilt(a); tiltSettledMs = 0; }
bool inCal(int a) { return a >= min(calLow, calHigh) && a <= max(calLow, calHigh); }

void saveCal() { prefs.putInt("cLo", calLow); prefs.putInt("cHi", calHigh); prefs.putInt("cCt", calCenter); }

void tiltStep(uint32_t now) {
  float dt = (now - lastTiltStepMs) / 1000.0f;
  lastTiltStepMs = now;
  if (dt > 0.1f) dt = 0.1f;
  float maxStep = (tiltUnlocked ? TILT_SETUP_DPS : TILT_SPEED_DPS) * dt;
  float diff = tiltTarget - tiltNow;
  if (fabsf(diff) <= maxStep) tiltNow = tiltTarget;
  else tiltNow += diff > 0 ? maxStep : -maxStep;
  int a = (int)lroundf(tiltNow);
  if (a != tiltWritten) { tiltServo.write(a); tiltWritten = a; }
  if (a == tiltTarget && a != tiltSaved) {            // settled: save after 1.5 s of no change
    if (!tiltSettledMs) tiltSettledMs = now;
    else if (now - tiltSettledMs > 1500) { prefs.putInt("tilt", a); tiltSaved = a; }
  }
}

// ------------------------------------------------------------ sensors
float readUltrasonic() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, ULTRA_TIMEOUT_US);
  return us == 0 ? -1.0f : us / 58.0f;
}

// distance for decisions: "no echo" means the way is clear
float effDist() { return distCm < 0 ? 999.0f : distCm; }

void readSensors(uint32_t now) {
  if (now - lastUltraMs >= ULTRA_PERIOD_MS) {
    lastUltraMs = now;
    distCm = readUltrasonic();
    nearCount = (distCm > 0 && distCm < brakeCm) ? nearCount + 1 : 0;
    bool was = braking;
    braking = brakeOn && nearCount >= 2;
    if (braking && !was && brakeApplies() && now - lastBrakeBeepMs > 1500) {   // short chirp when it brakes
      tone(BUZZER_PIN, 1568, 60); lastBrakeBeepMs = now;
    }
  }
  if (now - lastLineMs >= 20) {
    lastLineMs = now;
    lineRaw[0] = analogRead(LINE_L_PIN);
    lineRaw[1] = analogRead(LINE_C_PIN);
    lineRaw[2] = analogRead(LINE_R_PIN);
    for (int i = 0; i < 3; i++) lineBlack[i] = lineRaw[i] >= LINE_BLACK;
    lifted = lineRaw[0] >= LINE_OFFROAD && lineRaw[1] >= LINE_OFFROAD && lineRaw[2] >= LINE_OFFROAD;
  }
}

// ------------------------------------------------------ on-board modes
// All modes are non-blocking state machines so control messages keep flowing.
uint32_t trackLostSince = 0;
int trackLastTurn = 0;   // -1 = was turning left (CCW), 1 = right (CW)

void trackStep(uint32_t now) {
  if (lifted) { stopMotors(); return; }
  bool L = lineBlack[0], C = lineBlack[1], R = lineBlack[2];
  if (L || C || R) trackLostSince = 0;
  if (L && !C && !R)      { trackLastTurn = -1; driveVec(0, 0, -TRACK_TURN); }
  else if (R && !C && !L) { trackLastTurn = 1;  driveVec(0, 0, TRACK_TURN); }
  else if (L && C && !R)  { trackLastTurn = -1; driveVec(0, TRACK_FWD, -TRACK_NUDGE); }
  else if (R && C && !L)  { trackLastTurn = 1;  driveVec(0, TRACK_FWD, TRACK_NUDGE); }
  else if (C || (L && R)) { driveVec(0, TRACK_FWD, 0); }
  else {
    // no line under any sensor: search in the last turn direction, then give up
    if (!trackLostSince) trackLostSince = now;
    if (trackLastTurn != 0 && now - trackLostSince < TRACK_SEARCH_MS) driveVec(0, 0, TRACK_TURN * trackLastTurn);
    else stopMotors();
  }
}

// The ultrasonic is fixed to the chassis, so to "look" left/right the car turns:
// stop -> turn right ~45 deg, measure -> turn left past centre ~45 deg, measure ->
// keep the clearer side (or back up and turn round if both are blocked).
enum AvState { AV_FWD, AV_STOP, AV_LOOK_R, AV_LOOK_L, AV_FACE_R, AV_BACK, AV_TURN };
AvState av = AV_FWD;
uint32_t avT = 0;
float avRight = 0, avLeft = 0;

float freshDist() { float d = readUltrasonic(); return d < 0 ? 999.0f : d; }

void avoidStep(uint32_t now) {
  uint32_t t = now - avT;
  switch (av) {
    case AV_FWD:
      if (effDist() <= AVOID_CM) { stopMotors(); av = AV_STOP; avT = now; }
      else driveVec(0, AVOID_FWD, 0);
      break;
    case AV_STOP:
      stopMotors();
      if (t > 250) { av = AV_LOOK_R; avT = now; }
      break;
    case AV_LOOK_R:                                  // turn right, settle, measure
      if (t < AVOID_LOOK_MS) driveVec(0, 0, 1);
      else if (t < AVOID_LOOK_MS + 150) stopMotors();
      else { avRight = freshDist(); av = AV_LOOK_L; avT = now; }
      break;
    case AV_LOOK_L:                                  // turn back past centre to the left, measure
      if (t < 2 * AVOID_LOOK_MS) driveVec(0, 0, -1);
      else if (t < 2 * AVOID_LOOK_MS + 150) stopMotors();
      else {
        avLeft = freshDist();
        if (avRight < 10 && avLeft < 10) { av = AV_BACK; }       // boxed in
        else if (avLeft >= avRight)      { av = AV_FWD; }        // already facing the open left side
        else                             { av = AV_FACE_R; }     // right was clearer
        avT = now;
      }
      break;
    case AV_FACE_R:                                  // swing back round to the right side
      if (t < 2 * AVOID_LOOK_MS) driveVec(0, 0, 1);
      else { av = AV_FWD; avT = now; }
      break;
    case AV_BACK:
      driveVec(0, -AVOID_FWD, 0);
      if (t > 700) { av = AV_TURN; avT = now; }
      break;
    case AV_TURN:                                    // turn well round to the left
      driveVec(0, 0, -1);
      if (t > 2 * AVOID_TURN_MS) { av = AV_FWD; avT = now; }
      break;
  }
}

void followStep() {
  float d = effDist();
  if (d < FOLLOW_BACK_CM)       driveVec(0, -1, 0);
  else if (d <= FOLLOW_HOLD_CM) stopMotors();
  else if (d <= FOLLOW_SLOW_CM) driveVec(0, 0.5f, 0);
  else if (d <= FOLLOW_MAX_CM)  driveVec(0, 1, 0);
  else                          stopMotors();
}

void setMode(Mode m) {
  mode = m;
  cmdVx = cmdVy = cmdW = 0;
  wheelTest = -1;
  lastCmdMs = millis();
  av = AV_FWD;
  trackLostSince = 0;
  trackLastTurn = 0;
  stopMotors(true);
  Serial.printf("[mode] %s\n", MODE_NAMES[m]);
}

bool onboardMode() { return mode == MODE_TRACK || mode == MODE_AVOID || mode == MODE_FOLLOW; }

void controlStep(uint32_t now) {
  switch (mode) {
    case MODE_MANUAL:
    case MODE_AUTO:
    case MODE_LANE:
    case MODE_PARK:
      // dead-man: commands stopped arriving. Signed difference so a command stamped
      // slightly AFTER `now` (arrived during this loop pass) can never wrap around
      // to a huge unsigned value and wipe itself out.
      if ((int32_t)(now - lastCmdMs) > (int32_t)CMD_TIMEOUT_MS) {
        cmdVx = cmdVy = cmdW = 0;
        wheelTest = -1;
      }
      if (wheelTest >= 0) {
        int m[4] = {0, 0, 0, 0};
        float a = fabsf(wheelTestVal);
        if (a >= 0.05f) {
          int v = dm_throttleToMotor(a * GEAR_CEIL[effectiveGear()], DP);
          m[wheelTest] = wheelTestVal > 0 ? v : -v;
        }
        applyMotors(m);
      } else {
        driveVec(cmdVx, cmdVy, cmdW);
      }
      break;
    case MODE_TRACK:  trackStep(now); break;
    case MODE_AVOID:  avoidStep(now); break;
    case MODE_FOLLOW: followStep(); break;
  }
}

// ------------------------------------------------------------ network
void sendJson(int num, JsonDocument& doc) {   // num < 0 -> broadcast
  String s;
  serializeJson(doc, s);
  if (num < 0) ws.broadcastTXT(s);
  else ws.sendTXT((uint8_t)num, s);
}

void sendHello(uint8_t num) {
  JsonDocument d;
  d["t"] = "hello";
  d["fw"] = FW_VERSION;
  d["camIp"] = CAM_IP;
  JsonArray g = d["gears"].to<JsonArray>();
  for (int i = 1; i <= 5; i++) g.add(GEAR_CEIL[i]);
  d["autoMaxGear"] = AUTO_MAX_GEAR;
  d["timeoutMs"] = CMD_TIMEOUT_MS;
  JsonObject tl = d["tilt"].to<JsonObject>();
  tl["min"] = tiltLo(); tl["max"] = tiltHi(); tl["center"] = calCenter; tl["up"] = tiltUp();
  tl["low"] = calLow; tl["high"] = calHigh; tl["unlocked"] = tiltUnlocked;
  JsonObject bk = d["brake"].to<JsonObject>();
  bk["on"] = brakeOn; bk["cm"] = brakeCm;
  sendJson(num, d);
}

void sendTelemetry() {
  JsonDocument d;
  d["t"] = "tele";
  if (distCm < 0) d["dist"] = nullptr; else d["dist"] = roundf(distCm * 10) / 10;
  JsonArray l = d["line"].to<JsonArray>();
  JsonArray lr = d["lineRaw"].to<JsonArray>();
  for (int i = 0; i < 3; i++) { l.add(lineBlack[i] ? 1 : 0); lr.add(lineRaw[i]); }
  d["lifted"] = lifted;
  d["gear"] = gear;
  d["effGear"] = effectiveGear();
  d["mode"] = MODE_NAMES[mode];
  JsonArray m = d["motors"].to<JsonArray>();
  for (int i = 0; i < 4; i++) m.add(motorNow[i]);
  d["led"] = ledOn;
  d["tilt"] = (int)lroundf(tiltNow);
  d["tiltTarget"] = tiltTarget;
  if (laneTilt < 0) d["laneTilt"] = nullptr; else d["laneTilt"] = laneTilt;
  JsonObject tc = d["tiltCal"].to<JsonObject>();
  tc["min"] = tiltLo(); tc["max"] = tiltHi(); tc["center"] = calCenter; tc["up"] = tiltUp();
  tc["low"] = calLow; tc["high"] = calHigh; tc["unlocked"] = tiltUnlocked;
  if (pilotMs && millis() - pilotMs < 1500) d["pilot"] = serialized(pilotJson); else d["pilot"] = nullptr;
  d["brk"] = braking; d["brkOn"] = brakeOn; d["brkCm"] = brakeCm;
  d["sta"] = WiFi.softAPgetStationNum();
  d["up"] = millis();
  sendJson(-1, d);
}

void sendError(uint8_t num, const char* msg) {
  JsonDocument d;
  d["t"] = "err";
  d["msg"] = msg;
  sendJson(num, d);
}

bool parseMode(const char* s, Mode& out) {
  for (int i = 0; i < MODE_COUNT; i++) if (!strcmp(s, MODE_NAMES[i])) { out = (Mode)i; return true; }
  return false;
}

void setLed(bool on) {
  ledOn = on;
  digitalWrite(LED_L_PIN, on ? HIGH : LOW);
  digitalWrite(LED_R_PIN, on ? HIGH : LOW);
}

void handleMessage(uint8_t num, uint8_t* payload, size_t len) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, len)) { sendError(num, "bad json"); return; }
  const char* t = doc["t"] | "";

  if (!strcmp(t, "drive")) {
    if (onboardMode()) return;                 // the on-board mode owns the wheels
    cmdVx = doc["vx"] | 0.0f;
    cmdVy = doc["vy"] | 0.0f;
    cmdW  = doc["w"]  | 0.0f;
    wheelTest = -1;
    lastCmdMs = millis();
  } else if (!strcmp(t, "stop")) {
    if (mode != MODE_MANUAL) setMode(MODE_MANUAL);     // STOP always ends self-driving (laptop stops too)
    cmdVx = cmdVy = cmdW = 0;
    wheelTest = -1;
    lastCmdMs = millis();
    stopMotors(true);
  } else if (!strcmp(t, "gear")) {
    int g = doc["g"] | gear;
    gear = constrain(g, 1, 5);
  } else if (!strcmp(t, "mode")) {
    Mode m;
    if (parseMode(doc["m"] | "", m)) setMode(m); else sendError(num, "unknown mode");
  } else if (!strcmp(t, "led")) {
    setLed(doc["on"].is<bool>() ? doc["on"].as<bool>() : !ledOn);
  } else if (!strcmp(t, "buzz")) {
    int hz = constrain((int)(doc["hz"] | 1000), 100, 5000);
    int ms = constrain((int)(doc["ms"] | 150), 10, 2000);
    tone(BUZZER_PIN, hz, ms);
  } else if (!strcmp(t, "wheel")) {
    int m = doc["m"] | 0;
    if (m < 1 || m > 4) { sendError(num, "wheel m must be 1..4"); return; }
    if (mode != MODE_MANUAL) setMode(MODE_MANUAL);
    wheelTest = m - 1;
    wheelTestVal = constrain((float)(doc["v"] | 0.0f), -1.0f, 1.0f);
    lastCmdMs = millis();
  } else if (!strcmp(t, "tilt") || !strcmp(t, "servo")) {
    // {"t":"tilt","a":75}  absolute servo angle (clamped to TILT_MIN..TILT_MAX)
    // {"t":"tilt","d":5}   relative, + = camera UP (TILT_INVERT handles servo direction)
    // {"t":"tilt","preset":"center"|"lane"}   {"t":"tilt","save":"lane"}
    // calibration: {"t":"tilt","unlock":true|false}  {"t":"tilt","set":"center"|"low"|"high"}
    //              {"t":"tilt","resetCal":true}
    const char* preset = doc["preset"] | "";
    const char* save = doc["save"] | "";
    const char* setp = doc["set"] | "";
    if (doc["unlock"].is<bool>()) {
      tiltUnlocked = doc["unlock"].as<bool>();
      if (!tiltUnlocked) setTiltTarget(tiltTarget);       // back inside the calibrated range
    } else if (doc["resetCal"].is<bool>()) {
      calLow = TILT_INVERT ? TILT_MAX : TILT_MIN; calHigh = TILT_INVERT ? TILT_MIN : TILT_MAX; calCenter = TILT_DEFAULT;
      saveCal(); setTiltTarget(tiltTarget);
    } else if (!strcmp(setp, "low") || !strcmp(setp, "high")) {
      int a = tiltTarget, other = !strcmp(setp, "low") ? calHigh : calLow;
      if (abs(a - other) < TILT_MIN_SPAN) { sendError(num, "lowest and highest are too close together"); return; }
      if (!strcmp(setp, "low")) calLow = a; else calHigh = a;
      if (!inCal(calCenter)) calCenter = (calLow + calHigh) / 2;   // keep straight-ahead inside the range
      if (laneTilt >= 0 && !inCal(laneTilt)) { laneTilt = -1; prefs.putInt("lane", -1); }
      saveCal();
    } else if (!strcmp(setp, "center")) {
      if (!inCal(tiltTarget)) { sendError(num, "straight-ahead must be between lowest and highest"); return; }
      calCenter = tiltTarget; saveCal();
    } else if (!strcmp(save, "lane")) {
      laneTilt = clampTilt(tiltTarget);
      prefs.putInt("lane", laneTilt);
    } else if (!strcmp(preset, "center")) {
      setTiltTarget(calCenter);
    } else if (!strcmp(preset, "lane")) {
      if (laneTilt < 0) sendError(num, "no lane view saved yet"); else setTiltTarget(laneTilt);
    } else if (doc["d"].is<int>() || doc["d"].is<float>()) {
      int d = doc["d"].as<int>();
      setTiltTarget(tiltTarget + d * tiltUp());
    } else if (doc["a"].is<int>() || doc["a"].is<float>()) {
      setTiltTarget(doc["a"].as<int>());
    } else {
      sendError(num, "tilt needs a, d, preset or save");
    }
  } else if (!strcmp(t, "pilot")) {
    // status from the laptop autopilot, e.g. {"t":"pilot","state":"tracking","lines":2,"off":-0.12}
    doc.remove("t");
    pilotJson = ""; serializeJson(doc, pilotJson);
    pilotMs = millis();
  } else if (!strcmp(t, "brake")) {
    // {"t":"brake","on":true|false,"cm":20}
    if (doc["on"].is<bool>()) { brakeOn = doc["on"].as<bool>(); prefs.putBool("brkOn", brakeOn); }
    if (doc["cm"].is<int>() || doc["cm"].is<float>()) { brakeCm = constrain(doc["cm"].as<int>(), 5, 100); prefs.putInt("brk", brakeCm); }
    if (!brakeOn) { braking = false; nearCount = 0; }
  } else if (!strcmp(t, "ping")) {
    JsonDocument r;
    r["t"] = "pong";
    r["id"] = doc["id"];
    sendJson(num, r);
  } else {
    sendError(num, "unknown t");
  }
}

int clientCount() {
  int n = 0;
  for (int i = 0; i < MAX_WS_CLIENTS; i++) n += clientOn[i];
  return n;
}

void onWsEvent(uint8_t num, WStype_t type, uint8_t* payload, size_t len) {
  switch (type) {
    case WStype_CONNECTED:
      if (num < MAX_WS_CLIENTS) clientOn[num] = true;
      Serial.printf("[ws] client %u connected (%d total)\n", num, clientCount());
      sendHello(num);
      break;
    case WStype_DISCONNECTED:
      if (num < MAX_WS_CLIENTS) clientOn[num] = false;
      Serial.printf("[ws] client %u left (%d total)\n", num, clientCount());
      if (clientCount() == 0) setMode(MODE_MANUAL);   // nobody watching -> stop everything
      break;
    case WStype_TEXT:
      handleMessage(num, payload, len);
      break;
    default:
      break;
  }
}

void onWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED) {
    Serial.printf("[wifi] device got IP %s\n", IPAddress(info.wifi_ap_staipassigned.ip.addr).toString().c_str());
  } else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
    Serial.println("[wifi] a device left the hotspot");
  }
}

// --------------------------------------------------------------- main
void setup() {
  Serial.begin(115200);
  MotorSerial.begin(MOTOR_BAUD, SERIAL_8N1, MOTOR_RX_PIN, MOTOR_TX_PIN);
  delay(200);
  stopMotors(true);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LINE_L_PIN, INPUT);
  pinMode(LINE_C_PIN, INPUT);
  pinMode(LINE_R_PIN, INPUT);
  pinMode(LED_L_PIN, OUTPUT);
  pinMode(LED_R_PIN, OUTPUT);
  setLed(false);

  prefs.begin("iris", false);
  calLow = prefs.getInt("cLo", calLow);
  calHigh = prefs.getInt("cHi", calHigh);
  calCenter = prefs.getInt("cCt", calCenter);
  brakeOn = prefs.getBool("brkOn", true);
  brakeCm = prefs.getInt("brk", BRAKE_CM);
  int lastTilt = prefs.getInt("tilt", calCenter);
  tiltNow = inCal(lastTilt) ? lastTilt : calCenter;       // never start outside the calibrated range
  tiltTarget = tiltSaved = (int)tiltNow;
  laneTilt = prefs.getInt("lane", -1);
  if (laneTilt >= 0 && !inCal(laneTilt)) laneTilt = -1;
  ESP32PWM::allocateTimer(1);           // same timer choice as the vendor firmware
  tiltServo.attach(TILT_PIN);
  tiltServo.write(tiltTarget);           // start where it was left
  tiltWritten = tiltTarget;
  lastTiltStepMs = millis();

  WiFi.mode(WIFI_AP);
  WiFi.onEvent(onWifiEvent);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP(AP_SSID, AP_PASS, AP_CHANNEL, 0, AP_MAX_CLIENTS);
  WiFi.setTxPower(WIFI_POWER_19_5dBm);
  WiFi.setSleep(false);

  http.on("/", []() { http.send_P(200, "text/html", DASHBOARD_HTML); });
  http.on("/status", []() {
    String s = String("{\"fw\":\"") + FW_VERSION + "\",\"camIp\":\"" + CAM_IP + "\",\"mode\":\"" +
               MODE_NAMES[mode] + "\",\"gear\":" + gear + ",\"sta\":" + WiFi.softAPgetStationNum() + "}";
    http.send(200, "application/json", s);
  });
  http.onNotFound([]() { http.send(404, "text/plain", "not found"); });
  http.begin();

  ws.begin();
  ws.onEvent(onWsEvent);

  Serial.printf("\n%s ready. Join Wi-Fi \"%s\" and open http://%s/\n", FW_VERSION, AP_SSID,
                WiFi.softAPIP().toString().c_str());
  Serial.printf("Control: ws://%s:%d/   Camera expected at http://%s:81/stream\n",
                WiFi.softAPIP().toString().c_str(), WS_PORT, CAM_IP);

  tone(BUZZER_PIN, 1047, 80);           // two short beeps = ready
  delay(150);
  tone(BUZZER_PIN, 1319, 80);
}

void loop() {
  http.handleClient();
  ws.loop();
  uint32_t now = millis();   // read AFTER network handling, so it's never older than lastCmdMs
  readSensors(now);
  controlStep(now);
  tiltStep(now);
  if (now - lastTeleMs >= TELEMETRY_MS) {
    lastTeleMs = now;
    if (clientCount() > 0) sendTelemetry();
  }
}

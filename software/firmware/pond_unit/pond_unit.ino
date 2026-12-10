// =============================================================================
//  POND UNIT  -  the brain, in the floating box at the pond
//
//  Every 2 seconds:
//    read sensors (cleaned: median + range checks)  ->  danger score (0-10)
//    -> predict the score 1 hour ahead  ->  decide level (with hold time)
//    -> run pumps (auto / manual / pre-aeration)  ->  check pumps push water
//    -> check user thresholds  ->  LCD + LoRa packet to the house + USB JSON
//  It never needs the house unit, WiFi or internet to protect the fish.
//
//  Libraries (Arduino IDE > Library Manager):
//    LoRa (Sandeep Mistry), OneWire, DallasTemperature, Adafruit BME280 Library
//    (+ Adafruit Unified Sensor), RTClib (Adafruit), LiquidCrystal I2C (Frank de Brabander)
//  Board: esp32 by Espressif > "ESP32 Dev Module". Serial Monitor 115200.
//
//  USB commands (Serial Monitor, newline): same words as the radio commands
//    MODE,0 | MODE,1 | MODE,2 | DEMO | FAIL | TEST | RESET | AUTO
//    P1,ON,30 | P1,OFF,30 | P2,ON,15 | CLOUDY,1 | CLOUDY,0 | CLOUDY,A
//    LIM,waterMax,31 | HOUR,2   (HOUR jumps the demo clock) | TESTSMS | TESTCALL
//
//  Farmer SMS commands (from FARMER_PHONE / HELPER_PHONE): STATUS, OK, P1 ON, P1 OFF, P2 ON, AUTO, HELP
//  A missed call from the farmer's phone = "I'm awake" (stops the calls) + a STATUS SMS back.
// =============================================================================
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <LoRa.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Adafruit_BME280.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <Preferences.h>
#include "config.h"
#include "danger_score.h"
#include "predictor.h"
#include "gsm.h"

// ---------------- Hardware ----------------
OneWire           oneWire(PIN_ONEWIRE);
DallasTemperature probes(&oneWire);
Adafruit_BME280   bme;
RTC_DS1307        rtc;
LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
Preferences       prefs;
GsmModem          gsm;
bool bmeOk = false, rtcOk = false, loraOk = false;

// ---------------- Fault bits (sent to the house / app) ----------------
enum FaultBits : uint16_t {
  F_TOP = 1, F_BOT = 2, F_BME = 4, F_PH = 8, F_LEVEL = 16, F_RTC = 32, F_LORA = 64,
};
// ---------------- Flag bits ----------------
enum FlagBits : uint16_t {
  FL_PREAER = 1, FL_ACK = 2, FL_TEST = 4, FL_WEATHER = 8, FL_MANUAL = 16,
  FL_CLOUDY = 32, FL_FAKEFAIL = 64, FL_BOOTSAFE = 128,
};
// ---------------- Threshold bits ----------------
enum LimitBits : uint8_t { L_WATER_HI = 1, L_WATER_LO = 2, L_PH_LO = 4, L_PH_HI = 8, L_AIR_HI = 16 };

// ---------------- Readings of one cycle ----------------
struct Readings {
  float tTop = NAN, tBot = NAN; bool topOk = false, botOk = false;
  float air = NAN, hum = NAN, pres = NAN;
  int   lightPct = 0;
  float ph = NAN; bool phOk = false;
  bool  lowLevel = false;
  int   flowPulses = 0; float flowLpm = 0;
} rd;

// ---------------- State ----------------
uint8_t  mode = DEFAULT_MODE;
int      demoMinute = DEMO_START_MINUTE;
uint32_t demoTotalMin = 0;
int      cloudyForce = -1;            // -1 auto, 0 no, 1 yes
bool     cloudyAuto = false;          // learnt from yesterday's/today's light
uint32_t lightSum = 0, lightN = 0;
float    phEvening = NAN;
bool     weatherTurning = false;      // pressure falling fast
bool     fakePumpFail = false;
uint16_t faults = 0;

Level    level = LVL_GREEN;
float    lastLevelChangeMin = -1000;
ScoreResult sc = {0, 0};
ScoreResult pred = {0, 0};
bool     preAerate = false; float preAerateSinceMin = -1000;

bool     pump1 = false, pump2 = false; uint32_t pump1OnSince = 0;
int      noFlowCount = 0; bool pumpFailed = false;
int      manualP1 = -1, manualP2 = -1; float manualUntilMin = 0;
bool     alarmActive = false, farmerAck = false;
uint32_t testAlarmUntil = 0;
int      bootSafeCycles = 0;

uint32_t seq = 0;
uint32_t lastCmdId = 0;

// SMS / call alert manager
uint32_t lastRedSmsMs = 0, lastFailSmsMs = 0, lastPredSmsMs = 0; bool redSmsEver = false, failSmsEver = false, predSmsEver = false;
uint32_t callDueMs = 0; int callsMade = 0;
// night statistics for the 7 am SMS report
struct NightStats { int maxScore = 0; float redMin = 0, pumpMin = 0; int fails = 0, alarms = 0; } nstat;
int      prevMinute = -1;
float    lastSampleMin = -1;

// thresholds (saved in flash)
struct Limits { float waterMax, waterMin, phMin, phMax, airMax; } lim;
uint8_t  limitBits = 0;

// trends for the predictor (one sample per minute; per cycle in demo modes)
Trend<30> trendTop, trendBot, trendPh;
Trend<19> pressHist;                    // one sample per 10 min -> 3 hours
float     lastPressSampleMin = -1000;
float     lastPhRaw = -1; float phSameSinceMin = 0;

volatile uint32_t flowCount = 0;
void IRAM_ATTR onFlowPulse() { flowCount++; }

// =============================================================================
//  Helpers
// =============================================================================
void event(const String& msg) {               // important things -> USB (JSON)
  Serial.print("{\"event\":\""); Serial.print(msg); Serial.println("\"}");
}

int minuteOfDay() {
  if (mode != 0) return demoMinute;
  if (rtcOk) { DateTime n = rtc.now(); return n.hour() * 60 + n.minute(); }
  return (int)((millis() / 60000UL + 18 * 60) % 1440);   // no RTC: pretend boot = 6 pm
}
float totalMinutes() { return mode != 0 ? (float)demoTotalMin : millis() / 60000.0f; }
float minutesPerSample() { return mode != 0 ? DEMO_STEP_MIN : 1.0f; }

String hhmm(int m) { char b[6]; snprintf(b, sizeof(b), "%02d:%02d", (m / 60) % 24, m % 60); return String(b); }

int medianAnalog(int pin) {                   // 5 reads, take the middle one
  int v[5];
  for (int i = 0; i < 5; i++) { v[i] = analogRead(pin); delayMicroseconds(200); }
  for (int i = 1; i < 5; i++) { int k = v[i], j = i - 1; while (j >= 0 && v[j] > k) { v[j + 1] = v[j]; j--; } v[j + 1] = k; }
  return v[2];
}

void setPumps(bool p1, bool p2) {
  if (p1 && !pump1) pump1OnSince = millis();
  pump1 = p1; pump2 = p2;
  digitalWrite(PIN_RELAY1, p1 ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY2, p2 ? RELAY_ON : RELAY_OFF);
}

void loadSettings() {
  prefs.begin("pond", false);
  lim.waterMax = prefs.getFloat("wMax", DEF_WATER_MAX);
  lim.waterMin = prefs.getFloat("wMin", DEF_WATER_MIN);
  lim.phMin    = prefs.getFloat("phMin", DEF_PH_MIN);
  lim.phMax    = prefs.getFloat("phMax", DEF_PH_MAX);
  lim.airMax   = prefs.getFloat("aMax", DEF_AIR_MAX);
  lightSum     = prefs.getUInt("lSum", 0);
  lightN       = prefs.getUInt("lN", 0);
  cloudyAuto   = prefs.getBool("cloudy", false);
  phEvening    = prefs.getFloat("phEve", NAN);
}

void saveSettings() {          // called every 10 minutes (live) - small, flash-friendly
  prefs.putFloat("wMax", lim.waterMax); prefs.putFloat("wMin", lim.waterMin);
  prefs.putFloat("phMin", lim.phMin);   prefs.putFloat("phMax", lim.phMax);
  prefs.putFloat("aMax", lim.airMax);
  prefs.putUInt("lSum", lightSum); prefs.putUInt("lN", lightN);
  prefs.putBool("cloudy", cloudyAuto); prefs.putFloat("phEve", phEvening);
}

// =============================================================================
//  Scripted hot, cloudy night (mode 2) - the same story every demo:
//  6pm GREEN -> evening YELLOW -> ~1am prediction says RED -> 2am RED -> sunrise GREEN
// =============================================================================
void scriptedValues(int m) {
  int t = (m - 18 * 60 + 1440) % 1440;           // minutes since 6 pm
  bool night = t < 720;                          // 6 pm .. 6 am
  if (t < 40)     rd.lightPct = 60 - t * 55 / 40;
  else if (night) rd.lightPct = 3;
  else            rd.lightPct = min(80, 3 + (t - 720) * 2);
  float f = night ? t / 720.0f : 1.0f;
  rd.tTop = night ? 32.0f - 2.3f * f : 29.5f;
  rd.tBot = night ? rd.tTop - (1.0f + 1.8f * f) : rd.tTop - 0.8f;
  rd.topOk = rd.botOk = true;
  rd.air = night ? 29.0f - 4.0f * f : 27.0f; rd.hum = 80;
  rd.pres = night ? 1009.0f - 3.0f * f : 1006.0f;
  rd.ph = night ? 8.3f - 0.8f * f : 8.1f; rd.phOk = true;
  rd.lowLevel = false;
  if (!night) phEvening = NAN;
}

// =============================================================================
//  Read + clean sensors. A missing sensor is flagged, never crashes the loop.
// =============================================================================
void readSensors(int m) {
  noInterrupts(); uint32_t pulses = flowCount; flowCount = 0; interrupts();
  rd.flowPulses = pulses;
  rd.flowLpm = (pulses / (READ_EVERY_MS / 1000.0f)) / FLOW_PULSES_PER_LPM;
  faults = 0;

  if (mode == 2) {
    scriptedValues(m);
  } else {
    // Water temperature: index 0 = top, 1 = bottom (swap the probes if wrong)
    probes.requestTemperatures();
    float a = probes.getTempCByIndex(0), b = probes.getTempCByIndex(1);
    rd.topOk = (a > -20 && a < 60 && a != 85.0f); rd.tTop = rd.topOk ? a : NAN;
    rd.botOk = (b > -20 && b < 60 && b != 85.0f); rd.tBot = rd.botOk ? b : NAN;

    if (bmeOk) {
      rd.air = bme.readTemperature(); rd.hum = bme.readHumidity(); rd.pres = bme.readPressure() / 100.0f;
      if (isnan(rd.air) || rd.pres < 800 || rd.pres > 1100) { bmeOk = false; }
    }

    int raw = medianAnalog(PIN_LDR);
    int pct = raw * 100 / 4095; if (LDR_INVERT) pct = 100 - pct;
    rd.lightPct = pct;

    rd.phOk = false;
    if (PH_SENSOR_FITTED) {
      int praw = medianAnalog(PIN_PH);
      float v = praw * 3.3f / 4095.0f;
      rd.ph = 7.0f + (v - PH_V_AT_7) * PH_PER_VOLT;
      // stuck check: an analog sensor that reads EXACTLY the same for 30 min is unplugged
      if (praw != lastPhRaw) { lastPhRaw = praw; phSameSinceMin = totalMinutes(); }
      bool stuck = totalMinutes() - phSameSinceMin > 30;
      rd.phOk = rd.ph > 3 && rd.ph < 11 && praw > 10 && praw < 4085 && !stuck;
      if (!rd.phOk) rd.ph = NAN;
    }
    if (LEVEL_SENSOR_FITTED) rd.lowLevel = medianAnalog(PIN_LEVEL) < LEVEL_LOW_RAW;
  }
  if (!FLOW_SENSOR_FITTED) {                  // no flow sensor -> assume OK when pump runs
    rd.flowPulses = pump1 ? 20 : 0; rd.flowLpm = pump1 ? 1.5f : 0;
  }
  if (fakePumpFail) { rd.flowPulses = 0; rd.flowLpm = 0; }

  if (!rd.topOk) faults |= F_TOP;
  if (!rd.botOk) faults |= F_BOT;
  if (mode != 2 && !bmeOk) faults |= F_BME;
  if (PH_SENSOR_FITTED && !rd.phOk) faults |= F_PH;
  if (mode == 0 && !rtcOk) faults |= F_RTC;
  if (!loraOk) faults |= F_LORA;
}

// Cloudy-day learning: average light 6 am - 6 pm, decided at 6 pm
void updateCloudy(int m) {
  if (m >= 6 * 60 && m < 18 * 60) { lightSum += rd.lightPct; lightN++; }
  if (prevMinute >= 0 && prevMinute < 18 * 60 && m >= 18 * 60 && lightN > 10) {
    cloudyAuto = (lightSum / lightN) < CLOUDY_AVG_LIGHT_PCT;
    event(String("Day light average ") + (lightSum / lightN) + "% -> " + (cloudyAuto ? "CLOUDY day" : "sunny day"));
    lightSum = 0; lightN = 0;
  }
}

// pH reference: remember 6:00-6:30 pm value; forget it at noon
void updatePhRef(int m) {
  if (rd.phOk && m >= 18 * 60 && m < 18 * 60 + 30) phEvening = rd.ph;
  if (m >= 12 * 60 && m < 12 * 60 + 10) phEvening = NAN;
}

// Offline weather: pressure falling > 2 hPa in 3 hours = weather turning (cloud/rain)
void updatePressure() {
  if (isnan(rd.pres)) return;
  float now = totalMinutes();
  if (now - lastPressSampleMin >= 10) { pressHist.add(rd.pres); lastPressSampleMin = now; }
  bool was = weatherTurning;
  if (pressHist.count >= 19) {
    int oldest = (pressHist.head - pressHist.count + 19) % 19;
    weatherTurning = (pressHist.v[oldest] - rd.pres) > PRESSURE_DROP_HPA;
  } else {
    weatherTurning = false;
  }
  if (weatherTurning && !was) event("Air pressure falling fast - weather turning");
}

// One trend sample per minute (per cycle in demo modes)
void updateTrends() {
  float now = totalMinutes();
  if (now - lastSampleMin < 1.0f) return;
  lastSampleMin = now;
  trendTop.add(rd.topOk ? rd.tTop : NAN);
  trendBot.add(rd.botOk ? rd.tBot : NAN);
  trendPh.add(rd.phOk ? rd.ph : NAN);
}

// Thresholds with a dead-band (no spam when a value sits on the edge)
void checkLimits() {
  uint8_t old = limitBits;
  auto hi = [&](bool ok, float v, float mx, float band, uint8_t bit) {
    if (!ok) { limitBits &= ~bit; return; }
    if (v > mx) limitBits |= bit; else if (v < mx - band) limitBits &= ~bit;
  };
  auto lo = [&](bool ok, float v, float mn, float band, uint8_t bit) {
    if (!ok) { limitBits &= ~bit; return; }
    if (v < mn) limitBits |= bit; else if (v > mn + band) limitBits &= ~bit;
  };
  float w = rd.topOk ? rd.tTop : rd.tBot; bool wOk = rd.topOk || rd.botOk;
  hi(wOk, w, lim.waterMax, 0.3f, L_WATER_HI);
  lo(wOk, w, lim.waterMin, 0.3f, L_WATER_LO);
  lo(rd.phOk, rd.ph, lim.phMin, 0.1f, L_PH_LO);
  hi(rd.phOk, rd.ph, lim.phMax, 0.1f, L_PH_HI);
  hi(!isnan(rd.air), rd.air, lim.airMax, 0.5f, L_AIR_HI);
  if (limitBits & ~old) event("Threshold crossed (limit bits " + String(limitBits) + ")");
}

// =============================================================================
//  SMS + calls
// =============================================================================
bool phoneSet() { return GSM_ENABLED && String(FARMER_PHONE).indexOf('X') < 0 && strlen(FARMER_PHONE) >= 10; }
bool knownNumber(const String& n) {
  return GsmModem::sameNumber(n, FARMER_PHONE) || (strlen(HELPER_PHONE) && GsmModem::sameNumber(n, HELPER_PHONE));
}
bool sendAlertSms(const String& text) {
  if (!phoneSet()) { event("(no phone number set) SMS would be: " + text); return true; }
  bool ok = gsm.sms(FARMER_PHONE, text);
  if (ok && strlen(HELPER_PHONE)) gsm.sms(HELPER_PHONE, text);
  return ok;
}
String reasonText(uint16_t r) {
  String t;
  auto add = [&](uint16_t bit, const char* w) { if (r & bit) { if (t.length()) t += ", "; t += w; } };
  add(R_DARK, "dark"); add(R_PREDAWN, "2-6am"); add(R_HOT, "water >30C"); add(R_WARM, "warm water"); add(R_CLOUDY, "cloudy day");
  add(R_LAYERS, "layers"); add(R_LOWLVL, "low water"); add(R_PHFALL, "pH falling"); add(R_FAULT, "sensor fault");
  return t.length() ? "Why: " + t : String("");
}
String statusText() {
  const char* lv = pumpFailed ? "AERATOR FAILED" : level == LVL_RED ? "DANGER" : level == LVL_YELLOW ? "CAUTION" : "SAFE";
  String w = rd.topOk ? String(rd.tTop, 1) + "C" : String("--");
  return "Pond " + hhmm(minuteOfDay()) + ": " + lv + " " + String(sc.score) + "/10, next hour " + String(pred.score) + "/10. Water " + w +
         ", light " + String(rd.lightPct) + "%. Pumps " + (pump1 ? "1" : "-") + (pump2 ? "2" : "-") +
         ((manualP1 >= 0 || manualP2 >= 0) ? " (manual)" : " (auto)") + ".";
}
void callTick() {                       // phone calls while the alarm is not acknowledged
  if (!alarmActive || farmerAck || !phoneSet() || callsMade >= CALL_MAX) return;
  if (millis() < callDueMs || gsm.busy()) return;
  if (gsm.call(FARMER_PHONE, CALL_RING_SEC * 1000UL)) { callsMade++; callDueMs = millis() + CALL_REPEAT_MIN * 60000UL; }
}
void runCommand(String verb, String a, String b);
void onSms(const String& from, const String& body) {
  if (!knownNumber(from)) { event("SMS from unknown number ignored"); return; }
  String t = body; t.trim(); t.toUpperCase(); t.replace("  ", " ");
  event("SMS command: " + t);
  String reply;
  if (t == "OK" || t == "STOP" || t == "ACK") { runCommand("ACK", "", ""); reply = "Thanks - alarm acknowledged, no more calls. " + statusText(); }
  else if (t == "STATUS" || t == "S") reply = statusText();
  else if (t == "P1 ON" || t == "PUMP ON" || t == "PUMP1 ON") { runCommand("P1", "ON", "60"); reply = "Pump 1 ON for 60 min, then back to auto. " + statusText(); }
  else if (t == "P1 OFF" || t == "PUMP OFF" || t == "PUMP1 OFF") { runCommand("P1", "OFF", "30"); reply = "Pump 1 OFF for 30 min, then back to auto. " + statusText(); }
  else if (t == "P2 ON" || t == "PUMP2 ON") { runCommand("P2", "ON", "60"); reply = "Pump 2 ON for 60 min. " + statusText(); }
  else if (t == "P2 OFF" || t == "PUMP2 OFF") { runCommand("P2", "OFF", "30"); reply = "Pump 2 OFF for 30 min. " + statusText(); }
  else if (t == "AUTO") { runCommand("AUTO", "", ""); reply = "Pumps back to AUTO. " + statusText(); }
  else reply = "Commands: STATUS, OK, P1 ON, P1 OFF, P2 ON, P2 OFF, AUTO";
  gsm.sms(from, reply);
}
void onIncomingCall(const String& from) {        // missed call from the farmer = "I'm awake"
  if (!knownNumber(from)) { event("Call from unknown number ignored"); return; }
  event("Missed call from farmer - acknowledged");
  runCommand("ACK", "", "");
  gsm.sms(from, statusText());
}
void onAnswered(const String&) { if (!farmerAck) { farmerAck = true; event("Farmer answered the call - acknowledged"); } }
void onGsmNote(const String& msg) { event(msg); }

void nightReportTick(int m) {           // 6 pm: start counting. 7 am: SMS the report.
  if (prevMinute < 0) return;
  if (prevMinute < 18 * 60 && m >= 18 * 60) nstat = NightStats();
  if (prevMinute < 7 * 60 && m >= 7 * 60 && SMS_NIGHT_REPORT) {
    char b[160];
    snprintf(b, sizeof(b), "Night report: highest danger %d/10, %d min in RED, pumps ran %d min, %d pump failure(s), %d alarm(s). Now: %s",
             nstat.maxScore, (int)nstat.redMin, (int)nstat.pumpMin, nstat.fails, nstat.alarms, level == LVL_GREEN ? "pond safe." : "still watch the pond.");
    sendAlertSms(b);
    event(b);
  }
}

// =============================================================================
//  Decide: score -> prediction -> level -> pumps -> pump check -> alarm
// =============================================================================
void decide(int m) {
  bool cloudy = (cloudyForce >= 0) ? (bool)cloudyForce : (mode == 2 ? true : (cloudyAuto || weatherTurning));

  ScoreInputs in;
  in.dark = rd.lightPct < DARK_LIGHT_PCT;
  in.minuteOfDay = m;
  in.topOk = rd.topOk;    in.waterTop = rd.tTop;
  in.bottomOk = rd.botOk; in.waterBottom = rd.tBot;
  in.cloudyDay = cloudy;
  in.lowLevel = rd.lowLevel;
  in.phFalling = rd.phOk && !isnan(phEvening) && (rd.ph < phEvening - PH_DROP_ALERT);
  in.faultAtNight = (!rd.topOk && !rd.botOk) && isNight(m);    // no water temp at all at night
  sc = computeScore(in);

  // ---- Prediction: 1 hour ahead ----
  int ahead = (int)(60 / minutesPerSample());
  PredictInputs p;
  p.now = in;
  p.topIn60 = trendTop.project(ahead, 3.0f);
  p.botIn60 = trendBot.project(ahead, 3.0f);
  p.phIn60 = trendPh.project(ahead, 1.0f);
  p.phEvening = phEvening;
  p.lightPct = rd.lightPct; p.darkBelowPct = DARK_LIGHT_PCT;
  pred = predictIn60(p);

  float now = totalMinutes();
  // ---- Level: up at once, down only after HOLD_MINUTES ----
  Level want = levelForScore(sc.score);
  if (want > level) {
    level = want; lastLevelChangeMin = now;
    event(String("Level UP to ") + (level == LVL_RED ? "RED" : "YELLOW") + " (score " + sc.score + ")");
  } else if (want < level && now - lastLevelChangeMin >= HOLD_MINUTES) {
    level = (Level)(level - 1); lastLevelChangeMin = now;
    event(String("Level DOWN to ") + (level == LVL_YELLOW ? "YELLOW" : "GREEN"));
  }

  // ---- Pre-aeration: danger expected within the hour -> start pump 1 early ----
  if (levelForScore(pred.score) == LVL_RED && level < LVL_RED) {
    if (!preAerate) event(String("Danger expected in ~1 hour (predicted ") + pred.score + ") - pump 1 started early");
    preAerate = true; preAerateSinceMin = now;
  } else if (preAerate && (level == LVL_RED || now - preAerateSinceMin >= HOLD_MINUTES)) {
    preAerate = false;
  }

  // ---- Pump-fail check (pump 1 should be pushing water) ----
  if (pump1 && millis() - pump1OnSince > PUMP_SPINUP_MS) {
    if (rd.flowPulses < FLOW_MIN_PULSES) noFlowCount++; else noFlowCount = 0;
  } else noFlowCount = 0;
  bool failNow = noFlowCount >= 2;
  if (failNow && !pumpFailed) event("AERATOR FAILED - pump ON but no water flow");
  if (!failNow && pumpFailed) event("Aerator flow is back");
  pumpFailed = failNow;

  // ---- Pumps: auto rules, then manual override on top ----
  if (manualP1 >= 0 || manualP2 >= 0) {
    if (now >= manualUntilMin) { manualP1 = manualP2 = -1; event("Manual time over - back to AUTO"); }
  }
  bool bootSafe = bootSafeCycles > 0; if (bootSafeCycles > 0) bootSafeCycles--;
  bool autoP1 = level >= LVL_YELLOW || preAerate || pumpFailed || bootSafe;
  bool autoP2 = level == LVL_RED || pumpFailed;       // pump 2 = backup when pump 1 fails
  setPumps(manualP1 >= 0 ? manualP1 == 1 : autoP1, manualP2 >= 0 ? manualP2 == 1 : autoP2);

  // ---- Alarm (rising edge) -> SMS now, phone call later if nobody responds ----
  bool alarmNow = level == LVL_RED || pumpFailed || millis() < testAlarmUntil;
  if (alarmNow && !alarmActive) {
    farmerAck = false; callsMade = 0; nstat.alarms++;
    if (millis() - lastRedSmsMs > GSM_COOLDOWN_MIN * 60000UL) redSmsEver = false;
    if (millis() - lastFailSmsMs > GSM_COOLDOWN_MIN * 60000UL) failSmsEver = false;
    callDueMs = millis() + (mode == 0 ? CALL_AFTER_SEC : CALL_AFTER_SEC_DEMO) * 1000UL;
  }
  if (pumpFailed && (!failSmsEver || (!farmerAck && millis() - lastFailSmsMs > GSM_COOLDOWN_MIN * 60000UL)) && sendAlertSms(
        "ALERT " + hhmm(m) + ": pond AERATOR FAILED (pump on, no water flow). Backup pump ON. Go to the pond now. Reply OK when you are there.")) {
    failSmsEver = true; lastFailSmsMs = millis();
  }
  bool redNew = level == LVL_RED && (!redSmsEver || (!farmerAck && millis() - lastRedSmsMs > GSM_COOLDOWN_MIN * 60000UL));
  if (redNew && !pumpFailed && sendAlertSms("ALERT " + hhmm(m) + ": pond oxygen DANGER " + String(sc.score) + "/10. Both aerators ON. " +
        reasonText(sc.reasons) + ". Reply OK to confirm, STATUS for update.")) {
    redSmsEver = true; lastRedSmsMs = millis();
  }
  if (millis() < testAlarmUntil && !alarmActive) sendAlertSms("TEST alarm from the pond unit at " + hhmm(m) + ". Signal " + String(gsm.csq) + "/31. Reply OK.");
  if (SMS_ON_PREDICT && preAerate && level < LVL_RED && (!predSmsEver || millis() - lastPredSmsMs > 60 * 60000UL) &&
      sendAlertSms("WARNING " + hhmm(m) + ": oxygen danger expected within 1 hour (predicted " + String(pred.score) + "/10). Pump 1 started early.")) {
    predSmsEver = true; lastPredSmsMs = millis();
  }
  alarmActive = alarmNow;

  // ---- night statistics (for the 7 am report) ----
  float dt = mode != 0 ? DEMO_STEP_MIN : READ_EVERY_MS / 60000.0f;
  nstat.maxScore = max(nstat.maxScore, sc.score);
  if (level == LVL_RED) nstat.redMin += dt;
  if (pump1 || pump2) nstat.pumpMin += dt;
  static bool wasFailed = false; if (pumpFailed && !wasFailed) nstat.fails++; wasFailed = pumpFailed;
}

// =============================================================================
//  Outputs
// =============================================================================
uint16_t flags() {
  uint16_t f = 0;
  if (preAerate) f |= FL_PREAER;
  if (farmerAck) f |= FL_ACK;
  if (millis() < testAlarmUntil) f |= FL_TEST;
  if (weatherTurning) f |= FL_WEATHER;
  if (manualP1 >= 0 || manualP2 >= 0) f |= FL_MANUAL;
  bool cloudy = (cloudyForce >= 0) ? (bool)cloudyForce : (mode == 2 ? true : (cloudyAuto || weatherTurning));
  if (cloudy) f |= FL_CLOUDY;
  if (fakePumpFail) f |= FL_FAKEFAIL;
  if (bootSafeCycles > 0) f |= FL_BOOTSAFE;
  return f;
}

int x10(float v)  { return isnan(v) ? -999 : (int)lroundf(v * 10); }
int x100(float v) { return isnan(v) ? -999 : (int)lroundf(v * 100); }

// FG,seq,minute,score,pred,level,reasons,faults,tTop,tBot,air,hum,pres,light,ph,low,flow,p1,p2,fail,mode,ackCmd,flags,limits,gsmState,csq
String packet(int m) {
  char b[160];
  snprintf(b, sizeof(b), "%s,%lu,%d,%d,%d,%d,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%lu,%u,%u,%d,%d",
           TEAM_TAG, (unsigned long)seq, m, sc.score, pred.score, (int)level, sc.reasons, faults,
           x10(rd.tTop), x10(rd.tBot), x10(rd.air), isnan(rd.hum) ? -999 : (int)lroundf(rd.hum),
           x10(rd.pres), rd.lightPct, x100(rd.ph), rd.lowLevel ? 1 : 0, x10(rd.flowLpm),
           pump1, pump2, pumpFailed, (int)mode, (unsigned long)lastCmdId, flags(), limitBits,
           phoneSet() ? (int)gsm.state : 0, gsm.csq);
  return String(b);
}

void showLcd(int m) {
  char l1[17], l2[17];
  const char* lv = level == LVL_RED ? "RED" : level == LVL_YELLOW ? "YEL" : "GRN";
  snprintf(l1, sizeof(l1), "%s S%-2d P%-2d %s", hhmm(m).c_str(), sc.score, pred.score, lv);
  if (pumpFailed)                 snprintf(l2, sizeof(l2), "PUMP FAILED!    ");
  else if (millis() < testAlarmUntil) snprintf(l2, sizeof(l2), "TEST ALARM      ");
  else {
    char tt[6]; if (rd.topOk) snprintf(tt, sizeof(tt), "%4.1f", rd.tTop); else snprintf(tt, sizeof(tt), " -- ");
    snprintf(l2, sizeof(l2), "W%s P%c%c L%2d%s", tt, pump1 ? '1' : '-', pump2 ? '2' : '-', rd.lightPct, preAerate ? "*" : " ");
  }
  lcd.setCursor(0, 0); lcd.print(l1); for (int i = strlen(l1); i < 16; i++) lcd.print(' ');
  lcd.setCursor(0, 1); lcd.print(l2); for (int i = strlen(l2); i < 16; i++) lcd.print(' ');
}

void printJson(int m) {               // same data as the radio, for USB / laptop
  Serial.print("{\"src\":\"pond\",\"pkt\":\""); Serial.print(packet(m)); Serial.println("\"}");
}

// =============================================================================
//  Commands (from the house over LoRa, or from USB)
//  Radio form: FG,C,<id>,<VERB>,<a>,<b>     USB form: <VERB>,<a>,<b>
// =============================================================================
void setMode(uint8_t m) {
  mode = m; demoMinute = DEMO_START_MINUTE; demoTotalMin = 0;
  level = LVL_GREEN; lastLevelChangeMin = -1000; preAerate = false;
  alarmActive = false; farmerAck = false; manualP1 = manualP2 = -1;
  phEvening = NAN; lastSampleMin = -1; lastPressSampleMin = -1000;
  redSmsEver = failSmsEver = predSmsEver = false; callsMade = 0; nstat = NightStats();
  trendTop.clear(); trendBot.clear(); trendPh.clear(); pressHist.clear();
  setPumps(false, false);
  event(String("Mode ") + m + (m == 0 ? " LIVE" : m == 1 ? " FAST CLOCK" : " SCRIPTED NIGHT"));
}

void runCommand(String verb, String a, String b) {
  verb.toUpperCase(); a.toUpperCase();
  float now = totalMinutes();
  if (verb == "ACK")        { if (!farmerAck) event("Farmer is awake - no more calls"); farmerAck = true; }
  else if (verb == "P1" || verb == "P2") {
    int mins = constrain(b.toInt() > 0 ? b.toInt() : 30, 1, MAX_MANUAL_MIN);
    int val = a == "ON" ? 1 : a == "OFF" ? 0 : -1;
    if (verb == "P1") manualP1 = val; else manualP2 = val;
    manualUntilMin = now + mins;
    event(verb + (val == 1 ? " ON" : val == 0 ? " OFF" : " AUTO") + " for " + mins + " min (manual)");
  }
  else if (verb == "AUTO")  { manualP1 = manualP2 = -1; event("Pumps back to AUTO"); }
  else if (verb == "MODE")  setMode(constrain(a.toInt(), 0, 2));
  else if (verb == "DEMO")  setMode(2);
  else if (verb == "FAIL")  { fakePumpFail = !fakePumpFail; event(fakePumpFail ? "Fake pump failure ON" : "Fake pump failure OFF"); }
  else if (verb == "TEST")  { testAlarmUntil = millis() + 30000; event("Test alarm for 30 s"); }
  else if (verb == "RESET") { alarmActive = false; farmerAck = false; testAlarmUntil = 0; fakePumpFail = false; redSmsEver = failSmsEver = predSmsEver = false; callsMade = 0; event("Alarms + SMS cooldowns reset"); }
  else if (verb == "TESTSMS") { if (phoneSet()) { gsm.sms(FARMER_PHONE, "Test SMS from the pond unit. " + statusText()); event("Test SMS queued"); } else event("Set FARMER_PHONE in config.h first"); }
  else if (verb == "TESTCALL") { if (phoneSet()) { gsm.call(FARMER_PHONE, CALL_RING_SEC * 1000UL); event("Test call queued"); } else event("Set FARMER_PHONE in config.h first"); }
  else if (verb == "CLOUDY"){ cloudyForce = a == "1" ? 1 : a == "0" ? 0 : -1; event("Cloudy day: " + String(cloudyForce == 1 ? "YES" : cloudyForce == 0 ? "NO" : "AUTO")); }
  else if (verb == "HOUR" && mode != 0) { demoMinute = (a.toInt() % 24) * 60; event("Demo clock -> " + hhmm(demoMinute)); }
  else if (verb == "LIM") {
    String key = a; float v = b.toFloat();
    if (key == "WATERMAX") lim.waterMax = v; else if (key == "WATERMIN") lim.waterMin = v;
    else if (key == "PHMIN") lim.phMin = v; else if (key == "PHMAX") lim.phMax = v;
    else if (key == "AIRMAX") lim.airMax = v; else return;
    saveSettings(); event("Limit " + key + " = " + String(v, 1));
  }
  else Serial.println("Commands: MODE,n DEMO FAIL TEST RESET AUTO ACK P1,ON,30 P2,OFF,15 CLOUDY,1|0|A LIM,waterMax,31 HOUR,2 TESTSMS TESTCALL");
}

// split "a,b,c" into up to 6 parts
int splitCsv(const String& s, String out[], int maxParts) {
  int n = 0, start = 0;
  for (int i = 0; i <= (int)s.length() && n < maxParts; i++) {
    if (i == (int)s.length() || s[i] == ',') { out[n++] = s.substring(start, i); start = i + 1; }
  }
  return n;
}

void checkRadio() {
  if (!loraOk) return;
  int n = LoRa.parsePacket(); if (!n) return;
  String s; while (LoRa.available()) s += (char)LoRa.read();
  String f[6]; int k = splitCsv(s, f, 6);
  if (k < 4 || f[0] != TEAM_TAG || f[1] != "C") return;
  uint32_t id = f[2].toInt();
  if (id == lastCmdId) return;                 // the house repeats commands - do them once
  lastCmdId = id;
  runCommand(f[3], k > 4 ? f[4] : "", k > 5 ? f[5] : "");
}

void checkUsb() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      line.trim();
      if (line.length()) { String f[4]; int k = splitCsv(line, f, 4); runCommand(f[0], k > 1 ? f[1] : "", k > 2 ? f[2] : ""); }
      line = "";
    } else line += c;
  }
}

// Test button: short press = start/stop demo night, hold 3 s = test alarm
void checkButton() {
  static bool down = false; static uint32_t t0 = 0; static bool longDone = false;
  bool pressed = digitalRead(PIN_TEST_BTN) == LOW;
  if (pressed && !down) { down = true; t0 = millis(); longDone = false; }
  if (pressed && down && !longDone && millis() - t0 > 3000) { longDone = true; runCommand("TEST", "", ""); }
  if (!pressed && down) {
    down = false;
    uint32_t held = millis() - t0;
    if (!longDone && held > 50 && held < 1500) setMode(mode == 2 ? 0 : 2);
  }
}

// =============================================================================
void setup() {
  Serial.begin(115200); delay(300);
  Serial.println("\n=== POND UNIT starting ===");
  pinMode(PIN_RELAY1, OUTPUT); pinMode(PIN_RELAY2, OUTPUT); setPumps(false, false);
  pinMode(PIN_FLOW, INPUT);
  pinMode(PIN_TEST_BTN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW), onFlowPulse, RISING);
  analogReadResolution(12);
  loadSettings();

  Wire.begin(21, 22);
  lcd.init(); lcd.backlight(); lcd.setCursor(0, 0); lcd.print("Pond unit boot..");

  probes.begin(); probes.setResolution(10); probes.setWaitForConversion(true);
  Serial.printf("DS18B20 probes found: %d (need 2)\n", probes.getDeviceCount());
  bmeOk = bme.begin(BME_ADDR) || bme.begin(0x77);
  rtcOk = rtc.begin();
  if (rtcOk && !rtc.isrunning()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  Serial.printf("BME280: %s   RTC: %s\n", bmeOk ? "ok" : "MISSING", rtcOk ? "ok" : "MISSING");

  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0);
  loraOk = LoRa.begin(LORA_FREQ);
  if (loraOk) { LoRa.setSyncWord(LORA_SYNC_WORD); LoRa.setSpreadingFactor(LORA_SF); LoRa.enableCrc(); }
  Serial.printf("LoRa: %s\n", loraOk ? "ok" : "MISSING (pond still protects the fish on its own)");

  if (phoneSet()) gsm.begin(PIN_GSM_RX, PIN_GSM_TX, onSms, onIncomingCall, onAnswered, onGsmNote);
  else Serial.println("SMS/calls: OFF (set GSM_ENABLED + FARMER_PHONE in config.h)");
  // Fail-safe: rebooted at night -> run pump 1 for the first few cycles
  if (mode == 0 && isNight(minuteOfDay())) bootSafeCycles = 5;
  lcd.clear();
  event("Pond unit ready");
}

void loop() {
  static uint32_t lastCycle = 0, lastSave = 0;
  checkUsb();
  checkRadio();
  checkButton();
  gsm.tick();
  callTick();

  if (millis() - lastCycle < READ_EVERY_MS) return;
  lastCycle = millis();

  if (mode != 0) { demoMinute = (demoMinute + DEMO_STEP_MIN) % 1440; demoTotalMin += DEMO_STEP_MIN; }
  int m = minuteOfDay();

  readSensors(m);
  updateCloudy(m);
  updatePhRef(m);
  updatePressure();
  updateTrends();
  checkLimits();
  decide(m);
  nightReportTick(m);
  seq++;

  String p = packet(m);
  if (loraOk) { LoRa.beginPacket(); LoRa.print(p); LoRa.endPacket(); }
  showLcd(m);
  printJson(m);
  prevMinute = m;

  if (mode == 0 && millis() - lastSave > 600000UL) { lastSave = millis(); saveSettings(); }
}

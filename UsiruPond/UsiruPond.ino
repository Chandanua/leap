/*
 * =====================================================================================
 *  USIRU  -  POND UNIT  (ESP1)                         fish-pond oxygen early warning
 * =====================================================================================
 *  Board : ESP32 Dev Module (ESP32 DevKit V1, 30 pins), Arduino IDE, "esp32 by Espressif"
 *  Libs  : OneWire, DallasTemperature, LiquidCrystal_I2C (Frank de Brabander), LoRa (Sandeep Mistry)
 *          + built into the ESP32 core: WiFi, WebServer, ArduinoOTA, Update, HTTPUpdate,
 *            Preferences, Wire, SPI, ESPmDNS
 *
 *  WIRING (GPIO numbers)
 *  ---------------------------------------------------------------------------------
 *  DS18B20 (1 probe)        -> GPIO 4   (4.7k pull-up to 3.3V)  probe at the BOTTOM = water temperature
 *                             (a 2nd probe on the same wire is auto-detected: idx0 TOP, idx1 BOTTOM,
 *                              and only then the turnover / layer checks switch on; SWAP cmd)
 *  pH module OUT            -> 10k -> GPIO 34, 20k GPIO 34 -> GND  (module mV = pin mV x 1.5)
 *  LDR                      -> leg1 GND, leg2 GPIO 35, 10k GPIO 35 -> 3.3V   light% = 100 - mV/33
 *  Water level strip        -> S GPIO 39, + GPIO 33 (HIGH only 20 ms while reading), - GND
 *  Flow sensor yellow       -> 10k -> GPIO 27, 20k GPIO 27 -> GND   (FALLING interrupt)
 *  Pump via L293D           -> GPIO 32 -> IN1 (pin 2). EN1 = 5V, IN2 = GND. HIGH = pump ON
 *  LCD 16x2 I2C             -> SDA GPIO 21, SCL GPIO 22  (0x27 or 0x3F, auto-detect)
 *  A7670C 4G                -> module TXD -> GPIO 16 (RX2), module RXD -> GPIO 17 (TX2), 115200
 *  LoRa RA-02 433 MHz       -> NSS 5, SCK 18, MOSI 23, MISO 19, RST + DIO0 not connected
 *  Pond buzzer +            -> GPIO 2
 *  Test / silence button    -> on-board BOOT button GPIO 0 (INPUT_PULLUP)
 *  Unused                   -> GPIO 12, 13, 14, 15, 25, 26, 36
 *
 *  PHONES
 *  ---------------------------------------------------------------------------------
 *  SIM in the A7670C       : SIM_NUMBER  (farmer / officer send SMS commands TO this number)
 *  Owner (called + SMSed on every alarm / failure): DEF_OWNER
 *  Real numbers live in usiru_secrets.h next to this file (git-ignored, never pushed).
 *  Change later without re-flashing: SMS or Serial "OWNER +91XXXXXXXXXX"
 *
 *  NETWORK (prototype - passwords are in the open on purpose, this is a 1-day demo)
 *  ---------------------------------------------------------------------------------
 *  Hotspot (always on)  : SSID "USIRU-POND"  password "usiru1234"   page http://192.168.4.1
 *  Home/phone WiFi      : WIFI_SSID / WIFI_PASS below (or command WIFI <ssid> <pass>)
 *                         page at the IP printed on Serial, or http://usiru-pond.local
 *  Web login (cmd/OTA)  : user "admin"  password "usiru1234"
 *  ArduinoOTA           : host "usiru-pond", password "usiru-ota"  (Arduino IDE > Port > network)
 *  Web OTA              : http://192.168.4.1/update   (upload the .bin from Sketch > Export)
 *  Internet OTA         : command "OTA" (Serial, web or SMS from owner/officer) downloads
 *                         OTA_URL (GitHub release asset) when the board has internet over WiFi
 *
 *  Everything is non-blocking (millis timers). Any missing module prints MISSING and the
 *  rest keeps running.
 * =====================================================================================
 */

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <HTTPUpdate.h>
#include <HTTPClient.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal_I2C.h>
#include <LoRa.h>
// ===== usiru_model.h (inlined so this is one file) =====
/*
 * usiru_model.h  -  USIRU "carbon mirror" oxygen model (pure C++, no Arduino includes)
 * ------------------------------------------------------------------------------------
 * We have NO dissolved-oxygen (DO) sensor. Algae make O2 and eat CO2 in the same ratio
 * (1 mol CO2 fixed  ->  1 mol O2 released). pH + temperature + alkalinity tell us how
 * much inorganic carbon (DIC) is in the water. So every time DIC goes down (algae ate
 * carbon) oxygen went up, and when DIC goes up (fish + bacteria + algae breathing at
 * night) oxygen went down. The change in DIC is the "mirror" of the change in O2.
 *
 * Units used inside this file
 *   temperature  t  : deg C        (T = Kelvin only inside the DO-saturation formula)
 *   pressure     P  : hPa
 *   alkalinity Alk  : mg/L as CaCO3
 *   DIC             : mol/L from the carbonate formula, converted to mmol/L for O2 math
 *   CO2, DO         : mg/L
 *   KLa             : 1/hour
 *   dt              : hours
 *
 * dDO_bio (mg/L) = -(DIC_now - DIC_prev - dDIC_air) [mmol/L] * 32 [mg/mmol] * kcal
 * (the prompt writes DIC*32; DIC is kept in mmol/L here so the result is mg/L)
 *
 * Everything is plain double math so the same file can be unit-tested on a PC:
 *   g++ -x c++ -std=c++11 test.cpp   (see tools/ in the software branch history)
 */
#include <math.h>

#define USIRU_PH_MIN   4.0
#define USIRU_PH_MAX  11.5
#define USIRU_KLA_BASE 0.04   // 1/h  still water, wind only
#define USIRU_KLA_PUMP 0.20   // 1/h  extra while the pump (aerator) runs
#define USIRU_CO2_AIR  0.6    // mg/L CO2 in equilibrium with air

// ---------- DO saturation (APHA / Benson-Krause) ----------
static inline double usiruDoSat(double tC, double hPa) {
  double T = tC + 273.15;
  double lnC = -139.34411 + 1.575701e5 / T - 6.642308e7 / (T * T)
             + 1.243800e10 / (T * T * T) - 8.621949e11 / (T * T * T * T);
  return exp(lnC) * (hPa / 1013.25);
}

// ---------- Carbonate system ----------
struct UsiruCarb {
  double DIC;   // mol/L
  double CO2;   // mg/L (free CO2)
  bool ok;
};

static inline UsiruCarb usiruCarb(double pH, double tC, double alkMgL) {
  UsiruCarb r; r.DIC = 0; r.CO2 = 0; r.ok = false;
  if (!(pH >= USIRU_PH_MIN && pH <= USIRU_PH_MAX)) return r;
  double pK1 = 6.58 - 0.0092 * tC;
  double pK2 = 10.63 - 0.0120 * tC;
  double pKw = 14.94 - 0.0376 * tC;
  double K1 = pow(10.0, -pK1), K2 = pow(10.0, -pK2), Kw = pow(10.0, -pKw);
  double H = pow(10.0, -pH);
  double den = H * H + K1 * H + K1 * K2;
  double a0 = H * H / den;
  double a1 = K1 * H / den;
  double a2 = K1 * K2 / den;
  double alkEq = alkMgL / 50000.0;               // mg/L CaCO3 -> eq/L
  double dic = (alkEq - Kw / H + H) / (a1 + 2.0 * a2);
  if (!(dic > 0) || isnan(dic) || isinf(dic)) return r;
  r.DIC = dic;
  r.CO2 = dic * a0 * 44000.0;
  r.ok = true;
  return r;
}

static inline double usiruClamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

// fallback when pH is invalid: net O2 production rate in mg/L/h
static inline double usiruFallbackRate(double lightPct, double tC) {
  return (lightPct / 100.0) * 2.0 - 0.5 * pow(2.0, (tC - 28.0) / 10.0);
}

// ---------- The model state ----------
struct UsiruModel {
  double DO = -1;            // mg/L, -1 = not started
  double dicPrevMmol = -1;   // mmol/L, -1 = none
  double kcal = 1.0;         // calibration factor from handheld DO readings
  double bioRate = 0;        // last biological O2 rate, mg/L/h (+ = making O2)
  double dayRate = 0;        // smoothed daytime bio rate (for the evening trend)
  double nightRate = 0;      // smoothed night consumption, mg/L/h (positive number)
  int    nightSamples = 0;
  double nightTsum = 0;      // to get the average night temperature
  double lastNightRate = 0.45; // stored at sunrise (default guess for the first night)
  double lastNightT = 28.0;
  bool   usedFallback = false;
  // DO-meter calibration book-keeping
  double lastMeter = -1;     // last handheld reading
  double modelAtMeter = -1;  // what the model said right after that reading

  void begin(double tC, double hPa) { DO = 0.9 * usiruDoSat(tC, hPa); dicPrevMmol = -1; }

  // One step. Returns the new DO.
  double step(double pH, double tC, double lightPct, bool pumpOn, double dtH,
              double hPa, double alkMgL, bool isNight) {
    double sat = usiruDoSat(tC, hPa);
    if (DO < 0) DO = 0.9 * sat;
    double kla = USIRU_KLA_BASE + (pumpOn ? USIRU_KLA_PUMP : 0.0);
    double dBio = 0;
    UsiruCarb c = usiruCarb(pH, tC, alkMgL);
    if (c.ok) {
      usedFallback = false;
      double dicMmol = c.DIC * 1000.0;
      if (dicPrevMmol < 0) dicPrevMmol = dicMmol;
      double dDicAir = 0.9 * kla * (USIRU_CO2_AIR - c.CO2) / 44.0 * dtH;  // mmol/L
      dBio = -(dicMmol - dicPrevMmol - dDicAir) * 32.0 * kcal;
      dicPrevMmol = dicMmol;
      // limit crazy jumps from a noisy pH probe (max 4 mg/L/h)
      dBio = usiruClamp(dBio, -4.0 * dtH, 4.0 * dtH);
    } else {
      usedFallback = true;
      dicPrevMmol = -1;
      dBio = usiruFallbackRate(lightPct, tC) * dtH * kcal;
    }
    double dAir = kla * (sat - DO) * dtH;
    DO = usiruClamp(DO + dBio + dAir, 0.0, 2.5 * sat);
    bioRate = (dtH > 0) ? dBio / dtH : 0;
    if (isNight) {
      double cons = -bioRate; if (cons < 0) cons = 0;
      nightRate = (nightSamples == 0) ? cons : 0.85 * nightRate + 0.15 * cons;
      nightSamples++; nightTsum += tC;
    } else {
      dayRate = 0.8 * dayRate + 0.2 * bioRate;
    }
    return DO;
  }

  // Call at sunrise: remember last night's consumption.
  void sunrise() {
    if (nightSamples >= 6 && nightRate > 0.05) {
      lastNightRate = nightRate;
      lastNightT = nightTsum / nightSamples;
    }
    nightRate = 0; nightSamples = 0; nightTsum = 0;
  }

  // Expected tonight consumption at temperature tC (Q10 = 2).
  double expectedNightRate(double tC) const {
    return lastNightRate * pow(2.0, (tC - lastNightT) / 10.0);
  }

  // Handheld meter reading: fix the model.
  void meterReading(double meas) {
    if (lastMeter >= 0 && modelAtMeter >= 0) {
      double predicted = DO - modelAtMeter;   // change the model predicted
      double measured  = meas - lastMeter;    // change that really happened
      if (fabs(predicted) > 0.2) {
        double ratio = usiruClamp(measured / predicted, 0.3, 3.0);
        kcal = usiruClamp(kcal * ratio, 0.2, 5.0);
      }
    }
    DO = meas; lastMeter = meas; modelAtMeter = meas;
  }
};

// ---------- Projection helper ----------
// Simulates forward in 5-minute steps from nowMin (minute of day 0..1439).
//  - until sunsetMin the DO changes by dayTrend (mg/L/h) + air exchange
//  - from sunset to the next sunrise it drops by nightRate + air exchange
// Returns the DO at sunrise (lowest point). dangerOut = minutes from now when DO first
// falls below dangerLevel (-1 if never).
static inline double usiruProject(double doNow, double nowMin, double sunsetMin, double sunriseMin,
                                  double dayTrend, double nightRate, double tC, double hPa,
                                  double dangerLevel, double *dangerOut) {
  const double dt = 5.0;             // minutes
  double sat = usiruDoSat(tC, hPa);
  double d = doNow;
  double t = nowMin;
  // end time = next sunrise after now (if it is already night before sunrise, end at today's sunrise)
  double end = (nowMin < sunriseMin) ? sunriseMin : sunriseMin + 1440.0;
  double sunsetAbs = sunsetMin;
  if (nowMin < sunriseMin) sunsetAbs = nowMin;      // already night
  else if (nowMin > sunsetMin) sunsetAbs = nowMin;  // already night (evening)
  *dangerOut = -1;
  if (d < dangerLevel) *dangerOut = 0;
  while (t < end) {
    double rate = (t < sunsetAbs) ? dayTrend : -nightRate;
    d += (rate + USIRU_KLA_BASE * (sat - d)) * dt / 60.0;
    if (d < 0) d = 0;
    t += dt;
    if (*dangerOut < 0 && d < dangerLevel) *dangerOut = t - nowMin;
  }
  return d;
}

// ===== end usiru_model.h =====

// ------------------------------------------------------------------ version + secrets
#define FW_VERSION   "USIRU-POND 1.1.0"
#define CFG_VER      2                       // bump -> old saved settings are wiped at boot
#define AP_SSID      "USIRU-POND"
#define AP_PASS      "usiru1234"
#define WIFI_SSID    "git-push-and-pray"     // phone hotspot / router with internet (optional)
#define WIFI_PASS    "pray12345"
#define WEB_USER     "admin"
#define WEB_PASS     "usiru1234"
#define OTA_HOST     "usiru-pond"
#define OTA_PASS     "usiru-ota"
#define OTA_URL      "https://github.com/Chandanua/leap/releases/latest/download/UsiruPond.ino.bin"
// Live dashboard: every reading is posted here when the board has internet WiFi.
// The website https://git-push-and-pray.onrender.com reads the newest one. CLOUD OFF stops it.
#define CLOUD_URL    "https://ntfy.sh/usiru-gpp-pond-2026"
// Phone numbers stay OUT of git: put them in UsiruPond/usiru_secrets.h (git-ignored), e.g.
//   #define SIM_NUMBER "+91XXXXXXXXXX"   // the SIM inside the A7670C (info only)
//   #define DEF_OWNER  "+91XXXXXXXXXX"   // called + SMSed on every alarm
// Without that file the placeholders below are used -> send OWNER +91... once.
#ifndef SIM_NUMBER
#define SIM_NUMBER   "(not set)"
#endif
#ifndef DEF_OWNER
#define DEF_OWNER    "+919999999999"         // placeholder - change with OWNER +91...
#endif
#define DEF_CALLS    true                    // ring the owner on every alarm (CALLS OFF = SMS only)
// POWER SENSE (default ON): the pump stands in for the farm aerator. It sits on the
// "3-phase" supply (demo: the breadboard PSU + its switch) and is left switched on.
// Water flows only when 3-phase power is there, so the FLOW SENSOR is our 3-phase
// detector: flow = power ON, no flow = power OFF. No wire ever touches the mains.
#define DEF_HELPER   ""
#define DEF_OFFICER  ""

// ------------------------------------------------------------------ pins
#define PIN_ONEWIRE   4
#define PIN_PH       34
#define PIN_LDR      35
#define PIN_LVL_S    39
#define PIN_LVL_PWR  33
#define PIN_FLOW     27
#define PIN_PUMP     32
#define PIN_SDA      21
#define PIN_SCL      22
#define PIN_GSM_RX   16
#define PIN_GSM_TX   17
#define PIN_LORA_NSS  5
#define PIN_LORA_SCK 18
#define PIN_LORA_MOSI 23
#define PIN_LORA_MISO 19
#define PIN_BUZZER    2
#define PIN_BTN       0

#define PRESSURE_HPA 925.0
#define LORA_FREQ    433E6

enum Risk { GREEN = 0, YELLOW = 1, RED = 2 };
const char *RISK_TXT[] = {"GREEN", "YELLOW", "RED"};
// GSM job types live up here: the Arduino IDE writes function prototypes above the
// first function, so any type used in a function signature must be declared before it
enum JobType { J_CMD, J_SMSHEAD, J_SMSBODY, J_DIAL, J_RAW };
struct Job { JobType type; String data; unsigned long timeout; };
bool qPush(JobType t, const String &d, unsigned long to = 5000);   // defaults live here only
void gsmCmd(const String &c, unsigned long to = 5000);
bool aerating(); bool powerNow();                                  // power sense (defined near the pump code)

// ------------------------------------------------------------------ objects
OneWire oneWire(PIN_ONEWIRE);
DallasTemperature dallas(&oneWire);
LiquidCrystal_I2C *lcd = nullptr;
HardwareSerial gsm(2);
Preferences prefs;
WebServer web(80);
UsiruModel model;

// ------------------------------------------------------------------ settings (flash)
struct Settings {
  String owner, helper, officer;
  float alk;
  float calMv1, calPh1, calMv2, calPh2; int calNext;   // calNext: which point the next CAL overwrites
  int winStart, winEnd;          // minute of day
  int sunrise, sunset;
  float margin;
  bool kn, demo, calls, swap, flowCheck, powerSense;
  String wifiSsid, wifiPass, otaUrl, cloudUrl;
} S;

void saveSettings();
void loadSettings() {
  prefs.begin("usiru", false);
  if (prefs.getInt("cfgv", 0) != CFG_VER) {      // settings from an older firmware -> start clean
    prefs.clear(); prefs.putInt("cfgv", CFG_VER);
    Serial.println("Settings: new firmware, defaults loaded");
  }
  S.owner   = prefs.getString("owner", DEF_OWNER);
  S.helper  = prefs.getString("helper", DEF_HELPER);
  S.officer = prefs.getString("officer", DEF_OFFICER);
  S.alk     = prefs.getFloat("alk", 120);
  S.calMv1  = prefs.getFloat("cmv1", 2540); S.calPh1 = prefs.getFloat("cph1", 6.86);
  S.calMv2  = prefs.getFloat("cmv2", 3050); S.calPh2 = prefs.getFloat("cph2", 4.00);
  S.calNext = prefs.getInt("cnext", 0);
  S.winStart = prefs.getInt("wst", 9 * 60);
  S.winEnd   = prefs.getInt("wen", 16 * 60);
  S.sunrise  = prefs.getInt("sr", 6 * 60 + 20);
  S.sunset   = prefs.getInt("ss", 18 * 60 + 10);
  S.margin   = prefs.getFloat("mrg", 0.5);
  S.kn    = prefs.getBool("kn", true);
  S.demo  = prefs.getBool("demo", false);
  S.calls = prefs.getBool("calls", DEF_CALLS);
  S.flowCheck = prefs.getBool("flowck", true);
  S.powerSense = prefs.getBool("psense", true);
  S.swap  = prefs.getBool("swap", false);
  S.wifiSsid = prefs.getString("wssid", WIFI_SSID);
  S.wifiPass = prefs.getString("wpass", WIFI_PASS);
  S.otaUrl   = prefs.getString("ota", OTA_URL);
  S.cloudUrl = prefs.getString("cloud", CLOUD_URL);
  prefs.end();
}

void saveSettings() {
  prefs.begin("usiru", false);
  prefs.putString("owner", S.owner); prefs.putString("helper", S.helper); prefs.putString("officer", S.officer);
  prefs.putFloat("alk", S.alk);
  prefs.putFloat("cmv1", S.calMv1); prefs.putFloat("cph1", S.calPh1);
  prefs.putFloat("cmv2", S.calMv2); prefs.putFloat("cph2", S.calPh2); prefs.putInt("cnext", S.calNext);
  prefs.putInt("wst", S.winStart); prefs.putInt("wen", S.winEnd);
  prefs.putInt("sr", S.sunrise); prefs.putInt("ss", S.sunset);
  prefs.putFloat("mrg", S.margin);
  prefs.putBool("kn", S.kn); prefs.putBool("demo", S.demo); prefs.putBool("calls", S.calls); prefs.putBool("swap", S.swap); prefs.putBool("flowck", S.flowCheck); prefs.putBool("psense", S.powerSense);
  prefs.putString("wssid", S.wifiSsid); prefs.putString("wpass", S.wifiPass); prefs.putString("ota", S.otaUrl); prefs.putString("cloud", S.cloudUrl);
  prefs.end();
}

// ------------------------------------------------------------------ helpers
String two(int v) { return (v < 10 ? "0" : "") + String(v); }
String hhmm(double minOfDay) {
  int m = ((int)floor(minOfDay)) % 1440; if (m < 0) m += 1440;
  return two(m / 60) + ":" + two(m % 60);
}
int parseHHMM(const String &s) {   // "hh:mm" -> minute of day, -1 if bad
  int c = s.indexOf(':'); if (c < 1) return -1;
  int h = s.substring(0, c).toInt(), m = s.substring(c + 1).toInt();
  if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
  return h * 60 + m;
}
String last10(const String &n) { String d; for (char c : n) if (isDigit(c)) d += c; return d.length() > 10 ? d.substring(d.length() - 10) : d; }
bool sameNum(const String &a, const String &b) { return a.length() && b.length() && last10(a) == last10(b) && last10(a).length() >= 10; }

// ------------------------------------------------------------------ CLOCK
// totalMin = minutes since "day 0" midnight. Field: real speed, synced from the modem.
// Demo: 60x faster, starts at 15:00.
double clockBaseMin = 15 * 60;
unsigned long clockBaseMs = 0;
bool clockFromNet = false;

double speedFactor() { return S.demo ? 60.0 : 1.0; }
double totalMin() { return clockBaseMin + (millis() - clockBaseMs) / 60000.0 * speedFactor(); }
double nowMin() { double t = fmod(totalMin(), 1440.0); return t < 0 ? t + 1440 : t; }
long   dayNo()  { return (long)floor(totalMin() / 1440.0); }
void setClock(double minOfDay) { long d = dayNo(); clockBaseMin = d * 1440.0 + minOfDay; clockBaseMs = millis(); }
void rebaseClock() { clockBaseMin = totalMin(); clockBaseMs = millis(); }   // call before changing speed
bool isNightAt(double m) { return m < S.sunrise || m >= S.sunset; }
bool inWindow(double m) { return m >= S.winStart && m < S.winEnd; }
unsigned long stepMs() { return S.demo ? 5000UL : 300000UL; }   // one step = 5 simulated minutes

// ------------------------------------------------------------------ SENSORS
struct Sensors {
  float top = NAN, bottom = NAN;   // C
  bool  dsOk[2] = {false, false};
  int   dsCount = 0;
  float phMv = NAN, ph = NAN; bool phOk = false;
  float lightMv = NAN, light = NAN; bool ldrOk = false;
  float lvlMv = NAN, level = NAN; bool lvlOk = false;
  float flowHz = 0;
} R;

DeviceAddress dsAddr[2];
bool dsConvRunning = false;
float phMvSmooth = NAN; unsigned long phWatchUntil = 0, phWatchAt = 0; float phWatchPrev = NAN;
unsigned long dsReqAt = 0, lastSensorAt = 0, lvlPowerAt = 0, flowCalcAt = 0;
bool lvlPowered = false;
volatile uint32_t flowPulses = 0;
void IRAM_ATTR onFlow() { flowPulses++; }

float avgMv(int pin, int n) { uint32_t s = 0; for (int i = 0; i < n; i++) s += analogReadMilliVolts(pin); return (float)s / n; }

float phFromMv(float mv) {
  if (fabs(S.calMv2 - S.calMv1) < 1) return NAN;
  return S.calPh1 + (mv - S.calMv1) * (S.calPh2 - S.calPh1) / (S.calMv2 - S.calMv1);
}

// (re)scan the 1-Wire bus. Built-in pull-up on GPIO 4 is ON as a backup for a missing 4.7k
// (OneWire on ESP32 only toggles the output-enable, so the pull-up stays on between bit slots).
String dsScan(bool quiet) {
  pinMode(PIN_ONEWIRE, INPUT_PULLUP);
  delay(2);
  bool lineHigh = digitalRead(PIN_ONEWIRE);
  bool presence = oneWire.reset();
  dallas.begin();
  dallas.setWaitForConversion(false);
  R.dsCount = dallas.getDeviceCount();
  for (int i = 0; i < 2; i++) R.dsOk[i] = (i < R.dsCount) && dallas.getAddress(dsAddr[i], i);
  if (R.dsCount > 0) dallas.setResolution(11);
  pinMode(PIN_ONEWIRE, INPUT_PULLUP);
  String r;
  if (R.dsCount == 0) {
    r = "DS18B20: MISSING  [D4 idle " + String(lineHigh ? "HIGH" : "LOW - shorted to GND or probe wired backwards") + ", presence pulse " + (presence ? "YES (probe answers, but read failed: use a 2k-10k pull-up)" : "NO") + "]";
    if (lineHigh && !presence) r += "  check: yellow -> D4, red -> 3V3, black -> GND, 2k-10k from D4 to 3V3";
  }
  else if (R.dsCount == 1) r = "DS18B20: 1 found -> bottom (water) probe. Turnover check needs 2 probes: off";
  else r = "DS18B20: 2 found -> top + bottom, turnover check on";
  if (!quiet || R.dsCount > 0) Serial.println(r);
  return r;
}

void sensorsBegin() {
  dsScan(false);
  analogSetPinAttenuation(PIN_PH, ADC_11db);
  analogSetPinAttenuation(PIN_LDR, ADC_11db);
  analogSetPinAttenuation(PIN_LVL_S, ADC_11db);
  pinMode(PIN_LVL_PWR, OUTPUT); digitalWrite(PIN_LVL_PWR, LOW);
  pinMode(PIN_FLOW, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW), onFlow, FALLING);
}

void sensorsLoop() {
  unsigned long now = millis();
  // DS18B20 missing -> rescan every 10 s, so plugging it in works without a reboot
  static unsigned long dsScanAt = 0;
  if (R.dsCount == 0 && now - dsScanAt >= 10000) { dsScanAt = now; dsScan(true); }
  // DS18B20: request, read 800 ms later (non-blocking)
  if (!dsConvRunning && now - dsReqAt >= 2000) { dallas.requestTemperatures(); dsReqAt = now; dsConvRunning = true; }
  if (dsConvRunning && now - dsReqAt >= 800) {
    dsConvRunning = false;
    float t[2] = {NAN, NAN};
    for (int i = 0; i < 2; i++) {
      if (!R.dsOk[i]) continue;
      float v = dallas.getTempC(dsAddr[i]);
      t[i] = (v == DEVICE_DISCONNECTED_C || v < -20 || v > 60) ? NAN : v;
    }
    if (R.dsCount == 1) { R.bottom = t[0]; R.top = NAN; }   // single probe sits at the bottom
    else { int a = S.swap ? 1 : 0, b = S.swap ? 0 : 1; R.top = t[a]; R.bottom = t[b]; }
  }
  // level strip: power 20 ms, read, power off  (every 2 s)
  if (!lvlPowered && now - lvlPowerAt >= 2000) { digitalWrite(PIN_LVL_PWR, HIGH); lvlPowered = true; lvlPowerAt = now; }
  if (lvlPowered && now - lvlPowerAt >= 20) {
    R.lvlMv = avgMv(PIN_LVL_S, 8);
    digitalWrite(PIN_LVL_PWR, LOW); lvlPowered = false;
    R.level = constrain((R.lvlMv - 150) / 15.0, 0, 100);   // 150 mV = ESP32 ADC floor (dry); 1.65 V+ = full
    R.lvlOk = true;   // a dry strip reads 0 - that is "low water", not a fault
  }
  // flow: pulses per second
  if (now - flowCalcAt >= 1000) {
    noInterrupts(); uint32_t p = flowPulses; flowPulses = 0; interrupts();
    R.flowHz = p * 1000.0 / (now - flowCalcAt); flowCalcAt = now;
  }
  // pH + light every 1 s
  if (now - lastSensorAt >= 1000) {
    lastSensorAt = now;
    float pinMv = avgMv(PIN_PH, 40);
    R.phMv = pinMv * 1.5;
    phMvSmooth = isnan(phMvSmooth) ? R.phMv : phMvSmooth + 0.2 * (R.phMv - phMvSmooth);   // ~5 s smoothing
    R.phOk = pinMv > 160 && pinMv < 3150;    // ~142 mV is the ESP32 ADC floor = 0 V = module unpowered / OUT not wired
    R.ph = R.phOk ? phFromMv(R.phMv) : NAN;
    R.lightMv = avgMv(PIN_LDR, 8);
    R.ldrOk = R.lightMv < 3250;            // open LDR leg -> pin pulled to 3.3 V
    R.light = constrain(100.0 - R.lightMv / 33.0, 0, 100);
  }
}

bool phValid() { return R.phOk && !isnan(R.ph) && R.ph >= USIRU_PH_MIN && R.ph <= USIRU_PH_MAX; }
float surfaceT() { if (!isnan(R.top)) return R.top; if (!isnan(R.bottom)) return R.bottom; return 28.0; }
bool lowWater() { return R.lvlOk && R.level < 20; }
bool layerGapOk() { return !isnan(R.top) && !isnan(R.bottom); }
float layerGap() { return layerGapOk() ? R.top - R.bottom : 0; }

// ------------------------------------------------------------------ LCD
int lcdAddr = 0;
bool i2cPresent(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }
void lcdBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  if (i2cPresent(0x27)) lcdAddr = 0x27; else if (i2cPresent(0x3F)) lcdAddr = 0x3F;
  if (!lcdAddr) { Serial.println("LCD: MISSING (no 0x27/0x3F)"); return; }
  lcd = new LiquidCrystal_I2C(lcdAddr, 16, 2);
  lcd->init(); lcd->backlight(); lcd->clear();
  lcd->setCursor(0, 0); lcd->print("USIRU pond unit");
  lcd->setCursor(0, 1); lcd->print("starting...");
  Serial.printf("LCD: found at 0x%02X\n", lcdAddr);
}

// ------------------------------------------------------------------ GSM (A7670C)  non-blocking AT engine
const int QN = 32;
Job jobs[QN]; int qHead = 0, qTail = 0;
bool gsmPresent = false, gsmReg = false, jobActive = false;
Job cur; unsigned long jobStart = 0;
String gsmLine; bool expectSmsBody = false; String smsFrom;
int gsmCsq = 99; String gsmOperator = "";
bool callActive = false; unsigned long callStart = 0; bool callAnswered = false;
unsigned long gsmProbeAt = 0, gsmRegAt = 0, gsmClockAt = 0, clccAt = 0; int gsmProbeTries = 0;
bool gsmMissingSaid = false, dialOk = false;
bool gsmDiagPrint = false;
bool gsmRawPrint = false;          // GSMRAW ON: show every line the modem sends, even before it is "found"
uint32_t gsmRxBytes = 0, gsmBaud = 115200;
String printable(const String &l) { String o; for (char c : l) o += (c >= 32 && c < 127) ? c : '?'; return o; }

bool qPush(JobType t, const String &d, unsigned long to) {
  int n = (qTail + 1) % QN; if (n == qHead) { Serial.println("GSM queue full"); return false; }
  jobs[qTail] = {t, d, to}; qTail = n; return true;
}
void gsmCmd(const String &c, unsigned long to) { if (gsmPresent) qPush(J_CMD, c, to); }

String ucs2Hex(const String &utf8) {
  String out; const uint8_t *s = (const uint8_t *)utf8.c_str(); size_t i = 0, n = utf8.length();
  while (i < n) {
    uint32_t cp; uint8_t c = s[i];
    if (c < 0x80) { cp = c; i += 1; }
    else if ((c & 0xE0) == 0xC0 && i + 1 < n) { cp = ((c & 0x1F) << 6) | (s[i + 1] & 0x3F); i += 2; }
    else if ((c & 0xF0) == 0xE0 && i + 2 < n) { cp = ((c & 0x0F) << 12) | ((s[i + 1] & 0x3F) << 6) | (s[i + 2] & 0x3F); i += 3; }
    else { cp = '?'; i += 1; }
    char b[5]; snprintf(b, sizeof(b), "%04X", (unsigned)(cp & 0xFFFF)); out += b;
  }
  return out;
}
String ucs2Decode(const String &s) {          // "002B0039..." -> "+9..." (ASCII part only)
  if (s.length() < 4 || s.length() % 4) return s;
  for (char c : s) if (!isxdigit(c)) return s;
  String o; for (size_t i = 0; i + 3 < s.length(); i += 4) { long v = strtol(s.substring(i, i + 4).c_str(), nullptr, 16); o += (v < 128) ? (char)v : '?'; }
  return o;
}
bool hasNonAscii(const String &s) { for (size_t i = 0; i < s.length(); i++) if ((uint8_t)s[i] >= 0x80) return true; return false; }

void sendSms(const String &num, const String &text) {
  if (!num.length()) return;
  Serial.printf("SMS -> %s : %s\n", num.c_str(), text.c_str());
  if (!gsmPresent) { Serial.println("  (GSM MISSING, SMS not sent)"); return; }
  if (hasNonAscii(text)) {
    qPush(J_CMD, "AT+CMGF=1");
    qPush(J_CMD, "AT+CSCS=\"UCS2\"");
    qPush(J_CMD, "AT+CSMP=17,167,0,8");
    qPush(J_SMSHEAD, "AT+CMGS=\"" + ucs2Hex(num) + "\"", 8000);
    qPush(J_SMSBODY, ucs2Hex(text), 60000);
    qPush(J_CMD, "AT+CSCS=\"GSM\"");
    qPush(J_CMD, "AT+CSMP=17,167,0,0");
  } else {
    qPush(J_CMD, "AT+CMGF=1");
    qPush(J_SMSHEAD, "AT+CMGS=\"" + num + "\"", 8000);
    qPush(J_SMSBODY, text, 60000);
  }
}
void dial(const String &num) {
  if (!gsmPresent || !num.length()) return;
  Serial.printf("CALL -> %s\n", num.c_str());
  qPush(J_DIAL, "ATD" + num + ";", 15000);
}

void handleCommandFrom(const String &cmd, const String &from);   // forward
void alarmAck(const String &by);

void gsmHandleLine(String line) {
  line.trim();
  if (!line.length()) return;
  if (gsmDiagPrint || gsmRawPrint) Serial.println("  GSM< " + printable(line));
  if (expectSmsBody) {           // the line after +CMT: is the SMS body
    expectSmsBody = false;
    if (line.length() >= 8 && line.length() % 4 == 0) { String d = ucs2Decode(line); if (d != line) line = d; }
    Serial.printf("SMS <- %s : %s\n", smsFrom.c_str(), line.c_str());
    handleCommandFrom(line, smsFrom);
    return;
  }
  if (line.startsWith("+CMT:")) {           // +CMT: "+9199...","","24/12/10,20:00:00+22"
    int a = line.indexOf('"'), b = line.indexOf('"', a + 1);
    smsFrom = (a >= 0 && b > a) ? ucs2Decode(line.substring(a + 1, b)) : "";
    expectSmsBody = true; return;
  }
  if (line.startsWith("+CCLK:")) {          // +CCLK: "24/12/10,20:15:33+22"
    int q = line.indexOf('"');
    if (q >= 0 && line.length() >= (unsigned)q + 18) {
      int yy = line.substring(q + 1, q + 3).toInt();
      int hh = line.substring(q + 10, q + 12).toInt(), mm = line.substring(q + 13, q + 15).toInt(), ss = line.substring(q + 16, q + 18).toInt();
      if (yy >= 24 && yy <= 60 && !S.demo) { setClock(hh * 60 + mm + ss / 60.0); if (!clockFromNet) Serial.println("Clock synced from network: " + hhmm(nowMin())); clockFromNet = true; }
    }
  }
  if (line.startsWith("+CSQ:")) gsmCsq = line.substring(6).toInt();
  if (line.startsWith("+CEREG:") || line.startsWith("+CREG:")) {
    int c = line.indexOf(','); int st = c > 0 ? line.substring(c + 1).toInt() : 0;
    gsmReg = (st == 1 || st == 5);
  }
  if (line.startsWith("+COPS:")) { int a = line.indexOf('"'), b = line.indexOf('"', a + 1); if (a > 0 && b > a) gsmOperator = line.substring(a + 1, b); }
  bool clccActive = false;
  if (line.startsWith("+CLCC:")) {               // +CLCC: 1,0,<stat>,0,0,...   stat 0 = talking
    int c1 = line.indexOf(','), c2 = line.indexOf(',', c1 + 1);
    if (c1 > 0 && c2 > c1) clccActive = line.substring(c1 + 1, c2).toInt() == 0 && line.substring(c2 + 1).toInt() == 0;
  }
  if (line.indexOf("VOICE CALL: BEGIN") >= 0 || line.startsWith("+COLP") || clccActive) {
    if (callActive && !callAnswered) { callAnswered = true; Serial.println("Call answered -> alarm acknowledged"); alarmAck("call answered"); qPush(J_CMD, "ATH"); }
  }
  if (line == "NO CARRIER" || line == "BUSY" || line == "NO ANSWER" || line.indexOf("VOICE CALL: END") >= 0) {
    if (callActive && !callAnswered) Serial.println("Call not picked up (" + line + ")");
    callActive = false;
  }
  if (line.startsWith("RING")) { /* incoming call: ignore */ }

  if (jobActive) {
    if (line == "OK") { if (cur.type == J_SMSBODY) Serial.println("  SMS sent"); if (cur.type == J_DIAL) dialOk = true; jobActive = false; }
    else if (line.indexOf("ERROR") >= 0) {
      Serial.println("  GSM error on: " + cur.data.substring(0, 30) + " -> " + line);
      if (cur.type == J_DIAL) { callActive = false; Serial.println("  CALL FAILED: this SIM/network may not allow voice (VoLTE). SMS alerts still go out."); }
      if (cur.type == J_SMSBODY) Serial.println("  SMS FAILED: check SIM balance / SMS pack / network");
      jobActive = false;
    }
    else if (cur.type == J_DIAL && (line == "NO CARRIER" || line == "BUSY")) jobActive = false;
  }
}

void gsmStartJob(const Job &j) {
  cur = j; jobActive = true; jobStart = millis();
  switch (j.type) {
    case J_CMD: case J_SMSHEAD: case J_RAW: gsm.print(j.data); gsm.print("\r"); break;
    case J_SMSBODY: gsm.print(j.data); gsm.write(0x1A); break;
    case J_DIAL: gsm.print(j.data); gsm.print("\r"); callActive = true; callAnswered = false; dialOk = false; callStart = millis(); clccAt = millis(); break;
  }
}

void gsmLoop() {
  // read bytes
  while (gsm.available()) {
    char c = gsm.read(); gsmRxBytes++;
    if (c == '\n') { gsmHandleLine(gsmLine); gsmLine = ""; }
    else if (c != '\r') {
      gsmLine += c;
      if (gsmLine == ">" || gsmLine == "> ") {   // SMS prompt
        if (jobActive && cur.type == J_SMSHEAD) jobActive = false;
        gsmLine = "";
      }
      if (gsmLine.length() > 300) gsmLine = "";
    }
  }
  unsigned long now = millis();
  // presence probe: the A7670C needs 10-20 s after power-on, so keep asking
  // (every 2 s for the first 40 s, then every 10 s forever)
  if (!gsmPresent) {
    unsigned long gap = now < 40000 ? 2000 : 10000;
    if (now - gsmProbeAt > gap) { gsmProbeAt = now; gsmProbeTries++; gsm.print("AT\r"); }
    if (!gsmMissingSaid && now > 40000) { gsmMissingSaid = true; Serial.println("GSM: MISSING (no answer to AT) - check 5V 2A supply, TX/RX, GND. Still retrying..."); }
    return;
  }
  if (jobActive && now - jobStart > cur.timeout) {
    if (cur.type == J_SMSHEAD) {                 // no ">" prompt: cancel and drop only this SMS body
      gsm.write(0x1B); Serial.println("  SMS prompt timeout");
      if (qHead != qTail && jobs[qHead].type == J_SMSBODY) qHead = (qHead + 1) % QN;
    }
    else if (cur.type == J_DIAL) { /* call keeps ringing; we hang up later */ }
    else Serial.println("  GSM timeout: " + cur.data.substring(0, 30));
    jobActive = false;
  }
  if (!jobActive && qHead != qTail) { Job j = jobs[qHead]; qHead = (qHead + 1) % QN; gsmStartJob(j); }
  // while our call rings: ask the modem every 3 s if it was picked up
  if (callActive && !callAnswered && dialOk && !jobActive && now - clccAt > 3000) { clccAt = now; qPush(J_CMD, "AT+CLCC", 3000); }
  // hang up an unanswered call after 40 s
  if (callActive && !callAnswered && now - callStart > 40000) { callActive = false; gsmCmd("ATH"); Serial.println("Call not answered, hung up"); }
  // registration every 60 s, clock every 10 min
  if (now - gsmRegAt > 60000) { gsmRegAt = now; gsmCmd("AT+CEREG?"); gsmCmd("AT+CSQ"); }
  if (now - gsmClockAt > 600000) { gsmClockAt = now; gsmCmd("AT+CCLK?"); }
}

void gsmInitSequence() {
  gsmCmd("ATE0"); gsmCmd("AT+CMEE=2");
  gsmCmd("AT+CMGF=1"); gsmCmd("AT+CSCS=\"GSM\"");
  gsmCmd("AT+CNMI=2,2,0,0,0");
  gsmCmd("AT+CTZU=1"); gsmCmd("AT+COLP=0"); gsmCmd("AT+CLIP=1");
  gsmCmd("AT+CPIN?"); gsmCmd("AT+CEREG?"); gsmCmd("AT+CSQ"); gsmCmd("AT+CCLK?");
}

void gsmBegin() {
  gsm.begin(gsmBaud, SERIAL_8N1, PIN_GSM_RX, PIN_GSM_TX);
  Serial.println("GSM: probing A7670C ...");
}

// The probe needs to see "OK": we wrap gsmHandleLine for the not-present state
void gsmProbeLine(const String &l) {
  if (gsmPresent) return;
  if (l == "OK" || l == "RDY" || l == "PB DONE" || l == "SMS DONE" || l.startsWith("*ATREADY")) {
    gsmPresent = true; gsmProbeTries = -1;
    Serial.println("GSM: A7670C found (" + l + ") after " + String(millis() / 1000) + " s");
    if (gsmMissingSaid) Serial.println("GSM: it was only slow to boot - OK now");
    gsmInitSequence();
  }
}

// ------------------------------------------------------------------ LoRa
bool loraOk = false;
unsigned long loraSendAt = 0, loraTxGuard = 0, houseSeenAt = 0;
uint32_t seq = 0;
void loraBegin() {
  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  LoRa.setPins(PIN_LORA_NSS, -1, -1);
  if (!LoRa.begin(LORA_FREQ)) { Serial.println("LoRa: MISSING"); return; }
  LoRa.setSyncWord(0x58); LoRa.setSpreadingFactor(10); LoRa.enableCrc();
  loraOk = true; Serial.println("LoRa: OK 433 MHz SF10 sync 0x58");
}

// ------------------------------------------------------------------ STATE
Risk tonight = GREEN, live = GREEN;
double dangerMinOfDay = -1;           // when DO is expected to hit 3 + margin (minute of day)
long verdictDay = -1;
double wakeAt = -1;                   // absolute totalMin of the wake-up alarm (night watch)
bool wakeFired = false;
long lastSunriseDay = -1;
double lastLiveRedAt = -1e9;          // totalMin
bool turnoverFlag = false; double turnoverAt = -1e9;
bool pumpFault = false;
String lastVerdictWhy = "";

// pump
enum PumpMode { P_AUTO, P_ON, P_OFF } pumpMode = P_AUTO;
bool pumpOn = false; double pumpOnSince = -1; String pumpWhy = "off";
long layerRunDay = -1; double layerRunStart = -1;
unsigned long noFlowSince = 0;
// 3-phase power, sensed through the aerator's water flow
bool power3 = false, powerKnown = false;
double powerOnAt = -1, powerOffAt = -1;            // totalMin of the last change
unsigned long flowYesSince = 0, flowNoSince = 0;

// history for turnover (one entry per step)
const int HN = 80;
float histTop[HN], histGap[HN]; int histN = 0, histI = 0;
// daily light + pH rise memory (7 days)
float daySun[7] = {0}, dayPhRise[7] = {0}; int dayCount = 0;
double todaySun = 0; float phAtSunrise = NAN, phMaxToday = NAN;

// alarm
struct Alarm {
  bool open = false; String reason; String smsText;
  int reminders = 0; int calls = 0; unsigned long nextAt = 0; bool toHelper = false;
} AL;

// ------------------------------------------------------------------ TEXTS (Kannada + English)
String T_red(const String &t)  { return S.kn ? "ಉಸಿರು: ಇಂದು ರಾತ್ರಿ ಅಪಾಯ! ಆಹಾರ ಬೇಡ. ಡೀಸೆಲ್ ಪಂಪ್ ಸಿದ್ಧ ಇಡಿ. ಸಮಯ " + t
                                        : "USIRU: DANGER tonight! No feed. Keep diesel pump ready. Time " + t; }
String T_yellow()   { return S.kn ? "ಉಸಿರು: ಇಂದು ರಾತ್ರಿ ಎಚ್ಚರ. ಅರ್ಧ ಆಹಾರ ಮಾತ್ರ ಕೊಡಿ."
                                  : "USIRU: Careful tonight. Give only half feed."; }
String T_wake()     { return S.kn ? "ಉಸಿರು: ಕೆರೆಯಲ್ಲಿ ಉಸಿರು ಕಡಿಮೆ! ಈಗಲೇ ಏರೇಟರ್ ಅಥವಾ ಡೀಸೆಲ್ ಪಂಪ್ ಹಾಕಿ"
                                  : "USIRU: Oxygen low in pond! Start aerator or diesel pump NOW"; }
String T_turn()     { return S.kn ? "ಉಸಿರು: ಕೆರೆ ನೀರು ತಿರುಗಿದೆ! ಆಮ್ಲಜನಕ ಕುಸಿಯಬಹುದು. ಪಂಪ್ ಹಾಕಿ"
                                  : "USIRU: Pond turned over! Oxygen may crash. Start pump"; }
String T_fault()    { return S.kn ? "ಉಸಿರು: ಪಂಪ್ ನೀರು ಎತ್ತುತ್ತಿಲ್ಲ! ವಿದ್ಯುತ್ ಅಥವಾ ಪಂಪ್ ನೋಡಿ"
                                  : "USIRU: PUMP_FAULT no water flow! Check power or pump"; }
String T_live(float d) { return S.kn ? "ಉಸಿರು: ಆಮ್ಲಜನಕ ತುಂಬಾ ಕಡಿಮೆ " + String(d, 1) + "! ಈಗಲೇ ಏರೇಟರ್ ಹಾಕಿ"
                                     : "USIRU: Oxygen very low " + String(d, 1) + " mg/L! Start aerator now"; }
String T_remind()   { return S.kn ? "ಉಸಿರು: ಎಚ್ಚರಿಕೆ ಇನ್ನೂ ಇದೆ! ನೋಡಿದ ಮೇಲೆ OK ಎಂದು ಉತ್ತರಿಸಿ"
                                  : "USIRU: Alarm still open! Reply OK when you have seen it"; }
String T_powerOff(const String &t) {
  return S.kn ? String("ಉಸಿರು: ಕರೆಂಟ್ ಹೋಗಿದೆ, ಏರೇಟರ್ ನಿಂತಿದೆ! ") + (t.length() ? "ಅಪಾಯ " + t + ". " : "") + "ಡೀಸೆಲ್ ಪಂಪ್ ಸಿದ್ಧ"      // <= 70 chars (UCS2 SMS limit)
              : String("USIRU: 3-phase power OFF, aerator stopped! ") + (t.length() ? "Danger at " + t + ". " : "") + "Keep the diesel pump ready"; }
String T_powerBack() { return S.kn ? "ಉಸಿರು: ಕರೆಂಟ್ ಬಂದಿದೆ, ಏರೇಟರ್ ಓಡುತ್ತಿದೆ"
                                   : "USIRU: 3-phase power is back, aerator running"; }
String T_test()     { return S.kn ? "ಉಸಿರು: ಪರೀಕ್ಷಾ ಸಂದೇಶ. OK ಎಂದು ಉತ್ತರಿಸಿ"
                                  : "USIRU: Test message. Reply OK"; }

// ------------------------------------------------------------------ ALARMS
void openAlarm(const String &reason, const String &sms) {
  Serial.println("ALARM OPEN: " + reason);
  AL.open = true; AL.reason = reason; AL.smsText = sms;
  AL.reminders = 0; AL.calls = 0; AL.toHelper = false;
  sendSms(S.owner, sms);
  if (S.helper.length()) sendSms(S.helper, sms);
  unsigned long n = millis();
  AL.nextAt = n + (S.calls ? 20000UL : (S.demo ? 30000UL : 300000UL));
  if (S.calls) { dial(S.owner); AL.calls = 1; AL.nextAt = n + 180000UL; }
}
void alarmAck(const String &by) {
  if (!AL.open) return;
  AL.open = false;
  Serial.println("ALARM acknowledged by " + by);
  digitalWrite(PIN_BUZZER, LOW);
}
void alarmLoop() {
  static unsigned long chirpAt = 0;
  unsigned long now = millis();
  if (!AL.open) return;
  // pond buzzer chirp: 120 ms every 1.5 s
  unsigned long ph = (now - chirpAt);
  if (ph >= 1500) chirpAt = now;
  digitalWrite(PIN_BUZZER, (now - chirpAt) < 120 ? HIGH : LOW);
  if (now < AL.nextAt) return;
  if (S.calls) {
    if (AL.calls < 12 && !callActive) {
      AL.toHelper = !AL.toHelper;
      String who = (AL.toHelper && S.helper.length()) ? S.helper : S.owner;
      dial(who); AL.calls++;
    }
    AL.nextAt = now + 180000UL;
  } else {
    if (AL.reminders < 4) {
      AL.toHelper = !AL.toHelper;
      String who = (AL.toHelper && S.helper.length()) ? S.helper : S.owner;
      sendSms(who, T_remind()); AL.reminders++;
    }
    AL.nextAt = now + (S.demo ? 30000UL : 300000UL);   // alarm stays open until acknowledged
  }
}

// ------------------------------------------------------------------ BRAIN: each step
double lastPh = NAN;
void dailyRollover() {           // at sunrise
  model.sunrise();
  // remember yesterday's sunshine + pH rise
  for (int i = 6; i > 0; i--) { daySun[i] = daySun[i - 1]; dayPhRise[i] = dayPhRise[i - 1]; }
  daySun[0] = todaySun;
  dayPhRise[0] = (!isnan(phMaxToday) && !isnan(phAtSunrise)) ? phMaxToday - phAtSunrise : 0;
  if (dayCount < 7) dayCount++;
  todaySun = 0; phAtSunrise = phValid() ? R.ph : NAN; phMaxToday = phAtSunrise;
  wakeAt = -1; wakeFired = false;
  Serial.println("Sunrise: last night rate " + String(model.lastNightRate, 2) + " mg/L/h");
}
float avgOf(float *a, int n) { if (n <= 0) return 0; float s = 0; for (int i = 0; i < n; i++) s += a[i]; return s / n; }

void runVerdict(bool manual) {
  double now = nowMin();
  float T = surfaceT();
  double nr = model.expectedNightRate(T);
  double danger;
  double dawn = usiruProject(model.DO, now, S.sunset, S.sunrise, model.dayRate, nr, T, PRESSURE_HPA, 3.0 + S.margin, &danger);
  Risk v = dawn < 3.0 ? RED : (dawn < 4.0 ? YELLOW : GREEN);
  String why = "dawn DO " + String(dawn, 1);
  int raise = 0;
  // cloudy day: today's light < 50% of the 7-day average
  float avgSun = avgOf(daySun, dayCount);
  if (dayCount >= 1 && avgSun > 0 && todaySun < 0.5 * avgSun) { raise = 1; why += ", cloudy"; }
  // algae crash: sunny (>= 80% avg) but pH rose < 40% of normal
  float avgRise = avgOf(dayPhRise, dayCount);
  float riseToday = (!isnan(phMaxToday) && !isnan(phAtSunrise)) ? phMaxToday - phAtSunrise : NAN;
  if (dayCount >= 1 && avgSun > 0 && todaySun >= 0.8 * avgSun && avgRise > 0.1 && !isnan(riseToday) && riseToday < 0.4 * avgRise) { raise = 1; why += ", algae crash"; }
  if (lowWater()) { raise = 1; why += ", low water"; }
  if (!isnan(R.top) ? R.top >= 32 : (!isnan(R.bottom) && R.bottom >= 31)) { raise = 1; why += ", hot water"; }
  if (raise && v < RED) v = (Risk)(v + 1);
  tonight = v; lastVerdictWhy = why;
  dangerMinOfDay = danger >= 0 ? fmod(now + danger, 1440.0) : -1;
  if (tonight == RED && dangerMinOfDay < 0) dangerMinOfDay = S.sunrise;   // raised to RED: worst at dawn
  Serial.printf("VERDICT %s (%s) danger %s\n", RISK_TXT[tonight], why.c_str(), dangerMinOfDay >= 0 ? hhmm(dangerMinOfDay).c_str() : "none");
  if (tonight == RED) openAlarm("verdict RED", T_red(dangerMinOfDay >= 0 ? hhmm(dangerMinOfDay) : "--:--"));
  else if (tonight == YELLOW) { sendSms(S.owner, T_yellow()); if (S.helper.length()) sendSms(S.helper, T_yellow()); }
  (void)manual;
}

void stepBrain() {
  double now = nowMin(), tot = totalMin();
  long day = dayNo();
  bool night = isNightAt(now);
  float T = surfaceT();
  double dtH = 5.0 / 60.0;

  // sunrise rollover (once a day)
  if (!night && now >= S.sunrise && lastSunriseDay != day) { if (lastSunriseDay >= 0) dailyRollover(); lastSunriseDay = day; if (isnan(phAtSunrise) && phValid()) phAtSunrise = R.ph; }

  // model step
  // a real pond changes pH by ~0.1-0.3 per hour. A jump of > 0.4 in one 5-min step means the probe was
  // lifted out / moved / dipped in something else: skip that step instead of "seeing" an oxygen crash.
  static float lastStepPh = NAN;
  float phUse = phValid() ? R.ph : -1;
  if (phUse > 0 && !isnan(lastStepPh) && fabs(phUse - lastStepPh) > 0.4) {
    Serial.printf("pH jumped %.2f -> %.2f in one step: probe moved? (ignored for the oxygen model)\n", lastStepPh, phUse);
    lastStepPh = phUse; phUse = -1;
  } else if (phUse > 0) lastStepPh = phUse;
  model.step(phUse, T, R.ldrOk ? R.light : 0, aerating(), dtH, PRESSURE_HPA, S.alk, night);
  if (!night && R.ldrOk) todaySun += R.light * dtH;
  if (phValid() && !night) { if (isnan(phMaxToday) || R.ph > phMaxToday) phMaxToday = R.ph; }

  // live risk
  live = model.DO < 3.0 ? RED : (model.DO < 4.0 ? YELLOW : GREEN);
  if (live == RED && tot - lastLiveRedAt >= 120) { lastLiveRedAt = tot; openAlarm("live RED", T_live(model.DO)); }

  // verdict once a day at window end - 45 min (latest 16:45)
  double vAt = min((double)S.winEnd - 45, 16 * 60 + 45.0);
  if (verdictDay != day && now >= vAt && now < vAt + 60) { verdictDay = day; runVerdict(false); }

  // night watch
  if (night) {
    double dmin;
    double nr = max(model.nightRate, 0.05);
    usiruProject(model.DO, now, S.sunset, S.sunrise, 0, nr, T, PRESSURE_HPA, 3.0 + S.margin, &dmin);
    if (dmin >= 0) {
      double cand = tot + dmin - 30;
      if (wakeAt < 0 || cand < wakeAt) wakeAt = cand;        // may only move EARLIER
      dangerMinOfDay = fmod(now + dmin, 1440.0);
    }
    if (wakeAt >= 0 && !wakeFired && tot >= wakeAt) { wakeFired = true; openAlarm("night wake-up", T_wake()); }
  }

  // turnover detection
  histTop[histI] = isnan(R.top) ? NAN : R.top;
  histGap[histI] = layerGapOk() ? layerGap() : NAN;
  histI = (histI + 1) % HN; if (histN < HN) histN++;
  if (layerGapOk() && histN > 4) {
    float maxGap = -99; int look = min(histN, 72);           // 6 h = 72 steps
    for (int k = 1; k <= look; k++) { float g = histGap[(histI - k + HN) % HN]; if (!isnan(g) && g > maxGap) maxGap = g; }
    int back = S.demo ? 3 : 12;                              // 3 steps (demo) or 1 h
    float need = S.demo ? 1.0 : 1.5;
    float old = (histN > back) ? histTop[(histI - 1 - back + HN) % HN] : NAN;
    bool drop = !isnan(old) && (old - R.top) >= need;
    if (maxGap >= 1.5 && layerGap() < 0.5 && drop && tot - turnoverAt > 360) {
      turnoverAt = tot; turnoverFlag = true;
      openAlarm("turnover", T_turn());
    }
  }
  if (turnoverFlag && tot - turnoverAt > 180) turnoverFlag = false;
}

// ------------------------------------------------------------------ PUMP
void setPump(bool on, const String &why) {
  if (on != pumpOn) {
    Serial.println(String("PUMP ") + (on ? "ON (" : "OFF (") + why + ")");
    pumpOnSince = on ? totalMin() : -1;
    noFlowSince = 0; pumpFault = on ? pumpFault : false;
  }
  pumpOn = on; pumpWhy = why;
  digitalWrite(PIN_PUMP, on ? HIGH : LOW);
}
bool aerating() { return S.powerSense ? (pumpOn && power3) : pumpOn; }
bool powerNow() { return S.powerSense ? power3 : inWindow(nowMin()); }
double round5(double m) { return fmod(floor(m / 5.0 + 0.5) * 5.0, 1440.0); }

void powerChanged(bool on) {
  double now = nowMin(), tot = totalMin();
  power3 = on; powerKnown = true;
  if (on) {
    Serial.println("3-PHASE POWER ON at " + hhmm(now) + "  (aerator running, water flowing)");
    powerOnAt = tot;
    bool wasFault = pumpFault; pumpFault = false;
    if (wasFault || AL.open || live >= YELLOW || (isNightAt(now) && tonight == RED)) {   // only when it matters
      sendSms(S.owner, T_powerBack()); if (S.helper.length()) sendSms(S.helper, T_powerBack());
    }
  } else {
    double ran = powerOnAt >= 0 ? tot - powerOnAt : 0;
    powerOffAt = tot;
    Serial.println("3-PHASE POWER OFF at " + hhmm(now) + "  (no water flow; it was on " + String((int)ran) + " min)");
    // a run of 4 h or more is a real power slot: remember it as the usual window
    if (powerOnAt >= 0 && ran >= 240) {
      S.winStart = (int)round5(fmod(powerOnAt, 1440.0)); S.winEnd = (int)round5(now); saveSettings();
      Serial.println("Power slot learned: " + hhmm(S.winStart) + "-" + hhmm(S.winEnd) + " (tomorrow's plan uses it)");
    }
    // tonight's plan must go out before the night: send it now if it has not gone yet
    if (verdictDay != dayNo() && !isNightAt(now) && now >= 11 * 60) { verdictDay = dayNo(); runVerdict(false); }
    // risky day: the farmer must know the aerator just stopped
    if (tonight != GREEN || live >= YELLOW) {
      pumpFault = true;
      openAlarm("3-phase OFF", T_powerOff(dangerMinOfDay >= 0 ? hhmm(dangerMinOfDay) : String("")));
    }
  }
}

void powerLoop() {
  if (!S.powerSense || !pumpOn) return;            // PUMPS OFF: we cannot see the power, keep last state
  unsigned long ms = millis();
  bool flowing = S.flowCheck ? (R.flowHz > 1.0) : inWindow(nowMin());   // no flow sensor -> use the schedule
  if (flowing) { flowNoSince = 0; if (!flowYesSince) flowYesSince = ms; }
  else { flowYesSince = 0; if (!flowNoSince) flowNoSince = ms; }
  unsigned long onMs = S.demo ? 2000UL : 10000UL, offMs = S.demo ? 4000UL : 60000UL;
  if (!power3 && flowYesSince && ms - flowYesSince >= onMs) powerChanged(true);
  else if (power3 && flowNoSince && ms - flowNoSince >= offMs) powerChanged(false);
  else if (!powerKnown && flowNoSince && ms - flowNoSince >= offMs) { powerKnown = true; Serial.println("3-phase: OFF (no water flow)"); }
}

void pumpLoop() {
  double now = nowMin(), tot = totalMin(); long day = dayNo();
  if (S.powerSense) {                              // aerator stays switched on; flow tells us about the power
    if (pumpMode == P_OFF) setPump(false, "manual OFF");
    else setPump(true, power3 ? "running on 3-phase" : "on, waiting for 3-phase");
    powerLoop();
    return;
  }
  if (pumpMode == P_ON) { setPump(true, "manual ON"); }
  else if (pumpMode == P_OFF) { setPump(false, "manual OFF"); }
  else {
    bool want = false; String why = "";
    if (inWindow(now)) {
      double sat = usiruDoSat(surfaceT(), PRESSURE_HPA);
      if (model.DO >= 0 && model.DO < 0.9 * sat) { want = true; why = "DO<90%sat"; }
      if (live >= YELLOW) { want = true; why = "live risk"; }
      if (turnoverFlag) { want = true; why = "turnover"; }
      // layered pond 12:00-17:00: run 30 min once a day
      if (layerGapOk() && layerGap() >= 1.5 && now >= 12 * 60 && now < 17 * 60 && layerRunDay != day) { layerRunDay = day; layerRunStart = tot; }
      if (layerRunStart >= 0 && tot - layerRunStart < 30) { want = true; why = "mix layers"; }
      if (tonight != GREEN && now >= S.winEnd - 60) { want = true; why = "pre-aerate"; }
    }
    // minimum run 15 min
    if (!want && pumpOn && pumpOnSince >= 0 && tot - pumpOnSince < 15) { want = true; why = "min run"; }
    setPump(want, want ? why : "auto off");
  }
  // pump fault: ON but no flow for 2 min (4 s demo)
  if (pumpOn && S.flowCheck) {
    if (R.flowHz > 1.0) noFlowSince = 0;
    else if (noFlowSince == 0) noFlowSince = millis();
    unsigned long lim = S.demo ? 4000UL : 120000UL;
    if (noFlowSince && millis() - noFlowSince > lim && !pumpFault) {
      pumpFault = true; openAlarm("PUMP_FAULT", T_fault());
    }
  }
}

// ------------------------------------------------------------------ LoRa packets
int flags() {
  int f = 0;
  if (pumpFault) f |= 1;
  if (lowWater()) f |= 2;
  if (turnoverFlag) f |= 4;
  if (!gsmPresent || !gsmReg) f |= 8;
  if (powerNow()) f |= 16;                          // 3-phase power present (sensed by flow)
  return f;
}
String buildPacket() {
  return "U8," + String(seq) + "," + String((int)tonight) + "," + String((int)live) + "," + String(AL.open ? 1 : 0) + "," +
         String((int)round(max(model.DO, 0.0) * 10)) + "," + String(dangerMinOfDay >= 0 ? (int)dangerMinOfDay : -1) + "," +
         String(flags()) + "," + hhmm(nowMin());
}
void loraLoop() {
  if (!loraOk) return;
  unsigned long now = millis();
  if (now >= loraTxGuard) {
    int sz = LoRa.parsePacket();
    if (sz) {
      String p; while (LoRa.available()) p += (char)LoRa.read();
      Serial.printf("LoRa <- %s (RSSI %d)\n", p.c_str(), LoRa.packetRssi());
      if (p.startsWith("U8A")) alarmAck("house button");
      else if (p.startsWith("U8H")) houseSeenAt = now;
    }
  }
  unsigned long iv = S.demo ? 3000UL : 60000UL;
  if (now - loraSendAt >= iv && now >= loraTxGuard) {
    loraSendAt = now; seq++;
    String p = buildPacket();
    LoRa.beginPacket(); LoRa.print(p); LoRa.endPacket(true);   // async, no blocking
    loraTxGuard = now + 700;                                   // SF10 airtime ~ 0.5 s
    Serial.println("LoRa -> " + p);
  }
}

// ------------------------------------------------------------------ WiFi / Web / OTA
bool staOk = false; unsigned long wifiCheckAt = 0;
String otaStatus = "";

void otaFromInternet() {
  if (WiFi.status() != WL_CONNECTED) { otaStatus = "No internet WiFi. Use WIFI <ssid> <pass> first."; Serial.println(otaStatus); return; }
  Serial.println("Internet OTA from " + S.otaUrl);
  WiFiClientSecure client; client.setInsecure();
  httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(true);
  t_httpUpdate_return r = httpUpdate.update(client, S.otaUrl);
  if (r == HTTP_UPDATE_FAILED) otaStatus = "OTA failed: " + httpUpdate.getLastErrorString();
  else if (r == HTTP_UPDATE_NO_UPDATES) otaStatus = "No update";
  else otaStatus = "OTA ok, rebooting";
  Serial.println(otaStatus);
}

const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="kn"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>USIRU Pond</title>
<style>body{margin:0;font-family:"Noto Sans Kannada","Nirmala UI",system-ui,sans-serif;background:#0b1622;color:#e6f0f7}
header{padding:12px 16px;background:#10263a;display:flex;justify-content:space-between;align-items:center}
h1{font-size:18px;margin:0}main{padding:12px;max-width:760px;margin:auto}
.card{background:#132e45;border-radius:12px;padding:12px;margin:10px 0}.big{font-size:40px;font-weight:700}
.g{color:#3ddc84}.y{color:#ffcc33}.r{color:#ff5c5c}.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:8px}
.k{font-size:12px;opacity:.7}.v{font-size:20px;font-weight:600}button,input{font:inherit;padding:8px 12px;border-radius:8px;border:0;margin:3px}
button{background:#1f6feb;color:#fff}button.alt{background:#2b4257}pre{white-space:pre-wrap;font-size:12px;background:#0a1a28;padding:8px;border-radius:8px;max-height:240px;overflow:auto}
a{color:#7cc4ff}</style></head><body>
<header><h1>ಉಸಿರು · ಕೆರೆ ಘಟಕ</h1><button class="alt" onclick="kn=!kn;draw()">ಕನ್ನಡ / EN</button></header><main>
<div class="card"><div class="k" id="lNow">ಈಗಿನ ಆಮ್ಲಜನಕ</div><div class="big" id="do">--</div><div id="risk"></div></div>
<div class="grid" id="tiles"></div>
<div class="card"><b id="lCmd">ಆದೇಶ (command)</b><br>
<input id="c" placeholder="STATUS, DIAG, DEMO ON, PUMPS ON..." size="26"><button onclick="send()">Send</button><br>
<button class="alt" onclick="q('OK')">OK</button><button class="alt" onclick="q('PUMPS AUTO')">PUMPS AUTO</button>
<button class="alt" onclick="q('VERDICT')">VERDICT</button><button class="alt" onclick="q('DIAG')">DIAG</button>
<button class="alt" onclick="q('DEMO ON')">DEMO ON</button><button class="alt" onclick="q('DEMO OFF')">DEMO OFF</button>
<pre id="out"></pre></div>
<div class="card"><b>OTA</b> · <a href="/update">/update</a> (upload .bin) · <button class="alt" onclick="q('OTA')">Internet OTA</button></div>
<div class="k">USIRU pond unit · <span id="ver"></span></div></main>
<script>
let kn=true,S={};const RK=[["ಸುರಕ್ಷಿತ","GREEN","g"],["ಎಚ್ಚರ","YELLOW","y"],["ಅಪಾಯ","RED","r"]];
function t(a,b){return kn?a:b}
function tile(k,v){return '<div class="card"><div class="k">'+k+'</div><div class="v">'+v+'</div></div>'}
function draw(){if(!S.time)return;document.getElementById('do').textContent=S.do.toFixed(1)+' mg/L';
const L=RK[S.live],N=RK[S.tonight];document.getElementById('risk').innerHTML='<span class="'+L[2]+'">'+t('ಈಗ: '+L[0],'Now: '+L[1])+'</span> · <span class="'+N[2]+'">'+t('ಇಂದು ರಾತ್ರಿ: '+N[0],'Tonight: '+N[1])+'</span>'+(S.alarm?' · <b class="r">'+t('ಎಚ್ಚರಿಕೆ!','ALARM!')+'</b>':'');
document.getElementById('lNow').textContent=t('ಈಗಿನ ಆಮ್ಲಜನಕ (ಅಂದಾಜು)','Oxygen now (estimate)');
document.getElementById('tiles').innerHTML=tile(t('ಸಮಯ','Time'),S.time)+tile(t('ಅಪಾಯದ ಸಮಯ','Danger time'),S.danger||'--')+tile(t('ಮೇಲ್ಮೈ ತಾಪ','Top temp'),S.top)+tile(t('ತಳದ ತಾಪ','Bottom temp'),S.bottom)
+tile('pH',S.ph)+tile(t('ಬೆಳಕು','Light'),S.light+'%')+tile(t('ನೀರಿನ ಮಟ್ಟ','Water level'),S.level+'%')+tile(t('ಪಂಪ್','Pump'),(S.pump?t('ಚಾಲೂ','ON'):t('ಬಂದ್','OFF'))+' · '+S.pumpWhy)
+tile(t('ನೀರಿನ ಹರಿವು','Flow'),S.flow+' Hz')+tile('GSM',S.gsm)+tile('LoRa',S.lora)+tile('WiFi',S.wifi);document.getElementById('ver').textContent=S.ver}
async function poll(){try{S=await (await fetch('/api/status')).json();draw()}catch(e){}}
async function q(c){const r=await fetch('/api/cmd?c='+encodeURIComponent(c));document.getElementById('out').textContent=await r.text();poll()}
function send(){q(document.getElementById('c').value)}
poll();setInterval(poll,2000)</script></body></html>)HTML";

const char UPDATE_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>USIRU OTA</title><style>body{font-family:system-ui;background:#0b1622;color:#e6f0f7;padding:20px}button,input{font:inherit;padding:8px}</style></head><body>
<h2>USIRU firmware update (OTA)</h2><p>Arduino IDE: Sketch &gt; Export Compiled Binary, then pick the <b>.ino.bin</b> file here.</p>
<form method="POST" action="/update" enctype="multipart/form-data"><input type="file" name="fw" accept=".bin"><button>Upload &amp; flash</button></form>
<p><a href="/" style="color:#7cc4ff">back</a></p></body></html>)HTML";

String statusJson();
String handleCommand(String cmd, const String &from);

bool needAuth() {
  if (!web.authenticate(WEB_USER, WEB_PASS)) { web.requestAuthentication(); return true; }
  return false;
}

void webBegin() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // low radio power: still ~10 m of range, much smaller current
                                        // spikes, so a weak 5 V / 3.3 V supply does not brown out
  Serial.printf("Hotspot: %s / %s  ->  http://%s\n", AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
  if (S.wifiSsid.length()) { WiFi.begin(S.wifiSsid.c_str(), S.wifiPass.c_str()); Serial.println("WiFi: joining " + S.wifiSsid); }
  web.on("/", []() { web.send_P(200, "text/html; charset=utf-8", PAGE); });
  web.on("/api/status", []() { web.sendHeader("Access-Control-Allow-Origin", "*"); web.send(200, "application/json", statusJson()); });
  web.on("/api/cmd", []() {
    if (needAuth()) return;
    String r = handleCommand(web.arg("c"), "web");
    web.sendHeader("Access-Control-Allow-Origin", "*");
    web.send(200, "text/plain; charset=utf-8", r);
  });
  web.on("/update", HTTP_GET, []() { if (needAuth()) return; web.send_P(200, "text/html", UPDATE_PAGE); });
  web.on("/update", HTTP_POST, []() {
    bool ok = !Update.hasError();
    web.send(200, "text/plain", ok ? "Update OK. Rebooting..." : "Update FAILED");
    delay(500); if (ok) ESP.restart();
  }, []() {
    HTTPUpload &u = web.upload();
    if (u.status == UPLOAD_FILE_START) {
      if (!web.authenticate(WEB_USER, WEB_PASS)) return;
      Serial.println("Web OTA: " + u.filename); digitalWrite(PIN_PUMP, LOW);
      if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
    } else if (u.status == UPLOAD_FILE_WRITE) {
      if (Update.write(u.buf, u.currentSize) != u.currentSize) Update.printError(Serial);
    } else if (u.status == UPLOAD_FILE_END) {
      if (Update.end(true)) Serial.printf("Web OTA done: %u bytes\n", u.totalSize); else Update.printError(Serial);
    }
  });
  web.onNotFound([]() { web.send(404, "text/plain", "not found"); });
  web.begin();

  ArduinoOTA.setHostname(OTA_HOST);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() { digitalWrite(PIN_PUMP, LOW); Serial.println("ArduinoOTA start"); if (lcd) { lcd->clear(); lcd->print("OTA update..."); } });
  ArduinoOTA.onEnd([]() { Serial.println("ArduinoOTA done"); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("ArduinoOTA error %u\n", e); });
  ArduinoOTA.begin();
  MDNS.begin(OTA_HOST);
  MDNS.addService("http", "tcp", 80);
}

// ------------------------------------------------------------------ CLOUD (live website)
// The HTTPS post runs in its own task on core 0, so loop() never waits for the internet.
String statusJson();
static char cloudBuf[1400];
static volatile bool cloudPending = false;
static volatile int cloudLastCode = 0;
static unsigned long cloudAt = 0, cloudSentOk = 0;
static int cloudSig = -1;
portMUX_TYPE cloudMux = portMUX_INITIALIZER_UNLOCKED;

void cloudTask(void *) {
  static char local[1400];
  for (;;) {
    if (cloudPending) {
      portENTER_CRITICAL(&cloudMux); strncpy(local, cloudBuf, sizeof(local)); local[sizeof(local) - 1] = 0; cloudPending = false; portEXIT_CRITICAL(&cloudMux);
      if (WiFi.status() == WL_CONNECTED && S.cloudUrl.length() > 8) {
        WiFiClientSecure tls; tls.setInsecure();
        HTTPClient http; http.setTimeout(6000); http.setConnectTimeout(5000);
        if (http.begin(tls, S.cloudUrl)) {
          http.addHeader("Content-Type", "application/json");
          int code = http.POST((uint8_t *)local, strlen(local));
          cloudLastCode = code; if (code == 200) cloudSentOk = millis();
          http.end();
        } else cloudLastCode = -100;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void cloudBegin() { xTaskCreatePinnedToCore(cloudTask, "cloud", 8192, nullptr, 1, nullptr, 0); }

String cloudState() {
  if (S.cloudUrl.length() <= 8) return "off";
  if (!staOk) return "no internet WiFi";
  if (cloudSentOk && millis() - cloudSentOk < 300000UL) return "ok";
  return cloudLastCode ? "error " + String(cloudLastCode) : "waiting";
}


void cloudLoop() {
  if (!staOk || S.cloudUrl.length() <= 8 || cloudPending) return;
  unsigned long now = millis();
  int sig = (int)live * 100 + (int)tonight * 10 + (AL.open ? 4 : 0) + (pumpOn ? 1 : 0);
  unsigned long every = S.demo ? 20000UL : 120000UL;           // keep inside the free relay's limits
  bool changed = sig != cloudSig && now - cloudAt > 10000UL;    // send at once when the verdict/pump/alarm changes
  if (cloudAt && !changed && now - cloudAt < every) return;
  cloudAt = now; cloudSig = sig;
  String j = statusJson();
  portENTER_CRITICAL(&cloudMux); strncpy(cloudBuf, j.c_str(), sizeof(cloudBuf)); cloudBuf[sizeof(cloudBuf) - 1] = 0; cloudPending = true; portEXIT_CRITICAL(&cloudMux);
}

void wifiLoop() {
  web.handleClient();
  ArduinoOTA.handle();
  if (millis() - wifiCheckAt > 5000) {
    wifiCheckAt = millis();
    bool ok = WiFi.status() == WL_CONNECTED;
    if (ok && !staOk) Serial.println("WiFi: connected, IP " + WiFi.localIP().toString() + "  (http://" OTA_HOST ".local)");
    staOk = ok;
  }
}

// ------------------------------------------------------------------ STATUS / DIAG
String fmt(float v, int d) { return isnan(v) ? String("--") : String(v, d); }
String statusJson() {
  String j = "{";
  j += "\"ver\":\"" FW_VERSION "\",";
  j += "\"time\":\"" + hhmm(nowMin()) + "\",\"demo\":" + String(S.demo ? 1 : 0) + ",";
  j += "\"do\":" + String(max(model.DO, 0.0), 2) + ",\"sat\":" + String(usiruDoSat(surfaceT(), PRESSURE_HPA), 2) + ",";
  j += "\"live\":" + String((int)live) + ",\"tonight\":" + String((int)tonight) + ",\"alarm\":" + String(AL.open ? 1 : 0) + ",";
  j += "\"alarmWhy\":\"" + AL.reason + "\",\"danger\":\"" + (dangerMinOfDay >= 0 ? hhmm(dangerMinOfDay) : String("")) + "\",";
  j += "\"top\":\"" + fmt(R.top, 1) + "\",\"bottom\":\"" + fmt(R.bottom, 1) + "\",\"ph\":\"" + fmt(R.ph, 2) + "\",";
  j += "\"light\":\"" + fmt(R.light, 0) + "\",\"level\":\"" + fmt(R.level, 0) + "\",\"flow\":\"" + String(R.flowHz, 1) + "\",";
  j += "\"power3\":" + String(powerNow() ? 1 : 0) + ",";
  j += "\"pump\":" + String(pumpOn ? 1 : 0) + ",\"pumpWhy\":\"" + pumpWhy + "\",\"flags\":" + String(flags()) + ",";
  j += "\"gsm\":\"" + String(gsmPresent ? (gsmReg ? "OK" : "no network") : "MISSING") + "\",";
  j += "\"lora\":\"" + String(loraOk ? "OK" : "MISSING") + "\",";
  j += "\"wifi\":\"" + String(staOk ? WiFi.localIP().toString() : String("hotspot only")) + "\",";
  j += "\"kcal\":" + String(model.kcal, 2) + ",\"nightRate\":" + String(model.nightRate, 2) + ",\"lastNightRate\":" + String(model.lastNightRate, 2) + ",";
  j += "\"fallback\":" + String(model.usedFallback ? 1 : 0) + ",";
  j += "\"dev\":\"pond\",\"up\":" + String(millis() / 1000) + ",\"cloud\":\"" + cloudState() + "\"";
  j += "}";
  return j;
}

String statusText() {
  String s;
  s += String(FW_VERSION) + "  time " + hhmm(nowMin()) + (S.demo ? " (DEMO 60x)" : "") + (clockFromNet ? " net" : "") + "\n";
  s += "DO " + String(model.DO, 2) + " mg/L (sat " + String(usiruDoSat(surfaceT(), PRESSURE_HPA), 2) + ")" + (model.usedFallback ? " [pH fallback]" : "") + "\n";
  s += "Live " + String(RISK_TXT[live]) + "  Tonight " + RISK_TXT[tonight] + " (" + lastVerdictWhy + ")  danger " + (dangerMinOfDay >= 0 ? hhmm(dangerMinOfDay) : String("none")) + "\n";
  s += (R.dsCount == 1 ? String("Water ") + fmt(R.bottom, 1) + " (bottom probe)" : "Top " + fmt(R.top, 1) + " Bottom " + fmt(R.bottom, 1)) + "  pH " + fmt(R.ph, 2) + "  light " + fmt(R.light, 0) + "%  level " + fmt(R.level, 0) + "%  flow " + String(R.flowHz, 1) + "Hz\n";
  s += "Pump " + String(pumpOn ? "ON" : "OFF") + " (" + pumpWhy + ") mode " + (pumpMode == P_AUTO ? "AUTO" : pumpMode == P_ON ? "ON" : "OFF") + "  usual slot " + hhmm(S.winStart) + "-" + hhmm(S.winEnd) + "\n";
  if (S.powerSense) s += "3-phase power " + String(!powerKnown ? "unknown yet" : (power3 ? "ON" : "OFF"))
       + (power3 && powerOnAt >= 0 ? " since " + hhmm(fmod(powerOnAt, 1440)) : (!power3 && powerOffAt >= 0 ? " since " + hhmm(fmod(powerOffAt, 1440)) : String("")))
       + "  (sensed by water flow" + (S.flowCheck ? "" : ", flow check OFF -> using the slot times") + ")\n";
  else s += "Power sense OFF: pump follows the slot " + hhmm(S.winStart) + "-" + hhmm(S.winEnd) + "\n";
  s += "Alarm " + (AL.open ? String("OPEN: ") + AL.reason : String("none")) + "  wake " + (wakeAt >= 0 ? hhmm(fmod(wakeAt, 1440)) : String("--")) + "\n";
  s += "kcal " + String(model.kcal, 2) + "  night rate " + String(model.nightRate, 2) + "  last night " + String(model.lastNightRate, 2) + "\n";
  s += "SIM " SIM_NUMBER "  Owner " + S.owner + "  Helper " + S.helper + "  Officer " + S.officer + "  ALK " + String(S.alk, 0) + "\n";
  if (!S.demo && !clockFromNet) s += "!! Clock NOT synced from network - send TIME hh:mm\n";
  s += "Lang " + String(S.kn ? "KN" : "EN") + "  Calls " + (S.calls ? "ON" : "OFF") + "  FlowCheck " + (S.flowCheck ? "ON" : "OFF") + "  GSM " + (gsmPresent ? (gsmReg ? "registered" : "no network") : "MISSING") + "  LoRa " + (loraOk ? "OK" : "MISSING") + "  WiFi " + (staOk ? WiFi.localIP().toString() : String("hotspot only")) + "\n";
  return s;
}

String diagText() {
  String s = "--- DIAG ---\n";
  s += "DS18B20 count " + String(R.dsCount) + "  top " + fmt(R.top, 2) + "  bottom " + fmt(R.bottom, 2) + (S.swap ? " (swapped)" : "")
       + (R.dsCount == 1 ? "  [1 probe = bottom/water, turnover check off]" : "") + "\n";
  s += "pH pin mV " + fmt(R.phMv / 1.5, 0) + "  module mV " + fmt(R.phMv, 0) + "  pH " + fmt(R.ph, 2) + (R.phOk ? "" : "  MISSING?") + "\n";
  s += "  cal (" + String(S.calMv1, 0) + "mV=" + String(S.calPh1, 2) + ") (" + String(S.calMv2, 0) + "mV=" + String(S.calPh2, 2) + ")\n";
  s += "LDR mV " + fmt(R.lightMv, 0) + "  light " + fmt(R.light, 0) + "%" + (R.ldrOk ? "" : "  MISSING?") + "\n";
  s += "Level mV " + fmt(R.lvlMv, 0) + "  level " + fmt(R.level, 0) + "%\n";
  s += "Flow " + String(R.flowHz, 2) + " Hz  pump pin " + String(digitalRead(PIN_PUMP)) + "\n";
  s += "BOOT button " + String(digitalRead(PIN_BTN) == LOW ? "PRESSED" : "up") + "\n";
  s += "I2C scan:";
  int n = 0; for (uint8_t a = 1; a < 127; a++) if (i2cPresent(a)) { char b[8]; snprintf(b, sizeof(b), " 0x%02X", a); s += b; n++; }
  s += n ? "\n" : " none\n";
  s += "LCD " + String(lcd ? "OK" : "MISSING") + "  GSM " + (gsmPresent ? "OK" : "MISSING") + " CSQ " + String(gsmCsq) + " rxBytes " + String(gsmRxBytes) + " @" + String(gsmBaud) + "  LoRa " + (loraOk ? "OK" : "MISSING") + "\n";
  s += "Hotspot " AP_SSID " " + WiFi.softAPIP().toString() + "  STA " + (staOk ? WiFi.localIP().toString() : String("not connected")) + "\n";
  s += "Cloud " + cloudState() + "  " + S.cloudUrl + "\n";
  s += "Free heap " + String(ESP.getFreeHeap()) + "\n";
  return s;
}

// ------------------------------------------------------------------ COMMANDS
const char *HELP_TXT =
  "STATUS DIAG GSMDIAG HELP | OWNER/HELPER/OFFICER +91.. | ALK x | DO x | PHWATCH [s] | CAL x (twice, two liquids) | CALRESET | DSSCAN\n"
  "WINDOW hh:mm-hh:mm | SUNRISE hh:mm | SUNSET hh:mm | TIME hh:mm | MARGIN x\n"
  "PUMPS ON/OFF/AUTO | DEMO ON/OFF | CALLS ON/OFF | LANG KN/EN | SWAP | VERDICT\n"
  "TESTSMS | TESTCALL | OK | FLOWCHECK ON/OFF | POWERSENSE ON/OFF | GSMRAW ON/OFF | GSMBAUD n | AT... | WIFI <ssid> <pass>\n"
  "OTA | OTAURL <url> | CLOUD <url>/OFF/NOW | REBOOT\n";

String handleCommand(String cmd, const String &from) {
  cmd.trim();
  String up = cmd; up.toUpperCase();
  String arg = cmd.indexOf(' ') > 0 ? cmd.substring(cmd.indexOf(' ') + 1) : ""; arg.trim();
  if (!up.length()) return "";
  if (up == "HELP") return HELP_TXT;
  if (up == "STATUS") return statusText();
  if (up == "DIAG") return diagText();
  if (up == "DSSCAN" || up == "TEMPSCAN") return dsScan(false);
  if (up == "GSMRAW ON" || up == "GSMRAW OFF") { gsmRawPrint = (up == "GSMRAW ON"); return String("Raw modem view ") + (gsmRawPrint ? "ON (every modem line prints as GSM<)" : "OFF") + "  bytes received so far: " + String(gsmRxBytes); }
  if (up.startsWith("GSMBAUD ")) {
    long b = arg.toInt(); if (b < 1200) return "GSMBAUD 115200 | 57600 | 9600";
    gsmBaud = b; gsm.end(); gsm.begin(gsmBaud, SERIAL_8N1, PIN_GSM_RX, PIN_GSM_TX); gsmRxBytes = 0;
    return "GSM serial now " + String(gsmBaud) + " baud";
  }
  if (from == "serial" && up.startsWith("AT")) {        // pass-through: type any AT command in the Serial Monitor
    gsmRawPrint = true; gsm.print(cmd); gsm.print("\r");
    return "-> modem: " + cmd + "   (answers print as GSM<)";
  }
  if (up == "GSMDIAG") {
    if (!gsmPresent) return "GSM MISSING. Bytes received from the modem since boot: " + String(gsmRxBytes) + (gsmRxBytes ? " (it talks: power dips or wrong baud)" : " (nothing at all: modem TXD -> GPIO 16 wire, or modem not powered/booted)") + ". Try GSMRAW ON and type AT";
    gsmDiagPrint = true;
    gsmCmd("AT+CPIN?"); gsmCmd("AT+CSQ"); gsmCmd("AT+CEREG?"); gsmCmd("AT+COPS?", 10000); gsmCmd("AT+CCLK?");
    return "GSMDIAG sent, answers print on Serial (CSQ " + String(gsmCsq) + ", op " + gsmOperator + ")";
  }
  if (up == "OK") { alarmAck(from); return "Alarm acknowledged"; }
  if (up.startsWith("OWNER ")) { S.owner = arg; saveSettings(); return "Owner " + S.owner; }
  if (up.startsWith("HELPER ")) { S.helper = arg; saveSettings(); return "Helper " + S.helper; }
  if (up.startsWith("OFFICER ")) { S.officer = arg; saveSettings(); return "Officer " + S.officer; }
  if (up.startsWith("ALK ")) { S.alk = arg.toFloat(); saveSettings(); return "Alkalinity " + String(S.alk, 0); }
  if (up.startsWith("MARGIN ")) { S.margin = arg.toFloat(); saveSettings(); return "Margin " + String(S.margin, 1); }
  if (up.startsWith("DO ")) { float d = arg.toFloat(); if (d <= 0 || d > 25) return "DO value?"; model.meterReading(d); return "DO set " + String(d, 1) + ", kcal " + String(model.kcal, 2); }
  if (up == "PHWATCH" || up.startsWith("PHWATCH ")) {
    int secs = arg.length() ? arg.toInt() : 20; if (secs < 3 || secs > 120) secs = 20;
    phWatchUntil = millis() + secs * 1000UL; phWatchAt = 0; phWatchPrev = NAN;
    return "Watching pH + water level for " + String(secs) + " s (one line per second). Wait until pH says steady, then CAL.";
  }
  if (up == "CALRESET") { S.calMv1 = 2540; S.calPh1 = 6.86; S.calMv2 = 3050; S.calPh2 = 4.00; S.calNext = 0; saveSettings(); return "pH calibration back to factory numbers. Next CAL = point 1"; }
  if (up.startsWith("CAL ")) {
    float p = arg.toFloat(); if (p < 1 || p > 13) return "CAL pH?";
    if (!R.phOk) return "pH probe MISSING (GPIO 34 reads 0 V)";
    float mv = isnan(phMvSmooth) ? R.phMv : phMvSmooth;
    // two CALs in a row = a fresh 2-point calibration (any two liquids, any order, any module direction)
    int slot = S.calNext;
    if (slot == 0) { S.calMv1 = mv; S.calPh1 = p; } else { S.calMv2 = mv; S.calPh2 = p; }
    S.calNext = 1 - slot;
    saveSettings();
    String r = "CAL saved: " + String(mv, 0) + " mV = pH " + String(p, 2) + (slot == 0 ? "  (point 1 of 2: now CAL the second liquid)" : "  (point 2 of 2: calibration complete)");
    if (slot == 1) {                                            // both points are fresh: check them
      if (fabs(S.calPh2 - S.calPh1) < 1.5) r += "  !! use two liquids at least 2 pH apart (e.g. 7UP 3.3 + baking soda 8.3)";
      else if (fabs(S.calMv2 - S.calMv1) < 50) r += "  !! almost no voltage change between the liquids: probe dry or not connected";
      else r += "  -> " + String(fabs((S.calMv2 - S.calMv1) / (S.calPh2 - S.calPh1)), 0) + " module-mV per pH unit";
    }
    return r;
  }
  if (up.startsWith("WINDOW ")) {
    int d = arg.indexOf('-'); if (d < 0) return "WINDOW hh:mm-hh:mm";
    int a = parseHHMM(arg.substring(0, d)), b = parseHHMM(arg.substring(d + 1)); if (a < 0 || b <= a) return "bad window";
    S.winStart = a; S.winEnd = b; saveSettings(); return "Window " + hhmm(a) + "-" + hhmm(b);
  }
  if (up.startsWith("SUNRISE ")) { int a = parseHHMM(arg); if (a < 0) return "SUNRISE hh:mm"; S.sunrise = a; saveSettings(); return "Sunrise " + hhmm(a); }
  if (up.startsWith("SUNSET ")) { int a = parseHHMM(arg); if (a < 0) return "SUNSET hh:mm"; S.sunset = a; saveSettings(); return "Sunset " + hhmm(a); }
  if (up.startsWith("TIME ")) { int a = parseHHMM(arg); if (a < 0) return "TIME hh:mm"; setClock(a); return "Time " + hhmm(nowMin()); }
  if (up == "PUMPS ON" || up == "PUMP ON") { pumpMode = P_ON; return "Pump forced ON"; }
  if (up == "PUMPS OFF" || up == "PUMP OFF") { pumpMode = P_OFF; return "Pump forced OFF"; }
  if (up == "PUMPS AUTO" || up == "PUMP AUTO") { pumpMode = P_AUTO; return "Pump AUTO"; }
  if (up == "DEMO ON") { S.demo = true; saveSettings(); clockBaseMin = dayNo() * 1440.0 + 15 * 60; clockBaseMs = millis(); verdictDay = -1; lastSunriseDay = dayNo(); return "DEMO ON: 60x clock from 15:00, step 5 s"; }
  if (up == "DEMO OFF") { rebaseClock(); S.demo = false; saveSettings(); gsmCmd("AT+CCLK?"); return "DEMO OFF"; }
  if (up == "CALLS ON") { S.calls = true; saveSettings(); return "Calls ON"; }
  if (up == "CALLS OFF") { S.calls = false; saveSettings(); return "Calls OFF (SMS reminders)"; }
  if (up == "FLOWCHECK ON") { S.flowCheck = true; saveSettings(); return "Flow check ON (no flow 2 min -> PUMP_FAULT)"; }
  if (up == "POWERSENSE ON") { S.powerSense = true; saveSettings(); return "Power sense ON: aerator stays on, water flow = 3-phase power"; }
  if (up == "POWERSENSE OFF") { S.powerSense = false; power3 = false; powerKnown = false; saveSettings(); return "Power sense OFF: pump follows WINDOW + oxygen rules"; }
  if (up == "FLOWCHECK OFF") { S.flowCheck = false; pumpFault = false; saveSettings(); return "Flow check OFF"; }
  if (up == "LANG KN") { S.kn = true; saveSettings(); return "Language Kannada"; }
  if (up == "LANG EN") { S.kn = false; saveSettings(); return "Language English"; }
  if (up == "SWAP") { S.swap = !S.swap; saveSettings(); return String("Probes swapped: ") + (S.swap ? "yes" : "no"); }
  if (up == "VERDICT") { runVerdict(true); return "Tonight " + String(RISK_TXT[tonight]) + " (" + lastVerdictWhy + ")"; }
  if (up == "TESTSMS") { sendSms(S.owner, T_test()); return "Test SMS queued to " + S.owner; }
  if (up == "TESTCALL") {
    if (!S.calls) return "Calls are OFF. Send CALLS ON first";
    openAlarm("TEST", T_test()); return "Test alarm: SMS + call to " + S.owner + ". Pick up (or reply OK) to stop it";
  }
  if (up.startsWith("WIFI ")) {
    int sp = arg.indexOf(' ');
    S.wifiSsid = sp > 0 ? arg.substring(0, sp) : arg; S.wifiPass = sp > 0 ? arg.substring(sp + 1) : "";
    saveSettings(); WiFi.disconnect(); WiFi.begin(S.wifiSsid.c_str(), S.wifiPass.c_str());
    return "WiFi joining " + S.wifiSsid;
  }
  if (up == "CLOUD OFF") { S.cloudUrl = ""; saveSettings(); return "Cloud upload OFF"; }
  if (up == "CLOUD NOW") { cloudAt = 0; cloudSig = -1; return "Cloud: sending now (" + cloudState() + ")"; }
  if (up == "CLOUD ON") { S.cloudUrl = CLOUD_URL; saveSettings(); return "Cloud " + S.cloudUrl; }
  if (up.startsWith("CLOUD ")) { S.cloudUrl = arg; saveSettings(); return "Cloud " + S.cloudUrl; }
  if (up.startsWith("OTAURL ")) { S.otaUrl = arg; saveSettings(); return "OTA URL " + S.otaUrl; }
  if (up == "OTA") { otaFromInternet(); return otaStatus; }
  if (up == "REBOOT") { ESP.restart(); return "rebooting"; }
  return "Unknown command. Send HELP";
}

void handleCommandFrom(const String &cmd, const String &from) {
  String up = cmd; up.trim(); up.toUpperCase();
  bool isOwner = sameNum(from, S.owner), isHelper = sameNum(from, S.helper), isOfficer = sameNum(from, S.officer);
  if (up == "OK" && (isOwner || isHelper)) { alarmAck("SMS " + from); sendSms(from, S.kn ? "ಉಸಿರು: ಸರಿ, ಎಚ್ಚರಿಕೆ ನಿಲ್ಲಿಸಲಾಗಿದೆ" : "USIRU: OK, alarm stopped"); return; }
  if (!(isOwner || isOfficer)) { Serial.println("SMS from stranger ignored"); return; }
  String r = handleCommand(cmd, from);
  if (r.length() > 150) r = r.substring(0, 150);
  if (r.length()) sendSms(from, r);
}

// ------------------------------------------------------------------ LCD
unsigned long lcdAt = 0; int lcdPage = 0; unsigned long lcdRotAt = 0;
void lcdLoop() {
  if (!lcd) return;
  unsigned long now = millis();
  if (now - lcdAt < 1000) return;
  lcdAt = now;
  if (now - lcdRotAt >= 3000) { lcdRotAt = now; lcdPage = (lcdPage + 1) % 4; }
  char l1[17], l2[17];
  const char *rk = live == RED ? "RED" : live == YELLOW ? "YEL" : "OK ";
  snprintf(l1, 17, "%s %s O2%4.1f", hhmm(nowMin()).c_str(), rk, max(model.DO, 0.0));   // 16 chars
  switch (lcdPage) {
    case 0: snprintf(l2, 17, "Danger %s", dangerMinOfDay >= 0 ? hhmm(dangerMinOfDay).c_str() : "--:--"); break;
    case 1:
      if (isnan(R.top)) snprintf(l2, 17, "Water%5.1f pH%3.1f", isnan(R.bottom) ? 0 : R.bottom, isnan(R.ph) ? 0 : R.ph);
      else snprintf(l2, 17, "T%4.1f/%4.1f pH%3.1f", R.top, isnan(R.bottom) ? 0 : R.bottom, isnan(R.ph) ? 0 : R.ph);
      break;
    case 2: snprintf(l2, 17, "3ph %s Aer%d L%d", powerNow() ? "ON " : "off", aerating() ? 1 : 0, isnan(R.level) ? 0 : (int)(R.level / 10)); break;
    default: snprintf(l2, 17, "GSM%c LoRa%c %s", gsmPresent && gsmReg ? '+' : '-', loraOk ? '+' : '-', AL.open ? "ALM" : ""); break;
  }
  lcd->setCursor(0, 0); lcd->print(l1); for (int i = strlen(l1); i < 16; i++) lcd->print(' ');
  lcd->setCursor(0, 1); lcd->print(l2); for (int i = strlen(l2); i < 16; i++) lcd->print(' ');
}

// ------------------------------------------------------------------ BUTTON + SERIAL
unsigned long btnDownAt = 0; bool btnPrev = false;
void buttonLoop() {
  bool down = digitalRead(PIN_BTN) == LOW;
  if (down && !btnPrev) btnDownAt = millis();
  if (!down && btnPrev && millis() - btnDownAt > 40) {
    if (AL.open) alarmAck("BOOT button");
    else Serial.print(statusText());
  }
  btnPrev = down;
}
String serialBuf;
void serialLoop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { if (serialBuf.length()) { Serial.println("> " + serialBuf); Serial.print(handleCommand(serialBuf, "serial")); Serial.println(); serialBuf = ""; } }
    else if (serialBuf.length() < 200) serialBuf += c;
  }
}

// ------------------------------------------------------------------ SETUP / LOOP
unsigned long stepAt = 0;
// line hook so the probe sees "OK" before the module is marked present
void gsmRawLoop() {
  if (gsmPresent) { gsmLoop(); return; }
  while (gsm.available()) {
    char c = gsm.read(); gsmRxBytes++;
    if (c == '\n') { String l = gsmLine; l.trim(); if (gsmRawPrint && l.length()) Serial.println("  GSM< " + printable(l)); gsmProbeLine(l); gsmLine = ""; }
    else if (c != '\r' && gsmLine.length() < 100) gsmLine += c;
  }
  gsmLoop();
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n\n===== " FW_VERSION " =====");
  pinMode(PIN_PUMP, OUTPUT); digitalWrite(PIN_PUMP, LOW);
  pinMode(PIN_BUZZER, OUTPUT); digitalWrite(PIN_BUZZER, LOW);
  pinMode(PIN_BTN, INPUT_PULLUP);
  loadSettings();
  Serial.println("SIM " SIM_NUMBER "   alarms call + SMS: " + S.owner + (S.calls ? "  (calls ON)" : "  (calls OFF, SMS only)"));
  if (S.demo) { clockBaseMin = 15 * 60; Serial.println("DEMO mode: clock 60x from 15:00"); }
  else clockBaseMin = 15 * 60;   // until the modem gives real time (or TIME hh:mm)
  clockBaseMs = millis();
  lcdBegin();
  sensorsBegin();
  loraBegin();
  gsmBegin();
  webBegin();
  cloudBegin();
  model.begin(28.0, PRESSURE_HPA);
  lastSunriseDay = dayNo();
  digitalWrite(PIN_BUZZER, HIGH); delay(80); digitalWrite(PIN_BUZZER, LOW);   // boot beep
  Serial.println("Ready. Type HELP");
}

void loop() {
  serialLoop();
  sensorsLoop();
  gsmRawLoop();
  loraLoop();
  wifiLoop();
  cloudLoop();
  buttonLoop();
  unsigned long now = millis();
  static bool firstStep = true;
  if (firstStep && now > 4000) {           // wait for the first sensor readings
    firstStep = false; model.begin(surfaceT(), PRESSURE_HPA); stepAt = now; stepBrain();
  }
  if (!firstStep && now - stepAt >= stepMs()) { stepAt = now; stepBrain(); }
  pumpLoop();
  alarmLoop();
  lcdLoop();
  if (phWatchUntil && millis() - phWatchAt >= 1000) {          // PHWATCH: one line per second
    phWatchAt = millis();
    float d = isnan(phWatchPrev) || isnan(R.ph) ? 0 : R.ph - phWatchPrev; phWatchPrev = R.ph;
    Serial.printf("pH %s  module %4.0f mV (smoothed %4.0f)  change %+.02f %-11s |  LEVEL %3.0f%%  strip %4.0f mV%s\n",
                  fmt(R.ph, 2).c_str(), R.phMv, phMvSmooth, d, fabs(d) < 0.02 ? "steady" : "settling...",
                  isnan(R.level) ? 0 : R.level, R.lvlMv, lowWater() ? "  (LOW WATER)" : "");
    if ((long)(millis() - phWatchUntil) >= 0) { phWatchUntil = 0; Serial.println("PHWATCH done"); }
  }
  delay(2);
}

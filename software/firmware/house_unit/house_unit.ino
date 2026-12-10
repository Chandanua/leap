// =============================================================================
//  HOUSE UNIT  -  the hub beside the farmer's bed
//
//  * Listens to the pond unit over LoRa (no internet, no SIM).
//  * Alarm: LEDs, buzzer, Kannada voice (ISD1820), silence button, escalation,
//    "NO SIGNAL" warning when the pond goes quiet.
//  * Makes its OWN WiFi hotspot and serves the web app at http://192.168.4.1
//    (Dashboard, Alerts, Control, Analytics) - any phone, no app, no internet.
//  * Stores history in its own flash memory (LittleFS) - no SD card needed.
//  * Sends commands from the web app to the pond over LoRa and waits for the
//    pond to confirm each one.
//  * USB: prints the live JSON for a laptop, accepts "CMD,P1,ON,30" lines.
//
//  Libraries: LoRa (Sandeep Mistry), LiquidCrystal I2C (Frank de Brabander).
//  WiFi, WebServer, LittleFS, Preferences, ESPmDNS come with the ESP32 board package.
//  Board: "ESP32 Dev Module", Partition scheme: "Default 4MB with spiffs".
//  After editing web/index.html run:  python tools/embed_web.py
// =============================================================================
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <LoRa.h>
#include <LiquidCrystal_I2C.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "config.h"
#include "web_page.h"

LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);
WebServer server(80);
Preferences prefs;

// ---------------- Bits (same meaning as the pond unit) ----------------
enum { R_DARK = 1, R_PREDAWN = 2, R_HOT = 4, R_WARM = 8, R_CLOUDY = 16, R_LAYERS = 32, R_LOWLVL = 64, R_PHFALL = 128, R_FAULT = 256 };
enum { FL_PREAER = 1, FL_ACK = 2, FL_TEST = 4, FL_WEATHER = 8, FL_MANUAL = 16, FL_CLOUDY = 32, FL_FAKEFAIL = 64, FL_BOOTSAFE = 128 };

// ---------------- Latest pond data ----------------
struct Pond {
  uint32_t seq = 0; int minute = 0, score = 0, pred = 0, level = 0;
  unsigned reasons = 0, faults = 0;
  int tTop = -999, tBot = -999, air = -999, hum = -999, pres = -999, light = 0, ph = -999;
  int low = 0, flow = 0, p1 = 0, p2 = 0, fail = 0, mode = 0;
  uint32_t ackCmd = 0; unsigned flags = 0, limits = 0;
  int gsm = 0, csq = 99;            // phone module state (0 off .. 4 ready) + signal 0..31
  int rssi = 0; float snr = 0;
} pond, prevPond;

bool     haveData = false;
uint32_t lastRxMs = 0;
bool     silenced = false; uint32_t silencedAt = 0;
uint32_t alarmSince = 0;  bool wasAlarm = false, wasNoSignal = false;
uint32_t lastVoiceMs = 0;
String   apSsid; String staIp = "";

// link quality: seq numbers of the last 30 packets
uint32_t seqWin[30]; int seqN = 0, seqHead = 0;

// ---------------- History in RAM (one point per new pond minute) ----------------
struct Pt { uint16_t min; uint8_t score, pred, level, bits; int16_t tTop, tBot, ph, air; uint8_t light; };
Pt hist[HISTORY_POINTS]; int histN = 0, histHead = 0;

// ---------------- Events in RAM ----------------
struct Ev { uint32_t ms; int16_t pmin; uint8_t sev; char msg[72]; };   // sev: 0 info, 1 warn, 2 danger
Ev evs[40]; int evN = 0, evHead = 0; uint32_t evCount = 0;

// ---------------- Night log in flash ----------------
uint32_t nightNo = 0; String flashBuf; int bufLines = 0;
struct NightStats { int points = 0, minScore = 99, maxScore = 0, maxPred = 0, redMin = 0, yellowMin = 0, pumpMin = 0, fails = 0, alarms = 0, startMin = -1, endMin = -1; } ns;
bool fsOk = false;

// ---------------- Command queue to the pond ----------------
struct Cmd { uint32_t id; String text; int tries; uint32_t nextMs; };
Cmd cq[6]; int cqN = 0;
uint32_t nextCmdId; String lastCmdText = ""; bool lastCmdOk = true;

// ---------------- Limits copy (for the web app) ----------------
float limWaterMax, limWaterMin, limPhMin, limPhMax, limAirMax;

// =============================================================================
String hhmm(int m) { char b[6]; snprintf(b, sizeof(b), "%02d:%02d", (m / 60) % 24, m % 60); return String(b); }

void addEvent(uint8_t sev, const String& msg) {
  Ev& e = evs[evHead]; e.ms = millis(); e.pmin = haveData ? pond.minute : -1; e.sev = sev;
  strncpy(e.msg, msg.c_str(), sizeof(e.msg) - 1); e.msg[sizeof(e.msg) - 1] = 0;
  evHead = (evHead + 1) % 40; if (evN < 40) evN++; evCount++;
  Serial.print("{\"event\":\""); Serial.print(msg); Serial.println("\"}");
  if (sev == 2) ns.alarms++;
}

void setLeds(bool g, bool y, bool r) { digitalWrite(PIN_LED_GREEN, g); digitalWrite(PIN_LED_YELLOW, y); digitalWrite(PIN_LED_RED, r); }
void playVoice() { digitalWrite(PIN_VOICE, HIGH); delay(120); digitalWrite(PIN_VOICE, LOW); lastVoiceMs = millis(); }

int linkPct() {
  if (seqN < 2) return seqN ? 100 : 0;
  uint32_t newest = seqWin[(seqHead - 1 + 30) % 30], oldest = seqWin[(seqHead - seqN + 30) % 30];
  uint32_t span = newest - oldest + 1; if (span == 0 || newest < oldest) return 100;
  int p = (int)(seqN * 100 / span); return p > 100 ? 100 : p;
}

bool noSignal() { return haveData && millis() - lastRxMs > NO_SIGNAL_MS; }
bool alarmOn()  { return haveData && !noSignal() && (pond.level == 2 || pond.fail || (pond.flags & FL_TEST)); }

// =============================================================================
//  Flash storage (LittleFS): one CSV per night + one summary line per night
// =============================================================================
String nightPath(uint32_t n) { return "/n/" + String(n) + ".csv"; }

void flushFlash() {
  if (!fsOk || flashBuf.length() == 0) return;
  File f = LittleFS.open(nightPath(nightNo), FILE_APPEND);
  if (f) { f.print(flashBuf); f.close(); }
  flashBuf = ""; bufLines = 0;
}

void closeNight() {                 // write the summary line of the current night
  flushFlash();
  if (!fsOk || ns.points < 3) return;
  File f = LittleFS.open("/nights.csv", FILE_APPEND);
  if (f) {
    f.printf("%lu,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d\n", (unsigned long)nightNo, hhmm(ns.startMin).c_str(), hhmm(ns.endMin).c_str(),
             ns.points, ns.minScore, ns.maxScore, ns.maxPred, ns.redMin, ns.yellowMin, ns.pumpMin, ns.fails, ns.alarms);
    f.close();
  }
}

void startNight() {
  closeNight();
  nightNo++; prefs.putUInt("night", nightNo); ns = NightStats();
  if (fsOk) {
    if (nightNo > KEEP_NIGHTS) LittleFS.remove(nightPath(nightNo - KEEP_NIGHTS));   // ring buffer of nights
    File f = LittleFS.open(nightPath(nightNo), FILE_WRITE);
    if (f) { f.println("time,score,pred,level,tTop,tBot,air,light,ph,p1,p2,fail,preaer,mode"); f.close(); }
  }
  histN = 0; histHead = 0;           // graph starts fresh for the new night
}

void addPoint() {
  int dm = histN ? ((pond.minute - hist[(histHead - 1 + HISTORY_POINTS) % HISTORY_POINTS].min + 1440) % 1440) : 1;
  if (dm == 0) return;
  if (dm > 30) dm = 1;
  Pt& p = hist[histHead];
  p.min = pond.minute; p.score = pond.score; p.pred = pond.pred; p.level = pond.level;
  p.bits = (pond.p1 ? 1 : 0) | (pond.p2 ? 2 : 0) | (pond.fail ? 4 : 0) | ((pond.flags & FL_PREAER) ? 8 : 0);
  p.tTop = pond.tTop; p.tBot = pond.tBot; p.ph = pond.ph; p.air = pond.air; p.light = pond.light;
  histHead = (histHead + 1) % HISTORY_POINTS; if (histN < HISTORY_POINTS) histN++;

  // night statistics
  ns.points++; if (ns.startMin < 0) ns.startMin = pond.minute; ns.endMin = pond.minute;
  ns.minScore = min(ns.minScore, pond.score); ns.maxScore = max(ns.maxScore, pond.score); ns.maxPred = max(ns.maxPred, pond.pred);
  if (pond.level == 2) ns.redMin += dm; else if (pond.level == 1) ns.yellowMin += dm;
  if (pond.p1 || pond.p2) ns.pumpMin += dm;

  char line[120];
  auto f1 = [](int v, char* out) { if (v == -999) strcpy(out, ""); else sprintf(out, "%.1f", v / 10.0); };
  char a[8], b[8], c[8], d[8];
  f1(pond.tTop, a); f1(pond.tBot, b); f1(pond.air, c);
  if (pond.ph == -999) strcpy(d, ""); else sprintf(d, "%.2f", pond.ph / 100.0);
  snprintf(line, sizeof(line), "%s,%d,%d,%d,%s,%s,%s,%d,%s,%d,%d,%d,%d,%d\n", hhmm(pond.minute).c_str(), pond.score, pond.pred,
           pond.level, a, b, c, pond.light, d, pond.p1, pond.p2, pond.fail, (pond.flags & FL_PREAER) ? 1 : 0, pond.mode);
  flashBuf += line; bufLines++;
  if (bufLines >= FLUSH_EVERY) flushFlash();
}

// =============================================================================
//  Radio: parse pond packets, send commands
// =============================================================================
// FG,seq,minute,score,pred,level,reasons,faults,tTop,tBot,air,hum,pres,light,ph,low,flow,p1,p2,fail,mode,ackCmd,flags,limits,gsm,csq
bool parsePacket(const String& s, Pond& o) {
  if (!s.startsWith(String(TEAM_TAG) + ",")) return false;
  long v[26]; int n = 0, start = 0;
  for (int i = 0; i <= (int)s.length() && n < 26; i++) {
    if (i == (int)s.length() || s[i] == ',') { long val = (n == 0) ? 0 : s.substring(start, i).toInt(); v[n++] = val; start = i + 1; }
  }
  if (n < 24) return false;
  o.seq = v[1]; o.minute = v[2]; o.score = v[3]; o.pred = v[4]; o.level = v[5]; o.reasons = v[6]; o.faults = v[7];
  o.tTop = v[8]; o.tBot = v[9]; o.air = v[10]; o.hum = v[11]; o.pres = v[12]; o.light = v[13]; o.ph = v[14];
  o.low = v[15]; o.flow = v[16]; o.p1 = v[17]; o.p2 = v[18]; o.fail = v[19]; o.mode = v[20];
  o.ackCmd = v[21]; o.flags = v[22]; o.limits = v[23];
  if (n >= 26) { o.gsm = v[24]; o.csq = v[25]; }
  return true;
}

void queueCommand(const String& text) {
  if (cqN >= 6) { for (int i = 1; i < 6; i++) cq[i - 1] = cq[i]; cqN = 5; }   // drop the oldest
  cq[cqN++] = {nextCmdId++, text, 0, millis()};
  lastCmdText = text; lastCmdOk = false;
}

void serviceCommands() {
  if (!cqN) return;
  Cmd& c = cq[0];
  if (haveData && pond.ackCmd == c.id) {                   // pond confirmed
    addEvent(0, "Pond confirmed: " + c.text); lastCmdOk = true;
    for (int i = 1; i < cqN; i++) { cq[i - 1] = cq[i]; }
    cqN--; return;
  }
  if (millis() < c.nextMs) return;
  if (c.tries >= 10) {
    addEvent(1, "Pond did not confirm: " + c.text);
    for (int i = 1; i < cqN; i++) { cq[i - 1] = cq[i]; }
    cqN--; return;
  }
  LoRa.beginPacket(); LoRa.print(String(TEAM_TAG) + ",C," + c.id + "," + c.text); LoRa.endPacket();
  c.tries++; c.nextMs = millis() + 700 + (esp_random() % 400);   // random gap avoids colliding with the pond
}

void onPacket(const Pond& p) {
  prevPond = pond; pond = p;
  pond.rssi = LoRa.packetRssi(); pond.snr = LoRa.packetSnr();
  seqWin[seqHead] = pond.seq; seqHead = (seqHead + 1) % 30; if (seqN < 30) seqN++;
  bool first = !haveData;
  haveData = true; lastRxMs = millis();
  if (first) { addEvent(0, "Pond unit connected"); startNight(); return; }

  // events from changes
  if (pond.mode != prevPond.mode) { addEvent(0, String("Pond mode -> ") + (pond.mode == 0 ? "LIVE" : pond.mode == 1 ? "FAST CLOCK" : "DEMO NIGHT")); startNight(); }
  if (prevPond.minute < 18 * 60 && pond.minute >= 18 * 60 && pond.mode == 0) startNight();
  if (pond.level > prevPond.level) addEvent(pond.level == 2 ? 2 : 1, String(pond.level == 2 ? "RED" : "YELLOW") + " - score " + pond.score + " at " + hhmm(pond.minute));
  if (pond.level < prevPond.level) addEvent(0, String("Back to ") + (pond.level == 1 ? "YELLOW" : "GREEN") + " at " + hhmm(pond.minute));
  if (pond.fail && !prevPond.fail) { addEvent(2, "AERATOR FAILED at " + hhmm(pond.minute)); ns.fails++; }
  if (!pond.fail && prevPond.fail) addEvent(0, "Aerator flow back");
  if ((pond.flags & FL_PREAER) && !(prevPond.flags & FL_PREAER)) addEvent(1, "Danger expected within 1 hour (predicted " + String(pond.pred) + ") - pump 1 started early");
  if ((pond.flags & FL_WEATHER) && !(prevPond.flags & FL_WEATHER)) addEvent(1, "Air pressure falling - weather turning");
  if ((pond.flags & FL_ACK) && !(prevPond.flags & FL_ACK)) addEvent(0, "Pond knows the farmer is awake");
  if (pond.limits & ~prevPond.limits) addEvent(1, "Threshold crossed");
  if ((pond.faults & ~prevPond.faults) & 0x1F) addEvent(1, "Sensor fault (code " + String(pond.faults) + ")");
  if (pond.gsm != prevPond.gsm) {
    const char* g[] = {"off", "not answering", "NO SIM", "searching network", "ready"};
    if (pond.gsm >= 0 && pond.gsm <= 4) addEvent(pond.gsm == 4 || pond.gsm == 0 ? 0 : 1, String("Phone module: ") + g[pond.gsm]);
  }
  addPoint();
}

void checkRadio() {
  int n = LoRa.parsePacket(); if (!n) return;
  String s; while (LoRa.available()) s += (char)LoRa.read();
  Pond p; if (parsePacket(s, p)) onPacket(p);
}

// =============================================================================
//  Optional internet push (ntfy.sh) - only if STA WiFi + topic are set
// =============================================================================
void pushNotify(const String& title, const String& msg) {
  if (strlen(NTFY_TOPIC) == 0 || WiFi.status() != WL_CONNECTED) return;
  WiFiClientSecure client; client.setInsecure();
  HTTPClient http; http.setTimeout(4000);
  if (!http.begin(client, String("https://ntfy.sh/") + NTFY_TOPIC)) return;
  http.addHeader("Title", title); http.addHeader("Priority", "urgent"); http.addHeader("Tags", "warning,fish");
  int code = http.POST(msg); http.end();
  addEvent(0, code == 200 ? "Push notification sent" : "Push failed (" + String(code) + ")");
}

// =============================================================================
//  Web server
// =============================================================================
void cors() { server.sendHeader("Access-Control-Allow-Origin", "*"); server.sendHeader("Cache-Control", "no-store"); }
String num10(int v)  { return v == -999 ? "null" : String(v / 10.0, 1); }
String num100(int v) { return v == -999 ? "null" : String(v / 100.0, 2); }

String liveJson() {
  String j; j.reserve(700);
  j += "{\"ok\":1,\"have\":"; j += haveData ? 1 : 0;
  j += ",\"age\":"; j += haveData ? (millis() - lastRxMs) : 0;
  j += ",\"noSignal\":"; j += noSignal() ? 1 : 0;
  j += ",\"link\":"; j += linkPct(); j += ",\"rssi\":"; j += pond.rssi; j += ",\"snr\":"; j += String(pond.snr, 1);
  j += ",\"seq\":"; j += pond.seq; j += ",\"min\":"; j += pond.minute;
  j += ",\"score\":"; j += pond.score; j += ",\"pred\":"; j += pond.pred; j += ",\"level\":"; j += pond.level;
  j += ",\"reasons\":"; j += pond.reasons; j += ",\"faults\":"; j += pond.faults;
  j += ",\"tTop\":"; j += num10(pond.tTop); j += ",\"tBot\":"; j += num10(pond.tBot);
  j += ",\"air\":"; j += num10(pond.air); j += ",\"hum\":"; j += pond.hum == -999 ? "null" : String(pond.hum);
  j += ",\"pres\":"; j += num10(pond.pres); j += ",\"light\":"; j += pond.light; j += ",\"ph\":"; j += num100(pond.ph);
  j += ",\"low\":"; j += pond.low; j += ",\"flow\":"; j += num10(pond.flow);
  j += ",\"p1\":"; j += pond.p1; j += ",\"p2\":"; j += pond.p2; j += ",\"fail\":"; j += pond.fail;
  j += ",\"mode\":"; j += pond.mode; j += ",\"gsm\":"; j += pond.gsm; j += ",\"csq\":"; j += pond.csq; j += ",\"flags\":"; j += pond.flags; j += ",\"limits\":"; j += pond.limits;
  j += ",\"alarm\":"; j += alarmOn() ? 1 : 0; j += ",\"silenced\":"; j += silenced ? 1 : 0;
  j += ",\"escalated\":"; j += (alarmOn() && !silenced && millis() - alarmSince > ESCALATE_MS) ? 1 : 0;
  j += ",\"cmdPending\":"; j += cqN; j += ",\"lastCmd\":\""; j += lastCmdText; j += "\",\"lastCmdOk\":"; j += lastCmdOk ? 1 : 0;
  j += ",\"night\":"; j += nightNo; j += ",\"events\":"; j += evCount;
  j += ",\"uptime\":"; j += millis() / 1000; j += ",\"sta\":\""; j += staIp; j += "\"}";
  return j;
}

void handleLive() { cors(); server.send(200, "application/json", liveJson()); }

void handleHistory() {
  cors();
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "application/json", "");
  server.sendContent("[");
  String chunk; chunk.reserve(1500);
  int start = (histHead - histN + HISTORY_POINTS) % HISTORY_POINTS;
  for (int i = 0; i < histN; i++) {
    Pt& p = hist[(start + i) % HISTORY_POINTS];
    if (i) chunk += ",";
    chunk += "["; chunk += p.min; chunk += ","; chunk += p.score; chunk += ","; chunk += p.pred; chunk += ","; chunk += p.level;
    chunk += ","; chunk += p.bits; chunk += ","; chunk += num10(p.tTop); chunk += ","; chunk += num10(p.tBot);
    chunk += ","; chunk += p.light; chunk += ","; chunk += num100(p.ph); chunk += ","; chunk += num10(p.air); chunk += "]";
    if (chunk.length() > 1200) { server.sendContent(chunk); chunk = ""; }
  }
  chunk += "]"; server.sendContent(chunk); server.sendContent("");
}

void handleEvents() {
  cors();
  String j = "["; int start = (evHead - evN + 40) % 40;
  for (int i = evN - 1; i >= 0; i--) {             // newest first
    Ev& e = evs[(start + i) % 40];
    String m = e.msg; m.replace("\"", "'");
    j += "{\"ago\":"; j += (millis() - e.ms) / 1000; j += ",\"t\":\""; j += e.pmin >= 0 ? hhmm(e.pmin) : String("--:--");
    j += "\",\"sev\":"; j += e.sev; j += ",\"msg\":\""; j += m; j += "\"}"; if (i) j += ",";
  }
  j += "]";
  server.send(200, "application/json", j);
}

void handleNights() {
  cors(); flushFlash();
  String out = "night,start,end,points,minScore,maxScore,maxPred,redMin,yellowMin,pumpMin,fails,alarms\n";
  if (fsOk) { File f = LittleFS.open("/nights.csv", FILE_READ); if (f) { out += f.readString(); f.close(); } }
  // current night (not closed yet)
  if (ns.points) {
    out += String(nightNo) + "," + hhmm(ns.startMin) + "," + hhmm(ns.endMin) + "," + ns.points + "," + ns.minScore + "," + ns.maxScore + "," +
           ns.maxPred + "," + ns.redMin + "," + ns.yellowMin + "," + ns.pumpMin + "," + ns.fails + "," + ns.alarms + "\n";
  }
  server.send(200, "text/csv", out);
}

void handleLog() {
  cors(); flushFlash();
  uint32_t n = server.hasArg("n") ? server.arg("n").toInt() : nightNo;
  if (!fsOk || !LittleFS.exists(nightPath(n))) { server.send(404, "text/plain", "no log for that night"); return; }
  File f = LittleFS.open(nightPath(n), FILE_READ);
  server.sendHeader("Content-Disposition", "attachment; filename=pond_night_" + String(n) + ".csv");
  server.streamFile(f, "text/csv"); f.close();
}

void handleConfig() {
  cors();
  String j = "{\"ssid\":\"" + apSsid + "\",\"limits\":{\"waterMax\":" + String(limWaterMax, 1) + ",\"waterMin\":" + String(limWaterMin, 1) +
             ",\"phMin\":" + String(limPhMin, 1) + ",\"phMax\":" + String(limPhMax, 1) + ",\"airMax\":" + String(limAirMax, 1) + "}" +
             ",\"fsUsed\":" + (fsOk ? LittleFS.usedBytes() : 0) + ",\"fsTotal\":" + (fsOk ? LittleFS.totalBytes() : 0) + "}";
  server.send(200, "application/json", j);
}

bool allowedVerb(const String& v) {
  const char* ok[] = {"P1", "P2", "AUTO", "MODE", "DEMO", "FAIL", "TEST", "RESET", "CLOUDY", "LIM", "HOUR", "ACK", "TESTSMS", "TESTCALL"};
  for (auto s : ok) if (v == s) return true;
  return false;
}

void silenceAlarm(const char* who) {
  if (!alarmOn() || silenced) return;
  silenced = true; silencedAt = millis();
  addEvent(0, String("Alarm silenced (") + who + ")");
  queueCommand("ACK");
}

void handleCmd() {
  cors();
  if (server.method() == HTTP_OPTIONS) { server.sendHeader("Access-Control-Allow-Headers", "*"); server.send(204); return; }
  String c = server.arg("c"); c.trim(); c.toUpperCase();
  if (c == "SILENCE") { silenceAlarm("web app"); server.send(200, "application/json", "{\"ok\":1}"); return; }
  if (server.arg("pin") != CONTROL_PIN) { server.send(403, "application/json", "{\"ok\":0,\"err\":\"wrong PIN\"}"); return; }
  int comma = c.indexOf(','); String verb = comma < 0 ? c : c.substring(0, comma);
  if (!allowedVerb(verb) || c.length() > 40) { server.send(400, "application/json", "{\"ok\":0,\"err\":\"unknown command\"}"); return; }
  if (verb == "LIM") {          // keep a copy for the web app
    int c2 = c.indexOf(',', comma + 1); String key = c.substring(comma + 1, c2); float v = c.substring(c2 + 1).toFloat();
    if (key == "WATERMAX") limWaterMax = v; else if (key == "WATERMIN") limWaterMin = v; else if (key == "PHMIN") limPhMin = v;
    else if (key == "PHMAX") limPhMax = v; else if (key == "AIRMAX") limAirMax = v;
    prefs.putFloat("wMax", limWaterMax); prefs.putFloat("wMin", limWaterMin); prefs.putFloat("phMin", limPhMin);
    prefs.putFloat("phMax", limPhMax); prefs.putFloat("aMax", limAirMax);
  }
  queueCommand(c);
  addEvent(0, "Command sent: " + c);
  server.send(200, "application/json", "{\"ok\":1}");
}

void setupWeb() {
  server.on("/", HTTP_GET, []() { server.sendHeader("Cache-Control", "no-store"); server.send_P(200, "text/html", WEB_PAGE); });
  server.on("/api/live", HTTP_GET, handleLive);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/api/events", HTTP_GET, handleEvents);
  server.on("/api/nights", HTTP_GET, handleNights);
  server.on("/api/config", HTTP_GET, handleConfig);
  server.on("/api/cmd", HTTP_ANY, handleCmd);
  server.on("/log.csv", HTTP_GET, handleLog);
  server.onNotFound([]() { cors(); server.send(404, "text/plain", "not found"); });
  server.begin();
}

// =============================================================================
//  LCD + USB
// =============================================================================
void showLcd() {
  char l1[17], l2[17];
  bool alt = (millis() / 3000) % 2;
  if (!haveData) { snprintf(l1, 17, "Waiting for pond"); snprintf(l2, 17, "192.168.4.1     "); }
  else if (noSignal()) { snprintf(l1, 17, "NO SIGNAL FROM  "); snprintf(l2, 17, "POND! last %s", hhmm(pond.minute).c_str()); }
  else if (pond.fail) { snprintf(l1, 17, "AERATOR FAILED! "); snprintf(l2, 17, "%s GO TO POND", hhmm(pond.minute).c_str()); }
  else {
    const char* lv = pond.level == 2 ? "DANGER" : pond.level == 1 ? "CAUTION" : "SAFE";
    snprintf(l1, 17, "%s %-7s%2d", hhmm(pond.minute).c_str(), lv, pond.score);
    if (alt) snprintf(l2, 17, "192.168.4.1     ");
    else snprintf(l2, 17, "Pump:%c%c 1h:%2d%s", pond.p1 ? '1' : '-', pond.p2 ? '2' : '-', pond.pred, silenced ? " M" : "  ");
  }
  lcd.setCursor(0, 0); lcd.print(l1); for (int i = strlen(l1); i < 16; i++) lcd.print(' ');
  lcd.setCursor(0, 1); lcd.print(l2); for (int i = strlen(l2); i < 16; i++) lcd.print(' ');
}

void checkUsb() {              // laptop backup: "CMD,P1,ON,30" or "SILENCE"
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      line.trim(); line.toUpperCase();
      if (line == "SILENCE") silenceAlarm("USB");
      else if (line.startsWith("CMD,")) { String cmd = line.substring(4); int k = cmd.indexOf(','); String v = k < 0 ? cmd : cmd.substring(0, k);
        if (allowedVerb(v)) { queueCommand(cmd); addEvent(0, "Command sent (USB): " + cmd); } }
      line = "";
    } else line += c;
  }
}

// =============================================================================
void setup() {
  Serial.begin(115200); delay(300);
  Serial.println("\n=== HOUSE UNIT starting ===");
  pinMode(PIN_BUZZER, OUTPUT); pinMode(PIN_VOICE, OUTPUT);
  pinMode(PIN_LED_GREEN, OUTPUT); pinMode(PIN_LED_YELLOW, OUTPUT); pinMode(PIN_LED_RED, OUTPUT);
  pinMode(PIN_SILENCE, INPUT_PULLUP);
  Wire.begin(21, 22); lcd.init(); lcd.backlight();
  setLeds(1, 1, 1); digitalWrite(PIN_BUZZER, HIGH); delay(150); digitalWrite(PIN_BUZZER, LOW); delay(250); setLeds(0, 0, 0);

  prefs.begin("house", false);
  nightNo = prefs.getUInt("night", 0);
  limWaterMax = prefs.getFloat("wMax", 32); limWaterMin = prefs.getFloat("wMin", 20);
  limPhMin = prefs.getFloat("phMin", 6.5); limPhMax = prefs.getFloat("phMax", 9.0); limAirMax = prefs.getFloat("aMax", 38);
  nextCmdId = 1000 + (esp_random() % 50000);

  fsOk = LittleFS.begin(true);                          // true = format on first use
  if (fsOk) LittleFS.mkdir("/n");
  Serial.printf("Flash storage: %s (%u / %u bytes used)\n", fsOk ? "ok" : "FAILED", fsOk ? LittleFS.usedBytes() : 0, fsOk ? LittleFS.totalBytes() : 0);

  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, PIN_LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) { Serial.println("LoRa MISSING - check wiring (3.3V only!)"); lcd.print("LoRa not found!"); }
  else { LoRa.setSyncWord(LORA_SYNC_WORD); LoRa.setSpreadingFactor(LORA_SF); LoRa.enableCrc(); }

  // WiFi: own hotspot always; optionally also join an internet WiFi
  uint8_t mac[6]; WiFi.macAddress(mac);
  char ssid[32]; snprintf(ssid, sizeof(ssid), "%s-%02X%02X", AP_SSID_PREFIX, mac[4], mac[5]); apSsid = ssid;
  if (strlen(STA_SSID)) { WiFi.mode(WIFI_AP_STA); WiFi.begin(STA_SSID, STA_PASSWORD); } else WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, AP_PASSWORD);
  Serial.printf("WiFi hotspot: %s  password: %s  open http://%s\n", ssid, AP_PASSWORD, WiFi.softAPIP().toString().c_str());
  MDNS.begin(MDNS_NAME);
  setupWeb();
  addEvent(0, String("House unit ready - WiFi ") + ssid);
}

void loop() {
  static uint32_t lastLcd = 0, lastBlink = 0, lastBtn = 0, lastUsbJson = 0;
  static bool blink = false;
  static uint32_t lastSeqPrinted = 0;

  checkRadio();
  serviceCommands();
  server.handleClient();
  checkUsb();

  if (strlen(STA_SSID) && WiFi.status() == WL_CONNECTED && staIp == "") { staIp = WiFi.localIP().toString(); addEvent(0, "Internet WiFi joined: " + staIp); }

  bool ns_ = noSignal(), alarm = alarmOn();
  if (ns_ && !wasNoSignal) addEvent(2, "NO SIGNAL from pond for 30 s");
  if (!ns_ && wasNoSignal) addEvent(0, "Pond signal back");
  wasNoSignal = ns_;

  // Silence button
  if (digitalRead(PIN_SILENCE) == LOW && millis() - lastBtn > 400) { lastBtn = millis(); silenceAlarm("button"); }
  if (silenced && (!alarm || millis() - silencedAt > SILENCE_MS)) {
    if (alarm) { addEvent(2, "Silence over - pond still in danger"); alarmSince = millis(); }
    silenced = false;
  }
  if (alarm && !wasAlarm) {
    alarmSince = millis(); lastVoiceMs = 0;
    pushNotify(pond.fail ? "Aerator FAILED" : "Pond oxygen DANGER",
               pond.fail ? "Pump ON but no water flow. Backup pump started. Go to the pond."
                         : "Danger score " + String(pond.score) + "/10 at " + hhmm(pond.minute) + ". Both aerators ON. Check the pond.");
  }
  wasAlarm = alarm;
  bool escalated = alarm && !silenced && millis() - alarmSince > ESCALATE_MS;

  // LEDs + buzzer
  uint32_t period = escalated ? 150 : 400;
  if (millis() - lastBlink > period) {
    lastBlink = millis(); blink = !blink;
    if (!haveData)            setLeds(0, blink, 0);
    else if (ns_)             setLeds(0, blink, blink);
    else if (alarm)           setLeds(0, 0, silenced ? 1 : blink);
    else if (pond.level == 1) setLeds(0, 1, 0);
    else                      setLeds(1, 0, 0);
    bool beep = false;
    if (alarm && !silenced) beep = blink;
    else if (ns_ && (millis() / 400) % 25 == 0) beep = true;          // chirp every ~10 s
    digitalWrite(PIN_BUZZER, beep);
  }
  if (alarm && !silenced && (lastVoiceMs == 0 || millis() - lastVoiceMs > VOICE_REPEAT_MS)) playVoice();

  if (millis() - lastLcd > 500) { lastLcd = millis(); showLcd(); }

  // USB live JSON (laptop backup) once per new packet, or every 2 s
  if ((haveData && pond.seq != lastSeqPrinted) || millis() - lastUsbJson > 2000) {
    lastSeqPrinted = pond.seq; lastUsbJson = millis(); Serial.println(liveJson());
  }
}

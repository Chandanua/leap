/*
 * =====================================================================================
 *  USIRU  -  HOUSE UNIT  (ESP2)                 alarm box in the farmer's house
 * =====================================================================================
 *  Board : ESP32 Dev Module (ESP32 DevKit V1, 30 pins), Arduino IDE, "esp32 by Espressif"
 *  Libs  : LoRa (Sandeep Mistry)  + core: WiFi, WebServer, ArduinoOTA, Update, HTTPUpdate, ESPmDNS, SPI
 *  Power : power bank through USB. No LCD.
 *
 *  WIRING (GPIO numbers)
 *  ---------------------------------------------------------------------------------
 *  LoRa RA-02 433 MHz   -> NSS 5, SCK 18, MOSI 23, MISO 19, RST 14   (DIO0 not used, polled)
 *  BLUE LED             -> GPIO 13 -> 100 ohm -> GND   (replaces green; long leg to GPIO side)
 *  YELLOW LED           -> GPIO 32 -> 220 ohm -> GND   (long leg to GPIO side)
 *  RED LED              -> GPIO 33 -> 220 ohm -> GND   (long leg to GPIO side)
 *  Buzzer +             -> GPIO 27      (- to GND)
 *
 *  LAMPS: BLUE = pond fine (slow blink = waiting for first pond message)
 *         YELLOW steady = careful tonight, YELLOW blinking = pond link lost
 *         RED steady = danger forecast, RED fast blink + buzzer = get up now
 *  TEST : type TEST in Serial Monitor (115200, Newline) -> each LED + buzzer one by one
 *  "I'm awake" button   -> GPIO 4 to GND (INPUT_PULLUP)
 *
 *  NETWORK (prototype - passwords are in the open on purpose)
 *  ---------------------------------------------------------------------------------
 *  Hotspot (always on)  : SSID "USIRU-HOUSE"  password "usiru1234"   page http://192.168.4.1
 *  Home/phone WiFi      : WIFI_SSID / WIFI_PASS below (or command WIFI <ssid> <pass>)
 *  Web login (cmd/OTA)  : user "admin"  password "usiru1234"
 *  ArduinoOTA           : host "usiru-house", password "usiru-ota"
 *  Web OTA              : http://192.168.4.1/update
 *  Internet OTA         : command "OTA" downloads OTA_URL when the board has internet over WiFi
 *
 *  Matches USIRU-POND 1.1.0 (same LoRa 433 MHz / SF10 / sync 0x58 / CRC, same U8 packet).
 *  RA-02 RST on GPIO 14 is optional: if it is not wired, nothing breaks.
 *  Packet from the pond: U8,seq,tonight,live,alarm,DOx10,dangerMinuteOfDay,flags,hh:mm
 *    tonight/live 0=GREEN 1=YELLOW 2=RED; flags 1=pump fault 2=low water 4=turnover
 *    8=no GSM 16=power window on
 *  We send: U8A,<lastSeq> (acknowledge) and U8H (heartbeat every 60 s)
 * =====================================================================================
 */

#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <HTTPUpdate.h>
#include <LoRa.h>
#include "esp_system.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

// ------------------------------------------------------------------ version + secrets
#define FW_VERSION   "USIRU-HOUSE 1.2.1"
#define AP_SSID      "USIRU-HOUSE"
#define AP_PASS      "usiru1234"
#define WIFI_SSID    "git-push-and-pray"
#define WIFI_PASS    "pray12345"
#define WEB_USER     "admin"
#define WEB_PASS     "usiru1234"
#define OTA_HOST     "usiru-house"
#define OTA_PASS     "usiru-ota"
#define OTA_URL      "https://github.com/Chandanua/leap/releases/latest/download/UsiruHouse.ino.bin"

// ------------------------------------------------------------------ pins
#define PIN_LORA_NSS   5
#define PIN_LORA_SCK  18
#define PIN_LORA_MOSI 23
#define PIN_LORA_MISO 19
#define PIN_LORA_RST  14
#define PIN_BLUE      13      // blue LED in place of green
#define PIN_YELLOW    32
#define PIN_RED       33
#define PIN_BUZZER    27
#define PIN_BTN        4
#define LORA_FREQ     433E6

const char *RISK_TXT[] = {"GREEN", "YELLOW", "RED"};
Preferences prefs;
WebServer web(80);

// ------------------------------------------------------------------ last packet
struct Pkt {
  bool valid = false;
  uint32_t seq = 0; int tonight = 0, live = 0, alarm = 0, do10 = 0, dangerMin = -1, flags = 0;
  String time = "--:--";
  int rssi = 0;
} P;

bool loraOk = false;
unsigned long lastPktAt = 0, prevPktAt = 0, normalIv = 60000;
unsigned long hbAt = 0, ackAt = 0, ackStart = 0, txGuard = 0;
bool muted = false, acking = false;
int prevAlarm = 0, prevPower = -1;
String logLines[12]; int logN = 0;
String wifiSsid, wifiPass, otaUrl, otaStatus;
bool staOk = false;

void addLog(const String &s) {
  for (int i = 11; i > 0; i--) logLines[i] = logLines[i - 1];
  logLines[0] = s; if (logN < 12) logN++;
}

// ------------------------------------------------------------------ LoRa
void loraBegin() {
  SPI.begin(PIN_LORA_SCK, PIN_LORA_MISO, PIN_LORA_MOSI, PIN_LORA_NSS);
  LoRa.setPins(PIN_LORA_NSS, PIN_LORA_RST, -1);
  if (!LoRa.begin(LORA_FREQ)) { Serial.println("LoRa: MISSING"); return; }
  LoRa.setSyncWord(0x58); LoRa.setSpreadingFactor(10); LoRa.enableCrc();
  loraOk = true; Serial.println("LoRa: OK 433 MHz SF10 sync 0x58");
}
void loraSend(const String &s) {
  if (!loraOk || millis() < txGuard) return;
  LoRa.beginPacket(); LoRa.print(s); LoRa.endPacket(true);   // async
  txGuard = millis() + 700;
  Serial.println("LoRa -> " + s);
}

bool parsePacket(const String &p) {   // U8,seq,tonight,live,alarm,DOx10,danger,flags,hh:mm
  if (!p.startsWith("U8,")) return false;
  String f[9]; int n = 0, start = 0;
  for (int i = 0; i <= (int)p.length() && n < 9; i++) {
    if (i == (int)p.length() || p[i] == ',') { f[n++] = p.substring(start, i); start = i + 1; }
  }
  if (n < 9) return false;
  P.seq = f[1].toInt(); P.tonight = constrain(f[2].toInt(), 0, 2); P.live = constrain(f[3].toInt(), 0, 2);
  P.alarm = f[4].toInt(); P.do10 = f[5].toInt(); P.dangerMin = f[6].toInt(); P.flags = f[7].toInt(); P.time = f[8];
  P.valid = true;
  return true;
}

void loraLoop() {
  if (!loraOk) return;
  unsigned long now = millis();
  if (now >= txGuard) {
    int sz = LoRa.parsePacket();
    if (sz) {
      String p; while (LoRa.available()) p += (char)LoRa.read();
      int rssi = LoRa.packetRssi();
      Serial.printf("LoRa <- %s  (RSSI %d)\n", p.c_str(), rssi);
      if (parsePacket(p)) {
        P.rssi = rssi;
        if (lastPktAt) { unsigned long iv = now - lastPktAt; if (iv > 1500 && iv < 120000) normalIv = (normalIv * 3 + iv) / 4; }
        prevPktAt = lastPktAt; lastPktAt = now;
        if (P.alarm == 1 && prevAlarm == 0) { muted = false; acking = false; addLog(P.time + " NEW ALARM"); }   // new alarm un-mutes
        if (P.alarm == 0 && acking) { acking = false; addLog(P.time + " pond confirmed ack"); }
        bool pw = P.flags & 16;
        if (prevPower >= 0 && pw != (bool)prevPower) { addLog(P.time + (pw ? " 3-phase power back" : " 3-phase POWER CUT")); Serial.println(pw ? "3-phase power back" : "3-phase POWER CUT"); }
        prevPower = pw ? 1 : 0;
        prevAlarm = P.alarm;
      }
    }
  }
  // acknowledge: send U8A every 1.5 s until alarm=0 (max 60 s)
  if (acking && now - ackAt >= 1500) {
    ackAt = now;
    if (now - ackStart > 60000) { acking = false; Serial.println("ACK: gave up after 60 s"); }
    else loraSend("U8A," + String(P.seq));
  }
  // heartbeat
  if (now - hbAt >= 60000) { hbAt = now; loraSend("U8H"); }
}

// ------------------------------------------------------------------ LEDs / buzzer
bool linkLost() {
  unsigned long lim = max(15000UL, 5 * normalIv);
  return !P.valid ? (millis() > 30000) : (millis() - lastPktAt > lim);
}
bool alarmState() { return P.valid && !linkLost() && (P.alarm == 1 || P.live == 2 || (P.flags & 4)); }

void outputsLoop() {
  unsigned long now = millis();
  bool g = false, y = false, r = false, buz = false;
  if (!P.valid && !linkLost()) {
    g = (now / 1000) % 2;                                   // slow blue blink: waiting for pond
  } else if (linkLost()) {
    y = (now / 500) % 2;                                    // blink yellow
    buz = !muted && (now % 60000) < 150;                    // one beep a minute
  } else if (alarmState()) {
    r = (now / 150) % 2;                                    // fast red blink
    buz = !muted && (now % 2000) < 700;                     // 0.7 s every 2 s
  } else if (P.valid && P.tonight == 2 && P.alarm == 0) {
    r = true;                                               // danger forecast tonight, no alarm yet
  } else if (P.valid && (P.tonight == 1 || P.live == 1)) {
    y = true;
  } else if (P.valid) {
    g = true;
  }
  digitalWrite(PIN_BLUE, g); digitalWrite(PIN_YELLOW, y); digitalWrite(PIN_RED, r);
  digitalWrite(PIN_BUZZER, buz);
}

void pressAwake(const String &by) {
  muted = true;
  if (P.valid) { acking = true; ackStart = millis(); ackAt = 0; }
  addLog(P.time + " button (" + by + ")");
  Serial.println("Button pressed (" + by + ")");
  Serial.println("Muted locally, sending ACK to pond");
}

unsigned long btnDownAt = 0; bool btnPrev = false;
void buttonLoop() {
  bool down = digitalRead(PIN_BTN) == LOW;
  if (down && !btnPrev) btnDownAt = millis();
  if (!down && btnPrev && millis() - btnDownAt > 40) pressAwake("button");
  btnPrev = down;
}

// ------------------------------------------------------------------ Web + OTA
const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html lang="kn"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>USIRU House</title>
<style>body{margin:0;font-family:"Noto Sans Kannada","Nirmala UI",system-ui,sans-serif;background:#0b1622;color:#e6f0f7}
header{padding:12px 16px;background:#10263a;display:flex;justify-content:space-between;align-items:center}h1{font-size:18px;margin:0}
main{padding:12px;max-width:640px;margin:auto}.card{background:#132e45;border-radius:12px;padding:14px;margin:10px 0}
.big{font-size:34px;font-weight:700}.g{color:#3ddc84}.y{color:#ffcc33}.r{color:#ff5c5c}.k{font-size:12px;opacity:.7}
button{font:inherit;padding:14px 18px;border-radius:10px;border:0;background:#1f6feb;color:#fff;width:100%;font-size:18px}
button.alt{background:#2b4257;width:auto;font-size:14px;padding:8px 12px}pre{white-space:pre-wrap;font-size:12px}a{color:#7cc4ff}</style></head><body>
<header><h1>ಉಸಿರು · ಮನೆ ಘಟಕ</h1><button class="alt" onclick="kn=!kn;draw()">ಕನ್ನಡ / EN</button></header><main>
<div class="card"><div class="k" id="l1"></div><div class="big" id="st">--</div><div id="sub"></div></div>
<button onclick="ack()" id="bt">ನಾನು ಎದ್ದಿದ್ದೇನೆ (I'm awake)</button>
<div class="card"><div class="k" id="l2"></div><pre id="log"></pre></div>
<div class="card"><b>OTA</b> · <a href="/update">/update</a> · <button class="alt" onclick="cmd('OTA')">Internet OTA</button> <pre id="out"></pre></div>
<div class="k" id="ver"></div></main><script>
let kn=true,S={};const RK=[["ಸುರಕ್ಷಿತ","SAFE","g"],["ಎಚ್ಚರ","CAREFUL","y"],["ಅಪಾಯ","DANGER","r"]];function t(a,b){return kn?a:b}
function draw(){if(!S.ver)return;document.getElementById('ver').textContent=S.ver;
document.getElementById('l1').textContent=t('ಕೆರೆಯ ಸ್ಥಿತಿ','Pond status');document.getElementById('l2').textContent=t('ಇತ್ತೀಚಿನ ಘಟನೆಗಳು','Recent events');
let st,cls;if(S.link==0){st=t('ಕೆರೆ ಸಂಪರ್ಕ ಕಡಿದಿದೆ','Pond link lost');cls='y'}else if(S.alarmState){st=t('ಎಚ್ಚರಿಕೆ! ಕೆರೆ ನೋಡಿ','ALARM! Check pond');cls='r'}else{const R=RK[Math.max(S.live,S.tonight)];st=t(R[0],R[1]);cls=R[2]}
const e=document.getElementById('st');e.textContent=st;e.className='big '+cls;
document.getElementById('sub').innerHTML=t('ಆಮ್ಲಜನಕ ','Oxygen ')+(S.do/10).toFixed(1)+' mg/L · '+t('ಕೆರೆ ಸಮಯ ','pond time ')+S.time+(S.danger?' · '+t('ಅಪಾಯದ ಸಮಯ ','danger at ')+S.danger:'')+' · '+t('3-ಫೇಸ್ ','3-phase ')+(S.power?'ON':'off')+' · RSSI '+S.rssi+(S.muted?' · '+t('ಶಬ್ದ ನಿಲ್ಲಿಸಲಾಗಿದೆ','muted'):'');
document.getElementById('log').textContent=S.log.join('\n')}
async function poll(){try{S=await (await fetch('/api/status')).json();draw()}catch(e){}}
async function ack(){await fetch('/api/ack');poll()}
async function cmd(c){const r=await fetch('/api/cmd?c='+encodeURIComponent(c));document.getElementById('out').textContent=await r.text()}
poll();setInterval(poll,1500)</script></body></html>)HTML";

const char UPDATE_PAGE[] PROGMEM = R"HTML(<!DOCTYPE html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>USIRU OTA</title><style>body{font-family:system-ui;background:#0b1622;color:#e6f0f7;padding:20px}button,input{font:inherit;padding:8px}</style></head><body>
<h2>USIRU house unit - firmware update</h2><p>Arduino IDE: Sketch &gt; Export Compiled Binary, then pick the <b>.ino.bin</b> file.</p>
<form method="POST" action="/update" enctype="multipart/form-data"><input type="file" name="fw" accept=".bin"><button>Upload &amp; flash</button></form>
<p><a href="/" style="color:#7cc4ff">back</a></p></body></html>)HTML";

String hhmm(int m) { if (m < 0) return ""; char b[6]; snprintf(b, 6, "%02d:%02d", (m / 60) % 24, m % 60); return b; }

String statusJson() {
  String j = "{\"ver\":\"" FW_VERSION "\",";
  j += "\"valid\":" + String(P.valid ? 1 : 0) + ",\"link\":" + String(linkLost() ? 0 : 1) + ",";
  j += "\"seq\":" + String(P.seq) + ",\"tonight\":" + String(P.tonight) + ",\"live\":" + String(P.live) + ",\"alarm\":" + String(P.alarm) + ",";
  j += "\"alarmState\":" + String(alarmState() ? 1 : 0) + ",\"do\":" + String(P.do10) + ",\"danger\":\"" + hhmm(P.dangerMin) + "\",";
  j += "\"flags\":" + String(P.flags) + ",\"time\":\"" + P.time + "\",\"power\":" + String((P.flags & 16) ? 1 : 0) + ",\"rssi\":" + String(P.rssi) + ",\"muted\":" + String(muted ? 1 : 0) + ",";
  j += "\"lora\":" + String(loraOk ? 1 : 0) + ",\"ageS\":" + String(P.valid ? (long)((millis() - lastPktAt) / 1000) : -1L) + ",";
  j += "\"wifi\":\"" + String(staOk ? WiFi.localIP().toString() : String("hotspot only")) + "\",\"log\":[";
  for (int i = 0; i < logN; i++) { if (i) j += ","; j += "\"" + logLines[i] + "\""; }
  j += "]}";
  return j;
}

String statusText() {
  String s = String(FW_VERSION) + "\n";
  if (!P.valid) s += "No packet from pond yet\n";
  else s += "Pond " + P.time + "  tonight " + RISK_TXT[P.tonight] + "  live " + RISK_TXT[P.live] + "  alarm " + String(P.alarm) +
            "  DO " + String(P.do10 / 10.0, 1) + "  danger " + hhmm(P.dangerMin) + "  flags " + String(P.flags) + "  RSSI " + String(P.rssi) +
            "  age " + String((millis() - lastPktAt) / 1000) + "s" +
            "  3-phase " + ((P.flags & 16) ? "ON" : "off") + "\n";
  s += String("Link ") + (linkLost() ? "LOST" : "ok") + "  muted " + (muted ? "yes" : "no") + "  LoRa " + (loraOk ? "OK" : "MISSING") +
       "  WiFi " + (staOk ? WiFi.localIP().toString() : String("hotspot only")) + "\n";
  return s;
}

void otaFromInternet() {
  if (WiFi.status() != WL_CONNECTED) { otaStatus = "No internet WiFi. Use WIFI <ssid> <pass> first."; return; }
  WiFiClientSecure client; client.setInsecure();
  httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  t_httpUpdate_return r = httpUpdate.update(client, otaUrl);
  otaStatus = r == HTTP_UPDATE_FAILED ? String("OTA failed: ") + httpUpdate.getLastErrorString() : (r == HTTP_UPDATE_NO_UPDATES ? String("No update") : String("OTA ok"));
}

void saveWifi() { prefs.begin("usiruh", false); prefs.putString("wssid", wifiSsid); prefs.putString("wpass", wifiPass); prefs.putString("ota", otaUrl); prefs.end(); }

// ------------------------------------------------------------------ hardware self-test
const char *ledName(int pin) { return pin == PIN_BLUE ? "BLUE (GPIO 13)" : pin == PIN_YELLOW ? "YELLOW (GPIO 32)" : "RED (GPIO 33)"; }
void allOff() { digitalWrite(PIN_BLUE, LOW); digitalWrite(PIN_YELLOW, LOW); digitalWrite(PIN_RED, LOW); digitalWrite(PIN_BUZZER, LOW); }
void pulse(int pin, unsigned ms) { allOff(); Serial.printf("  %s ON\n", pin == PIN_BUZZER ? "BUZZER (GPIO 27)" : ledName(pin)); digitalWrite(pin, HIGH); delay(ms); digitalWrite(pin, LOW); delay(200); }
String selfTest() {
  Serial.println("TEST: each part turns on alone for 1 s. Watch which one stays dark.");
  int leds[3] = {PIN_BLUE, PIN_YELLOW, PIN_RED};
  for (int i = 0; i < 3; i++) pulse(leds[i], 1000);
  pulse(PIN_BUZZER, 300);
  String s = "LoRa " + String(loraOk ? "OK" : "MISSING (check NSS 5, SCK 18, MOSI 23, MISO 19, RST 14, 3V3, GND)") + "\n";
  s += "Button GPIO 4 now " + String(digitalRead(PIN_BTN) == LOW ? "PRESSED" : "up") + " (press it: Serial prints 'button')\n";
  s += "If a LED stayed dark: flip it (long leg to the GPIO side) or check its resistor/pin.";
  return s;
}

String handleCommand(String c) {
  c.trim(); String up = c; up.toUpperCase();
  String arg = c.indexOf(' ') > 0 ? c.substring(c.indexOf(' ') + 1) : ""; arg.trim();
  if (up == "STATUS" || up == "DIAG") {
    String s = statusText();
    if (up == "DIAG") s += "Button " + String(digitalRead(PIN_BTN) == LOW ? "PRESSED" : "up") + "  free heap " + String(ESP.getFreeHeap()) + "\n";
    return s;
  }
  if (up == "TEST") return selfTest();
  if (up == "BLUE" || up == "YELLOW" || up == "RED" || up == "BUZZ") {
    int pin = up == "BLUE" ? PIN_BLUE : up == "YELLOW" ? PIN_YELLOW : up == "RED" ? PIN_RED : PIN_BUZZER;
    pulse(pin, 3000); return up + " was on for 3 s";
  }
  if (up == "OK" || up == "ACK") { pressAwake("command"); return "Muted, ACK sent to pond"; }
  if (up.startsWith("WIFI ")) { int sp = arg.indexOf(' '); wifiSsid = sp > 0 ? arg.substring(0, sp) : arg; wifiPass = sp > 0 ? arg.substring(sp + 1) : ""; saveWifi(); WiFi.disconnect(); WiFi.begin(wifiSsid.c_str(), wifiPass.c_str()); return "WiFi joining " + wifiSsid; }
  if (up.startsWith("OTAURL ")) { otaUrl = arg; saveWifi(); return "OTA URL " + otaUrl; }
  if (up == "OTA") { otaFromInternet(); return otaStatus; }
  if (up == "REBOOT") { ESP.restart(); return "rebooting"; }
  return "Commands: STATUS DIAG TEST BLUE YELLOW RED BUZZ OK WIFI <ssid> <pass> OTA OTAURL <url> REBOOT";
}

bool needAuth() { if (!web.authenticate(WEB_USER, WEB_PASS)) { web.requestAuthentication(); return true; } return false; }

void webBegin() {
  prefs.begin("usiruh", true);
  wifiSsid = prefs.getString("wssid", WIFI_SSID); wifiPass = prefs.getString("wpass", WIFI_PASS); otaUrl = prefs.getString("ota", OTA_URL);
  prefs.end();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // lower WiFi current: stops power-bank brownout reboots
  Serial.printf("Hotspot: %s / %s  ->  http://%s\n", AP_SSID, AP_PASS, WiFi.softAPIP().toString().c_str());
  if (wifiSsid.length()) WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  web.on("/", []() { web.send_P(200, "text/html; charset=utf-8", PAGE); });
  web.on("/api/status", []() { web.sendHeader("Access-Control-Allow-Origin", "*"); web.send(200, "application/json", statusJson()); });
  web.on("/api/ack", []() { pressAwake("web"); web.send(200, "text/plain", "ok"); });
  web.on("/api/cmd", []() { if (needAuth()) return; web.send(200, "text/plain; charset=utf-8", handleCommand(web.arg("c"))); });
  web.on("/update", HTTP_GET, []() { if (needAuth()) return; web.send_P(200, "text/html", UPDATE_PAGE); });
  web.on("/update", HTTP_POST, []() {
    bool ok = !Update.hasError();
    web.send(200, "text/plain", ok ? "Update OK. Rebooting..." : "Update FAILED");
    delay(500); if (ok) ESP.restart();
  }, []() {
    HTTPUpload &u = web.upload();
    if (u.status == UPLOAD_FILE_START) { if (!web.authenticate(WEB_USER, WEB_PASS)) return; Serial.println("Web OTA: " + u.filename); if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial); }
    else if (u.status == UPLOAD_FILE_WRITE) { if (Update.write(u.buf, u.currentSize) != u.currentSize) Update.printError(Serial); }
    else if (u.status == UPLOAD_FILE_END) { if (Update.end(true)) Serial.printf("Web OTA done: %u bytes\n", u.totalSize); else Update.printError(Serial); }
  });
  web.begin();
  ArduinoOTA.setHostname(OTA_HOST);
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() { Serial.println("ArduinoOTA start"); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("ArduinoOTA error %u\n", e); });
  ArduinoOTA.begin();
  MDNS.begin(OTA_HOST);
  MDNS.addService("http", "tcp", 80);
}

unsigned long wifiCheckAt = 0;
void wifiLoop() {
  web.handleClient();
  ArduinoOTA.handle();
  if (millis() - wifiCheckAt > 5000) {
    wifiCheckAt = millis();
    bool ok = WiFi.status() == WL_CONNECTED;
    if (ok && !staOk) Serial.println("WiFi: connected, IP " + WiFi.localIP().toString());
    staOk = ok;
  }
}

String serialBuf;
void serialLoop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') { if (serialBuf.length()) { Serial.print(handleCommand(serialBuf)); Serial.println(); serialBuf = ""; } }
    else if (serialBuf.length() < 200) serialBuf += c;
  }
}

// ------------------------------------------------------------------ SETUP / LOOP
void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);   // prototype on power bank: don't reboot on WiFi current dips
  Serial.begin(115200);
  delay(300);
  Serial.println("\n\n===== " FW_VERSION " =====");
  esp_reset_reason_t rr = esp_reset_reason();
  Serial.printf("Reset reason: %d%s\n", (int)rr, rr == ESP_RST_BROWNOUT ? "  (BROWNOUT: power too weak, use a better USB cable/power bank)" : "");
  pinMode(PIN_BLUE, OUTPUT); pinMode(PIN_YELLOW, OUTPUT); pinMode(PIN_RED, OUTPUT); pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BTN, INPUT_PULLUP);
  // LED sweep test at boot (only time we use delay)
  int leds[3] = {PIN_BLUE, PIN_YELLOW, PIN_RED};
  const char *nm[3] = {"BLUE", "YELLOW", "RED"};
  for (int i = 0; i < 3; i++) { Serial.printf("Boot test: %s\n", nm[i]); digitalWrite(leds[i], HIGH); delay(400); digitalWrite(leds[i], LOW); }
  digitalWrite(PIN_BUZZER, HIGH); delay(100); digitalWrite(PIN_BUZZER, LOW);
  loraBegin();
  delay(200);                                  // let the supply settle before WiFi starts
  webBegin();
  addLog("boot");
  Serial.println("Ready. Type STATUS or TEST");
}

void loop() {
  serialLoop();
  loraLoop();
  buttonLoop();
  outputsLoop();
  wifiLoop();
  delay(2);
}

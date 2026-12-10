// gsm.h  -  SIMCom A7670C driver: SMS out, phone calls, SMS commands in, missed-call acknowledge.
// -----------------------------------------------------------------------------
// Non-blocking: tick() runs a small state machine, so the pumps and sensors never wait
// for the modem. Every 20 s it asks the modem for SIM status, network and signal.
//   state: 0 off (disabled / no number)  1 modem not answering  2 no SIM  3 searching network  4 READY
//   csq:   signal 0..31 (99 = unknown). 10+ is fine for SMS, 15+ is good.
// Wiring: A7670C TX -> ESP32 GPIO16, A7670C RX -> GPIO17, common GND,
//         its own 5V 2A supply (it draws up to 2 A in short bursts when sending).
// -----------------------------------------------------------------------------
#pragma once
#include <Arduino.h>

class GsmModem {
 public:
  typedef void (*TextFn)(const String& a, const String& b);
  typedef void (*NumFn)(const String& number);
  typedef void (*NoteFn)(const String& msg);

  uint8_t state = 0;  int csq = 99;  uint32_t smsSent = 0, smsFailed = 0;

  void begin(int rxPin, int txPin, TextFn onSms, NumFn onIncomingCall, NumFn onAnswered, NoteFn note) {
    onSms_ = onSms; onCall_ = onIncomingCall; onAnswered_ = onAnswered; note_ = note;
    ser_.begin(115200, SERIAL_8N1, rxPin, txPin);
    enabled_ = true; initStep_ = 0; nextMs_ = millis() + 3000;      // modem needs a few seconds after power-up
  }
  bool ready() const { return state == 4; }
  bool busy()  const { return job_ != J_NONE || qn_ > 0; }

  bool sms(const String& to, const String& text) { return push(J_SMS, to, text, 0); }
  bool call(const String& to, uint32_t ringMs)   { return push(J_CALL, to, "", ringMs); }

  // true if `number` is the same phone as `wanted` (compares the last 10 digits)
  static bool sameNumber(const String& number, const String& wanted) {
    String a = digits(number), b = digits(wanted);
    if (a.length() < 10 || b.length() < 10) return false;
    return a.substring(a.length() - 10) == b.substring(b.length() - 10);
  }

  void tick() {
    if (!enabled_) { state = 0; return; }
    readModem();
    uint32_t now = millis();
    // ---- start-up commands, one every 400 ms ----
    if (initStep_ < 7) {
      if (now < nextMs_) return;
      const char* cmds[] = {"AT", "ATE0", "AT+CMGF=1", "AT+CSCS=\"GSM\"", "AT+CNMI=2,2,0,0,0", "AT+CLIP=1", "AT+CMEE=1"};
      ser_.print(cmds[initStep_]); ser_.print("\r"); initStep_++; nextMs_ = now + 400; return;
    }
    // ---- running job ----
    switch (job_) {
      case J_SMS:
        if (stage_ == 0) { ser_.print("AT+CMGS=\""); ser_.print(cur_.to); ser_.print("\"\r"); stage_ = 1; prompt_ = false; deadline_ = now + 6000; }
        else if (stage_ == 1 && prompt_) { ser_.print(cur_.text); ser_.write(26); stage_ = 2; deadline_ = now + 45000; }
        else if (stage_ == 3) { smsSent++; finish("SMS sent to " + mask(cur_.to)); }
        else if (stage_ == 4 || now > deadline_) { smsFailed++; ser_.write(27); finish("SMS FAILED to " + mask(cur_.to)); }
        return;
      case J_CALL:
        if (stage_ == 0) { ser_.print("ATD"); ser_.print(cur_.to); ser_.print(";\r"); stage_ = 1; deadline_ = now + cur_.ringMs;
                           if (note_) note_("Calling " + mask(cur_.to)); }
        else if (stage_ == 2 || now > deadline_) { ser_.print("ATH\r"); finish("Call ended"); }
        return;
      default: break;
    }
    // ---- idle: start the next queued job, or poll status ----
    if (qn_ > 0 && state == 4 && now > nextMs_) {
      cur_ = q_[0];
      for (int i = 1; i < qn_; i++) { q_[i - 1] = q_[i]; }
      qn_--; job_ = cur_.type; stage_ = 0; return;
    }
    if (qn_ > 0 && state != 4 && now - q_[0].queuedMs > 180000UL) {        // network never came: drop it
      if (note_) { note_("SMS/call dropped - no network for 3 min"); }
      smsFailed++;
      for (int i = 1; i < qn_; i++) { q_[i - 1] = q_[i]; }
      qn_--;
    }
    if (now - lastPoll_ > 5000) {
      lastPoll_ = now;
      const char* polls[] = {"AT+CSQ", "AT+CPIN?", "AT+CREG?", "AT+CEREG?"};
      ser_.print(polls[pollIdx_]); ser_.print("\r"); pollIdx_ = (pollIdx_ + 1) % 4;
      if (pollIdx_ == 0) updateState();
    }
  }

 private:
  enum JobType : uint8_t { J_NONE, J_SMS, J_CALL };
  struct Job { JobType type; String to, text; uint32_t ringMs, queuedMs; };
  HardwareSerial ser_{2};
  bool enabled_ = false, prompt_ = false, smsBodyNext_ = false;
  bool modemSeen_ = false, simOk_ = false, creg_ = false, cereg_ = false;
  int initStep_ = 99, pollIdx_ = 0, qn_ = 0; uint8_t stage_ = 0;
  uint32_t nextMs_ = 0, deadline_ = 0, lastPoll_ = 0, lastRingMs_ = 0, lastAnySeenMs_ = 0;
  JobType job_ = J_NONE; Job cur_, q_[4];
  String line_, smsFrom_;
  TextFn onSms_ = nullptr; NumFn onCall_ = nullptr, onAnswered_ = nullptr; NoteFn note_ = nullptr;

  static String digits(const String& s) { String d; for (unsigned i = 0; i < s.length(); i++) if (isDigit(s[i])) d += s[i]; return d; }
  static String mask(const String& n) { return n.length() > 4 ? "..." + n.substring(n.length() - 4) : n; }
  static String quoted(const String& s) { int a = s.indexOf('"'); int b = s.indexOf('"', a + 1); return (a >= 0 && b > a) ? s.substring(a + 1, b) : String(""); }

  bool push(JobType t, const String& to, const String& text, uint32_t ringMs) {
    if (!enabled_ || qn_ >= 4) return false;
    q_[qn_++] = {t, to, text, ringMs, millis()}; return true;
  }
  void finish(const String& msg) { if (note_) note_(msg); job_ = J_NONE; stage_ = 0; nextMs_ = millis() + 1500; }

  void updateState() {
    uint8_t old = state;
    if (!modemSeen_ || millis() - lastAnySeenMs_ > 60000UL) state = 1;
    else if (!simOk_) state = 2;
    else if (!(creg_ || cereg_)) state = 3;
    else state = 4;
    if (state != old && note_) {
      const char* names[] = {"off", "modem not answering", "NO SIM card", "searching network", "READY (SIM + network ok)"};
      note_(String("Phone module: ") + names[state] + (state == 4 ? " signal " + String(csq) + "/31" : ""));
    }
  }

  void readModem() {
    while (ser_.available()) {
      char c = ser_.read();
      if (c == '>' && job_ == J_SMS && stage_ == 1) { prompt_ = true; continue; }
      if (c == '\r') continue;
      if (c == '\n') { line_.trim(); if (line_.length()) handleLine(line_); line_ = ""; }
      else if (line_.length() < 200) line_ += c;
    }
  }

  void handleLine(const String& l) {
    modemSeen_ = true; lastAnySeenMs_ = millis();
    if (smsBodyNext_) { smsBodyNext_ = false; if (onSms_) onSms_(smsFrom_, l); return; }
    if (l.startsWith("+CMT:")) { smsFrom_ = quoted(l); smsBodyNext_ = true; return; }
    if (l.startsWith("+CSQ:")) { csq = l.substring(5).toInt(); return; }
    if (l.startsWith("+CPIN:")) { simOk_ = l.indexOf("READY") >= 0; return; }
    if (l.indexOf("SIM not inserted") >= 0 || l.startsWith("+CME ERROR: 10")) { simOk_ = false; return; }
    if (l.startsWith("+CREG:") || l.startsWith("+CEREG:")) {
      int comma = l.indexOf(','); int st = comma >= 0 ? l.substring(comma + 1).toInt() : l.substring(l.indexOf(':') + 1).toInt();
      bool reg = (st == 1 || st == 5);
      if (l.startsWith("+CREG:")) creg_ = reg; else cereg_ = reg;
      return;
    }
    if (l.startsWith("+CLIP:")) {                               // incoming call with caller number
      if (millis() - lastRingMs_ > 15000) { lastRingMs_ = millis(); String n = quoted(l); ser_.print("ATH\r"); if (onCall_) onCall_(n); }
      return;
    }
    if (job_ == J_SMS && stage_ == 2) {
      if (l.startsWith("+CMGS:")) stage_ = 3;
      else if (l.indexOf("ERROR") >= 0) stage_ = 4;
      return;
    }
    if (job_ == J_CALL && stage_ == 1) {
      if (l.indexOf("VOICE CALL: BEGIN") >= 0 || l.startsWith("CONNECT")) { if (onAnswered_) onAnswered_(cur_.to); }
      if (l.indexOf("NO CARRIER") >= 0 || l.indexOf("BUSY") >= 0 || l.indexOf("NO ANSWER") >= 0 || l.indexOf("VOICE CALL: END") >= 0) stage_ = 2;
      return;
    }
  }
};

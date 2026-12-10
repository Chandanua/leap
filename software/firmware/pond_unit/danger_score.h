// danger_score.h  -  THE ALGORITHM (pluggable)
// -----------------------------------------------------------------------------
// Pure logic: no hardware, so it runs on the ESP32 AND can be tested on a laptop
// (tools/test_score.cpp). The web app's simulator uses the SAME rules
// (web/index.html -> function computeScore). Change rules here + there together.
//
// Score 0..10. Each rule that is true adds points:
//   Dark (no sunlight)                         +2   algae stop making oxygen
//   Time 2:00-6:00 am (pre-dawn)               +2   oxygen is lowest before sunrise
//   Water > 30 C (+2)  or 28-30 C (+1)              warm water holds less oxygen
//   Cloudy day / weather turning               +1   less oxygen made in the day
//   Top-bottom water temp difference > 2 C     +1   layers can flip and crash oxygen
//   Low water level                            +1   shallow water heats up faster
//   pH falling since evening (> 0.3)           +1   CO2 is building up
//   A sensor is broken at night (fail-safe)    +1   unknown = assume risky
// Level: 0-3 GREEN (safe), 4-6 YELLOW (pump 1 ON), 7+ RED (both pumps + alarm)
// -----------------------------------------------------------------------------
#pragma once
#include <stdint.h>

enum ReasonBits : uint16_t {
  R_DARK    = 1 << 0,
  R_PREDAWN = 1 << 1,
  R_HOT     = 1 << 2,   // water > 30 C (+2)
  R_WARM    = 1 << 3,   // water 28-30 C (+1)
  R_CLOUDY  = 1 << 4,
  R_LAYERS  = 1 << 5,
  R_LOWLVL  = 1 << 6,
  R_PHFALL  = 1 << 7,
  R_FAULT   = 1 << 8,
};

enum Level : uint8_t { LVL_GREEN = 0, LVL_YELLOW = 1, LVL_RED = 2 };

struct ScoreInputs {
  bool  dark;
  int   minuteOfDay;     // 0..1439  (2:30 am = 150)
  bool  topOk;    float waterTop;     // deg C
  bool  bottomOk; float waterBottom;  // deg C
  bool  cloudyDay;
  bool  lowLevel;
  bool  phFalling;
  bool  faultAtNight;    // an important sensor is broken and it is night
};

struct ScoreResult {
  int      score;        // 0..10
  uint16_t reasons;      // ReasonBits
};

inline bool isPredawn(int minuteOfDay) {
  return minuteOfDay >= 2 * 60 && minuteOfDay < 6 * 60;
}

// "Night" = 6:30 pm .. 6:00 am (used by the predictor and fail-safes)
inline bool isNight(int minuteOfDay) {
  return minuteOfDay >= 18 * 60 + 30 || minuteOfDay < 6 * 60;
}

inline ScoreResult computeScore(const ScoreInputs& in) {
  ScoreResult r = {0, 0};
  if (in.dark) { r.score += 2; r.reasons |= R_DARK; }
  if (isPredawn(in.minuteOfDay)) { r.score += 2; r.reasons |= R_PREDAWN; }

  // Use the warmer working probe (warm water = less oxygen)
  bool haveTemp = in.topOk || in.bottomOk;
  float t = -100;
  if (in.topOk) t = in.waterTop;
  if (in.bottomOk && in.waterBottom > t) t = in.waterBottom;
  if (haveTemp) {
    if (t > 30.0f)       { r.score += 2; r.reasons |= R_HOT; }
    else if (t >= 28.0f) { r.score += 1; r.reasons |= R_WARM; }
  }

  if (in.cloudyDay) { r.score += 1; r.reasons |= R_CLOUDY; }

  if (in.topOk && in.bottomOk) {
    float d = in.waterTop - in.waterBottom;
    if (d < 0) d = -d;
    if (d > 2.0f) { r.score += 1; r.reasons |= R_LAYERS; }
  }

  if (in.lowLevel)     { r.score += 1; r.reasons |= R_LOWLVL; }
  if (in.phFalling)    { r.score += 1; r.reasons |= R_PHFALL; }
  if (in.faultAtNight) { r.score += 1; r.reasons |= R_FAULT; }

  if (r.score > 10) r.score = 10;
  return r;
}

inline Level levelForScore(int score) {
  if (score >= 7) return LVL_RED;
  if (score >= 4) return LVL_YELLOW;
  return LVL_GREEN;
}

// predictor.h  -  "what will the score be in 1 hour?"  (pure logic, testable)
// -----------------------------------------------------------------------------
// Idea: keep the last 30 minutes of water temp + pH (1 sample per minute),
// fit a straight line (least squares) to get the trend, push the values 60 min
// into the future, and run the SAME danger score on those future values.
// The clock is known, so we also know if 2 am or sunrise is coming.
// If the future is RED while now is not, the pond unit starts pump 1 early.
// -----------------------------------------------------------------------------
#pragma once
#include <math.h>
#include "danger_score.h"

template <int N>
struct Trend {                       // ring buffer of the last N samples
  float v[N]; int count = 0, head = 0;
  void add(float x) { v[head] = x; head = (head + 1) % N; if (count < N) count++; }
  void clear() { count = 0; head = 0; }
  float last() const { return count ? v[(head - 1 + N) % N] : NAN; }
  // least-squares slope, units per sample (per minute). NAN if not enough data
  float slope() const {
    if (count < 5) return NAN;
    float sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    int start = (head - count + N) % N;
    for (int i = 0; i < count; i++) {
      float y = v[(start + i) % N]; if (isnan(y)) continue;
      float x = (float)i; sx += x; sy += y; sxx += x * x; sxy += x * y; n++;
    }
    if (n < 5) return NAN;
    float den = n * sxx - sx * sx;
    if (den == 0) return NAN;
    return (n * sxy - sx * sy) / den;
  }
  // value expected `ahead` samples from now (trend limited to +-limit, to stay sane)
  float project(int ahead, float limit) const {
    float now = last(), s = slope();
    if (isnan(now)) return NAN;
    if (isnan(s)) return now;
    float d = s * ahead;
    if (d > limit) d = limit;
    if (d < -limit) d = -limit;
    return now + d;
  }
};

struct PredictInputs {
  ScoreInputs now;           // the inputs used for the current score
  float topIn60, botIn60;    // projected water temps (NAN = unknown)
  float phIn60, phEvening;   // projected pH and the evening reference (NAN = unknown)
  int   lightPct;            // current light
  int   darkBelowPct;        // light threshold for "dark"
};

// Returns the predicted score 60 minutes ahead
inline ScoreResult predictIn60(const PredictInputs& p) {
  ScoreInputs f = p.now;
  f.minuteOfDay = (p.now.minuteOfDay + 60) % 1440;
  // Darkness in an hour: night by the clock, or it is dark now and still night later
  f.dark = isNight(f.minuteOfDay) || (p.now.dark && !(f.minuteOfDay >= 6 * 60 && f.minuteOfDay < 18 * 60));
  if (!isnan(p.topIn60)) f.waterTop = p.topIn60;
  if (!isnan(p.botIn60)) f.waterBottom = p.botIn60;
  if (!isnan(p.phIn60) && !isnan(p.phEvening)) f.phFalling = p.phIn60 < p.phEvening - 0.3f;
  f.faultAtNight = p.now.faultAtNight && isNight(f.minuteOfDay);
  return computeScore(f);
}

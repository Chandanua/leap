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
#pragma once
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

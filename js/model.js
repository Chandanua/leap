/* USIRU carbon-mirror oxygen model - JavaScript copy of firmware/UsiruPond/usiru_model.h
   Same formulas as the ESP32, so the website shows what the pond unit thinks. */
(function (root) {
  const KLA_BASE = 0.04, KLA_PUMP = 0.20, CO2_AIR = 0.6;
  const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));

  function doSat(tC, hPa) {
    const T = tC + 273.15;
    const lnC = -139.34411 + 1.575701e5 / T - 6.642308e7 / T ** 2 + 1.2438e10 / T ** 3 - 8.621949e11 / T ** 4;
    return Math.exp(lnC) * (hPa / 1013.25);
  }

  function carb(pH, tC, alk) {
    if (!(pH >= 4 && pH <= 11.5)) return null;
    const K1 = 10 ** -(6.58 - 0.0092 * tC), K2 = 10 ** -(10.63 - 0.012 * tC), Kw = 10 ** -(14.94 - 0.0376 * tC);
    const H = 10 ** -pH, den = H * H + K1 * H + K1 * K2;
    const a0 = H * H / den, a1 = K1 * H / den, a2 = K1 * K2 / den;
    const DIC = (alk / 50000 - Kw / H + H) / (a1 + 2 * a2);
    if (!(DIC > 0)) return null;
    return { DIC, CO2: DIC * a0 * 44000 };
  }

  class Model {
    constructor() { this.DO = -1; this.dicPrev = -1; this.kcal = 1; this.bioRate = 0; this.dayRate = 0; this.nightRate = 0; this.n = 0; }
    step(pH, tC, light, pump, dtH, hPa, alk, night) {
      const sat = doSat(tC, hPa);
      if (this.DO < 0) this.DO = 0.9 * sat;
      const kla = KLA_BASE + (pump ? KLA_PUMP : 0);
      let bio;
      const c = carb(pH, tC, alk);
      if (c) {
        const dic = c.DIC * 1000;
        if (this.dicPrev < 0) this.dicPrev = dic;
        const air = 0.9 * kla * (CO2_AIR - c.CO2) / 44 * dtH;
        bio = clamp(-(dic - this.dicPrev - air) * 32 * this.kcal, -4 * dtH, 4 * dtH);
        this.dicPrev = dic;
      } else {
        this.dicPrev = -1;
        bio = ((light / 100) * 2 - 0.5 * 2 ** ((tC - 28) / 10)) * dtH;
      }
      this.DO = clamp(this.DO + bio + kla * (sat - this.DO) * dtH, 0, 2.5 * sat);
      this.bioRate = bio / dtH;
      if (night) { const cons = Math.max(0, -this.bioRate); this.nightRate = this.n ? 0.85 * this.nightRate + 0.15 * cons : cons; this.n++; }
      else this.dayRate = 0.8 * this.dayRate + 0.2 * this.bioRate;
      return this.DO;
    }
  }

  /* Simulate one full day (06:00 -> 06:00) of a pond with made-up but realistic sensor data.
     opts: { cloudy, hot, algaeCrash, pump, alk, lowWater } */
  function simulateDay(opts) {
    const o = Object.assign({ cloudy: false, hot: false, algaeCrash: false, pump: false, alk: 120, lowWater: false }, opts || {});
    const sunrise = 6 * 60 + 20, sunset = 18 * 60 + 10, winStart = 9 * 60, winEnd = 16 * 60, hPa = 925;
    const m = new Model();
    let pH = 7.3;
    const pts = [];
    const dt = 5 / 60;
    for (let i = 0; i <= 288; i++) {
      const tot = 6 * 60 + i * 5, min = tot % 1440;
      const night = min < sunrise || min >= sunset;
      const dayFrac = night ? 0 : (min - sunrise) / (sunset - sunrise);
      const light = night ? 0 : Math.sin(Math.PI * dayFrac) * 100 * (o.cloudy ? 0.65 : 1);
      const T = 28 + (o.hot ? 2 : 0) + 2.2 * Math.sin(2 * Math.PI * (tot - 9 * 60) / 1440);
      const algae = o.algaeCrash ? 0.5 : 1;
      const resp = 0.033 * 2 ** ((T - 28) / 10);
      pH = clamp(pH + (0.13 * algae * light / 100 - resp) * dt, 6.4, 9.6);
      const pumpOn = o.pump && min >= winStart && min < winEnd;
      const DO = m.step(pH, T, light, pumpOn, dt, hPa, o.alk, night);
      pts.push({ tot, min, DO, pH, T, light, pump: pumpOn, sat: doSat(T, hPa) });
    }
    // dawn = lowest DO in the night
    let low = pts[0], danger = null;
    for (const p of pts) { if (p.tot > sunset && p.DO < low.DO) low = p; if (danger === null && p.tot > 12 * 60 && p.DO < 3.5) danger = p; }
    let level = low.DO < 3 ? 2 : low.DO < 4 ? 1 : 0;
    const reasons = [];
    if (o.cloudy) reasons.push('cloudy');
    if (o.algaeCrash) reasons.push('algae');
    if (o.hot) reasons.push('hot');
    if (o.lowWater) reasons.push('lowWater');
    if (reasons.length && level < 2) level++;
    return { pts, low, danger, level, reasons, sunrise, sunset, winStart, winEnd };
  }

  const api = { doSat, carb, Model, simulateDay };
  if (typeof module !== 'undefined') module.exports = api; else root.Usiru = api;
})(this);

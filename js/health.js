/* Hardware health: works out which unit and which part has failed.
   Sources, best first:
   1. "hw" / "houseBits" / "houseAge" that pond firmware 1.2+ sends (each part checks itself).
   2. Older firmware: a reading of "--" or a module "MISSING" means that part gives nothing.
   3. The website itself: no post for > 5.5 min = pond unit not sending (power, Wi-Fi or board dead);
      the same readings for 30+ min = frozen (sensor or firmware stuck).
   Pure function, no DOM: used by live.js and tested by tools/test_health.js. */
(function (root) {
  const ONLINE_SEC = 330;
  const FROZEN_SEC = 1800;
  const POND_PARTS = ['top', 'bottom', 'ph', 'light', 'level', 'pump', 'lcd', 'lora', 'gsm'];
  const HOUSE_PARTS = ['lora', 'button', 'pondlink', 'green', 'yellow', 'red', 'buzzer'];
  const HOUSE_WHY = {
    lora: 'radio not answering', button: 'stuck pressed / shorted', pondlink: 'does not hear the pond',
    green: 'green LED not connected/shorted', yellow: 'yellow LED not connected/shorted', red: 'red LED not connected/shorted',
    buzzer: 'buzzer not connected/shorted'
  };
  const missing = v => v === undefined || v === null || v === '' || v === '--' || (typeof v === 'number' && isNaN(v));
  const sig = d => [d.top, d.bottom, d.ph, d.light, d.level, d.do].join('|');

  // history: [{t: unixSec, d: payload}] oldest -> newest (may include the latest)
  function evaluate(last, ageSec, history) {
    const out = { state: 'ok', pond: [], house: [], unitPond: 'ok', unitHouse: 'ok', reasons: [] };
    if (!last) {
      out.state = 'nodata'; out.unitPond = 'unknown'; out.unitHouse = 'unknown';
      return out;
    }
    const d = last;
    // ---- whole pond unit
    if (ageSec !== null && ageSec >= ONLINE_SEC) {
      out.unitPond = 'silent';
      out.reasons.push({ unit: 'pond', part: 'unit', why: 'silent', min: Math.round(ageSec / 60) });
    }
    // ---- frozen readings (only if the unit is still posting)
    if (out.unitPond !== 'silent' && Array.isArray(history) && history.length >= 6 && !d.demo) {
      const s = sig(d); let since = null;
      for (let i = history.length - 1; i >= 0; i--) { if (sig(history[i].d) !== s) break; since = history[i].t; }
      const newest = history[history.length - 1].t;
      if (since !== null && newest - since >= FROZEN_SEC && !missing(d.top)) {
        out.reasons.push({ unit: 'pond', part: 'sensors', why: 'frozen', min: Math.round((newest - since) / 60) });
      }
    }
    // ---- pond parts
    const hw = d.hw && typeof d.hw === 'object' ? d.hw : null;
    for (const p of POND_PARTS) {
      let why = '';
      if (hw && hw[p] !== undefined) why = hw[p] === 'ok' ? '' : hw[p];
      else if (!hw) {                          // older firmware: infer from the values
        // a sensor that never gave a value in the history is "not fitted" (e.g. one probe, no pH board),
        // a sensor that gave values before and now gives nothing is a fault
        if (['top', 'bottom', 'ph', 'light', 'level'].includes(p) && missing(d[p])) {
          const hs = Array.isArray(history) ? history : [];
          if (hs.length >= 3 && !hs.some(h => h.d && !missing(h.d[p]))) { out.pond.push({ part: p, state: 'na', why: '' }); continue; }
          why = 'no reading';
        }
        if (p === 'lora' && d.lora === 'MISSING') why = 'radio not answering';
        if (p === 'gsm' && d.gsm === 'MISSING') why = 'modem not answering';
        if (p === 'pump' && (d.flags & 1)) why = 'no water flow while ON';
      }
      const state = out.unitPond === 'silent' ? 'unknown' : (why ? 'fault' : 'ok');
      out.pond.push({ part: p, state, why });
      if (state === 'fault') out.reasons.push({ unit: 'pond', part: p, why });
    }
    // oxygen estimate missing = analytics have no input
    if (out.unitPond !== 'silent' && missing(d.do)) out.reasons.push({ unit: 'pond', part: 'do', why: 'no oxygen estimate (no sensor input)' });

    // ---- house unit (seen through the pond's radio)
    const pondRadioDown = (hw && hw.lora && hw.lora !== 'ok') || d.lora === 'MISSING';
    if (out.unitPond === 'silent' || pondRadioDown || d.houseAge === undefined) {
      out.unitHouse = 'unknown';
      for (const p of HOUSE_PARTS) out.house.push({ part: p, state: 'unknown', why: '' });
    } else {
      const age = Number(d.houseAge);
      if (age < 0 || age > 300) {
        out.unitHouse = 'silent';
        out.reasons.push({ unit: 'house', part: 'unit', why: 'silent', min: age < 0 ? null : Math.round(age / 60) });
      }
      const bits = Number(d.houseBits) || 0;
      HOUSE_PARTS.forEach((p, i) => {
        const bad = out.unitHouse !== 'silent' && (bits & (1 << i));
        const state = out.unitHouse === 'silent' ? 'unknown' : (bad ? 'fault' : 'ok');
        out.house.push({ part: p, state, why: bad ? HOUSE_WHY[p] : '' });
        if (bad) out.reasons.push({ unit: 'house', part: p, why: HOUSE_WHY[p] });
      });
    }
    if (out.unitHouse === 'ok' && out.house.some(x => x.state === 'fault')) out.unitHouse = 'fault';
    if (out.unitPond === 'ok' && out.reasons.some(r => r.unit === 'pond')) out.unitPond = 'fault';
    out.state = out.unitPond === 'silent' ? 'silent' : (out.reasons.length ? 'fault' : 'ok');
    return out;
  }

  const api = { evaluate, ONLINE_SEC, FROZEN_SEC, POND_PARTS, HOUSE_PARTS };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  else root.UsiruHealth = api;
})(typeof window !== 'undefined' ? window : globalThis);

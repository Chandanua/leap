/* Real-data analytics: graphs and numbers built ONLY from messages the pond unit really sent
   (the relay keeps the last 12 h). Nothing is filled in or made up; gaps stay gaps.
   - Normal mode: x axis = real time (IST) when each message arrived.
   - DEMO mode: x axis = the pond's own 60x clock, so a whole night fits in ~12 real minutes.
   build() is pure (no DOM) and is tested by tools/test_analytics.js.
   live.js calls UsiruAna.update(history, last, lastAt) after every poll. */
(function (root) {
  const ONLINE_SEC = 330;                       // same rule as live.js: newer than 5.5 min = online
  const GAP_SEC = { normal: 330, demo: 60 };    // longer than this between two messages = the unit was silent
  const POND_PARTS = ['top', 'bottom', 'ph', 'light', 'level', 'pump', 'lcd', 'lora', 'gsm'];
  const HOUSE_PARTS = ['lora', 'button', 'pondlink', 'green', 'yellow', 'red', 'buzzer'];

  const numOrNull = v => { if (v === undefined || v === null || v === '' || v === '--') return null; const n = Number(v); return isFinite(n) ? n : null; };
  const hm2min = s => { const m = /^(\d{1,2}):(\d{2})$/.exec(String(s || '')); return m ? (+m[1]) * 60 + (+m[2]) : null; };
  const istMin = sec => { const d = new Date((sec + 19800) * 1000); return d.getUTCHours() * 60 + d.getUTCMinutes() + d.getUTCSeconds() / 60; };
  const hhmm = m => { m = ((Math.floor(m) % 1440) + 1440) % 1440; return String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0'); };

  // which parts are bad in one message ('' = ok)
  // a sensor with no value in the whole window is "not fitted" (one probe, no pH board), not a fault
  function partsOf(d, seen) {
    const out = {};
    const hw = d.hw && typeof d.hw === 'object' ? d.hw : null;
    for (const p of POND_PARTS) {
      let why = '';
      if (hw && hw[p] !== undefined) why = hw[p] === 'ok' ? '' : String(hw[p]);
      else if (!hw && ['top', 'bottom', 'ph', 'light', 'level'].includes(p) && numOrNull(d[p]) === null && (!seen || seen[p])) why = 'no reading';
      out['pond:' + p] = why;
    }
    if (d.houseBits !== undefined) {
      const bits = Number(d.houseBits) || 0;
      HOUSE_PARTS.forEach((p, i) => { out['house:' + p] = (bits & (1 << i)) ? 'fault' : ''; });
    }
    return out;
  }

  // pick the points to show and give each an x (minutes on the time axis)
  function pickPoints(history) {
    if (!history.length) return { demo: false, pts: [] };
    const demo = !!history[history.length - 1].d.demo;
    if (!demo) {
      const hs = history.filter(h => !h.d.demo);
      const t0 = hs[0].t, m0 = istMin(t0);
      return { demo, pts: hs.map(h => ({ h, x: m0 + (h.t - t0) / 60 })) };
    }
    // DEMO: the newest unbroken run on the pond's fast clock (DEMO ON restarts it at 15:00)
    let run = [], prev = null;
    for (const h of history) {
      const m = hm2min(h.d.time);
      if (!h.d.demo || m === null) { run = []; prev = null; continue; }
      let x = m;
      if (prev) {
        x = prev.x - (((prev.x % 1440) + 1440) % 1440) + m;   // same pond day as the previous point
        if (x < prev.x - 1) x += 1440;                          // crossed midnight
        if (h.t - prev.t > 150 || x - prev.x > 240) { run = []; x = m; }   // restart or a long break
      }
      const p = { h, x }; run.push(p); prev = p;
    }
    return { demo, pts: run };
  }

  function build(history, nowSec) {
    const { demo, pts: raw } = pickPoints(history || []);
    const gapSec = demo ? GAP_SEC.demo : GAP_SEC.normal;
    const seen = {};
    raw.forEach(p => ['top', 'bottom', 'ph', 'light', 'level'].forEach(k => { if (numOrNull(p.h.d[k]) !== null) seen[k] = true; }));
    const pts = raw.map((p, i) => {
      const d = p.h.d;
      return {
        x: p.x, t: p.h.t, gap: i > 0 && p.h.t - raw[i - 1].h.t > gapSec,
        do: numOrNull(d.do), sat: numOrNull(d.sat), top: numOrNull(d.top), bottom: numOrNull(d.bottom),
        ph: numOrNull(d.ph), light: numOrNull(d.light), level: numOrNull(d.level),
        pump: d.pump ? 1 : 0, alarm: d.alarm ? 1 : 0, live: numOrNull(d.live), tonight: numOrNull(d.tonight),
        fail: d.fail || '', parts: partsOf(d, seen)
      };
    });
    const st = { n: pts.length, demo, from: pts.length ? pts[0].x : null, to: pts.length ? pts[pts.length - 1].x : null,
      lowDo: null, lowAt: null, maxLive: null, pumpMin: 0, alarms: 0, faults: 0, events: [], nowFaults: [] };
    let prevParts = {};
    pts.forEach((p, i) => {
      const a = pts[i - 1];
      if (p.do !== null && (st.lowDo === null || p.do < st.lowDo)) { st.lowDo = p.do; st.lowAt = p.x; }
      if (p.live !== null && (st.maxLive === null || p.live > st.maxLive)) st.maxLive = p.live;
      if (a && !p.gap && a.pump) st.pumpMin += p.x - a.x;
      if (p.alarm && (!a || !a.alarm)) { st.alarms++; st.events.push({ x: p.x, kind: 'alarm' }); }
      if (p.gap) st.events.push({ x: a.x, kind: 'silent', min: Math.round((p.t - a.t) / 60) });
      for (const [k, why] of Object.entries(p.parts)) {
        const was = prevParts[k] || '';
        const [unit, part] = k.split(':');
        if (why && !was) { st.faults++; st.events.push({ x: p.x, kind: 'fault', unit, part, why }); }
        else if (!why && was) st.events.push({ x: p.x, kind: 'ok', unit, part });
      }
      prevParts = p.parts;
    });
    if (pts.length) {
      const lastP = pts[pts.length - 1];
      st.nowFaults = Object.entries(lastP.parts).filter(e => e[1]).map(e => e[0]);
      if (nowSec && nowSec - lastP.t > ONLINE_SEC) st.events.push({ x: lastP.x, kind: 'silent', min: Math.round((nowSec - lastP.t) / 60), open: true });
    }
    st.events.sort((p, q) => p.x - q.x);
    return { pts, stats: st };
  }

  function csv(pts) {
    const head = 'time,unix,oxygen_mg_l,saturation_mg_l,surface_c,bottom_c,ph,light_pct,level_pct,pump,alarm,risk_now,risk_tonight,faults';
    const v = x => x === null || x === undefined ? '' : x;
    return head + '\n' + pts.map(p => [hhmm(p.x), p.t, v(p.do), v(p.sat), v(p.top), v(p.bottom), v(p.ph), v(p.light), v(p.level), p.pump, p.alarm, v(p.live), v(p.tonight), '"' + p.fail + '"'].join(',')).join('\n') + '\n';
  }

  const api = { build, csv, hhmm, pickPoints, partsOf };
  if (typeof module !== 'undefined' && module.exports) { module.exports = api; return; }
  root.UsiruAna = api;

  // ------------------------------------------------------------------ page part
  const TXT = {
    kn: {
      nav: 'ವಿಶ್ಲೇಷಣೆ', title: 'ನೈಜ ಮಾಹಿತಿಯ ವಿಶ್ಲೇಷಣೆ', lead: 'ಕೊಳದ ಘಟಕ ನಿಜವಾಗಿ ಕಳುಹಿಸಿದ ಮಾಹಿತಿಯಿಂದಲೇ ಈ ಗ್ರಾಫ್‌ಗಳು (ಕಳೆದ 12 ಗಂಟೆ). ಯಾವುದೇ ಕಲ್ಪಿತ ಸಂಖ್ಯೆ ಇಲ್ಲ; ಮಾಹಿತಿ ಬರದ ಸಮಯ ಖಾಲಿಯಾಗಿ ಉಳಿಯುತ್ತದೆ.',
      sample: 'ಮಾದರಿ ಮಾಹಿತಿ', leadSample: 'ಕೊಳದ ಘಟಕ ಜೋಡಣೆಯಾಗುವವರೆಗೆ ಒಂದು ಮಾದರಿ ರಾತ್ರಿಯನ್ನು ತೋರಿಸಲಾಗಿದೆ. ನಿಜವಾದ ಮಾಹಿತಿ ಬಂದ ತಕ್ಷಣ ಗ್ರಾಫ್‌ಗಳು ತಾನಾಗಿಯೇ ಬದಲಾಗುತ್ತವೆ.',
      live: 'ನೇರ', offline: t => 'ಸಂಪರ್ಕವಿಲ್ಲ · ಕೊನೆಯ ಮಾಹಿತಿ ' + t, nodata: 'ಇನ್ನೂ ಮಾಹಿತಿ ಇಲ್ಲ', demo: 'DEMO · ಕೊಳದ 60x ಗಡಿಯಾರ',
      empty: 'ಕೊಳದ ಘಟಕದಿಂದ ಇನ್ನೂ ಯಾವುದೇ ಮಾಹಿತಿ ಬಂದಿಲ್ಲ. ಅದು ಕಳುಹಿಸಿದ ತಕ್ಷಣ ಗ್ರಾಫ್‌ಗಳು ಇಲ್ಲಿ ಕಾಣುತ್ತವೆ.',
      range: (n, a, b, demo) => 'ರೀಡಿಂಗ್‌ಗಳು: ' + n + ' · ' + a + '–' + b + (demo ? ' (ಕೊಳದ ಗಡಿಯಾರದ ಸಮಯ)' : ''),
      c1: 'ಆಮ್ಲಜನಕ (ಅಂದಾಜು, mg/L)', c2: 'ನೀರಿನ ತಾಪ (°C)', c3: 'ಬೆಳಕು (%)',
      gDo: 'ಆಮ್ಲಜನಕ', gSat: 'ಗರಿಷ್ಠ ಸಾಧ್ಯ', gDanger: '3 mg/L ಅಪಾಯ ಮಟ್ಟ', gPump: 'ಪಂಪ್ ಚಾಲೂ', gAlarm: 'ಅಲಾರಂ', gTop: 'ಮೇಲ್ಮೈ', gBottom: 'ತಳ', gLight: 'ಬೆಳಕು',
      sLow: 'ಕನಿಷ್ಠ ಆಮ್ಲಜನಕ', sRisk: 'ಅತಿ ಹೆಚ್ಚಿನ ಅಪಾಯ', sPump: 'ಪಂಪ್ ಓಡಿದ ಸಮಯ', sAlarms: 'ಅಲಾರಂಗಳು', sFaults: 'ಹಾರ್ಡ್‌ವೇರ್ ದೋಷಗಳು', sNowF: 'ಈಗಿನ ದೋಷ',
      lv: ['ಸುರಕ್ಷಿತ', 'ಎಚ್ಚರ', 'ಅಪಾಯ'], none: 'ಇಲ್ಲ', at: 'ಸಮಯ',
      dur: m => (m >= 60 ? Math.floor(m / 60) + ' ಗಂ ' : '') + Math.round(m % 60) + ' ನಿ',
      evTitle: 'ಘಟನೆಗಳ ಪಟ್ಟಿ', evNone: 'ಈ ಅವಧಿಯಲ್ಲಿ ಯಾವುದೇ ದೋಷ ಅಥವಾ ಅಲಾರಂ ಇಲ್ಲ',
      evAlarm: 'ಅಲಾರಂ ಶುರುವಾಯಿತು', evOk: 'ಮತ್ತೆ ಸರಿಯಾಗಿದೆ', evSilent: m => 'ಕೊಳದ ಘಟಕ ' + m + ' ನಿಮಿಷ ಮಾಹಿತಿ ಕಳುಹಿಸಲಿಲ್ಲ',
      evSilentNow: m => 'ಕೊಳದ ಘಟಕ ' + m + ' ನಿಮಿಷದಿಂದ ಮಾಹಿತಿ ಕಳುಹಿಸುತ್ತಿಲ್ಲ', house: 'ಮನೆಯ ಘಟಕ', pond: 'ಕೊಳದ ಘಟಕ', hFault: 'ದೋಷ (ಮನೆಯ ಘಟಕದ ವರದಿ)', noRd: 'ರೀಡಿಂಗ್ ಬರುತ್ತಿಲ್ಲ',
      csv: 'CSV ಡೌನ್‌ಲೋಡ್',
      pn: { top: 'ಮೇಲ್ಮೈ ತಾಪ ಸೆನ್ಸರ್', bottom: 'ತಳದ ತಾಪ ಸೆನ್ಸರ್', ph: 'pH ಸೆನ್ಸರ್', light: 'ಬೆಳಕಿನ ಸೆನ್ಸರ್ (LDR)', level: 'ನೀರಿನ ಮಟ್ಟ ಸೆನ್ಸರ್', pump: 'ಪಂಪ್ / ಹರಿವು ಸೆನ್ಸರ್', lcd: 'LCD ಪರದೆ', lora: 'LoRa ರೇಡಿಯೋ', gsm: '4G ಮೋಡೆಮ್ (SMS)',
        button: 'ಬಟನ್', pondlink: 'ಕೊಳದ ಸಂಪರ್ಕ', green: 'ಹಸಿರು LED', yellow: 'ಹಳದಿ LED', red: 'ಕೆಂಪು LED', buzzer: 'ಬಜರ್' }
    },
    en: {
      nav: 'Analytics', title: 'Real data analytics', lead: 'Drawn only from what the pond unit really sent (last 12 hours). Nothing is made up; times with no data stay empty.',
      sample: 'Sample data', leadSample: 'Showing a sample night until the pond unit connects. The graphs switch to its real readings automatically.',
      live: 'Live', offline: t => 'Offline · last data ' + t, nodata: 'No data yet', demo: 'DEMO · pond clock 60x',
      empty: 'No data from the pond unit yet. The graphs appear here as soon as it sends.',
      range: (n, a, b, demo) => 'Readings: ' + n + ' · ' + a + '–' + b + (demo ? ' (pond clock time)' : ''),
      c1: 'Oxygen (estimate, mg/L)', c2: 'Water temperature (°C)', c3: 'Light (%)',
      gDo: 'Oxygen', gSat: 'Max possible', gDanger: '3 mg/L danger level', gPump: 'Pump ON', gAlarm: 'Alarm', gTop: 'Surface', gBottom: 'Bottom', gLight: 'Light',
      sLow: 'Lowest oxygen', sRisk: 'Highest risk', sPump: 'Pump run time', sAlarms: 'Alarms', sFaults: 'Hardware faults', sNowF: 'Faults now',
      lv: ['SAFE', 'CAREFUL', 'DANGER'], none: 'none', at: 'at',
      dur: m => (m >= 60 ? Math.floor(m / 60) + ' h ' : '') + Math.round(m % 60) + ' min',
      evTitle: 'Event timeline', evNone: 'No faults or alarms in this period',
      evAlarm: 'Alarm started', evOk: 'OK again', evSilent: m => 'Pond unit sent nothing for ' + m + ' min',
      evSilentNow: m => 'Pond unit has sent nothing for ' + m + ' min', house: 'House unit', pond: 'Pond unit', hFault: 'fault (reported by the house unit)', noRd: 'no reading',
      csv: 'Download CSV',
      pn: { top: 'Surface temp sensor', bottom: 'Bottom temp sensor', ph: 'pH sensor', light: 'Light sensor (LDR)', level: 'Water level sensor', pump: 'Pump / flow sensor', lcd: 'LCD screen', lora: 'LoRa radio', gsm: '4G modem (SMS)',
        button: 'Button', pondlink: 'Pond link', green: 'Green LED', yellow: 'Yellow LED', red: 'Red LED', buzzer: 'Buzzer' }
    }
  };
  const L = () => TXT[root.I18N && root.I18N.lang === 'en' ? 'en' : 'kn'];
  const $ = id => document.getElementById(id);
  const esc = s => String(s).replace(/[&<>"]/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' }[c]));
  let data = { pts: [], stats: null }, lastAt = 0, isSample = false;

  function chart(id, pts, cfg) {
    const c = $(id); if (!c) return;
    const dpr = root.devicePixelRatio || 1, W = c.clientWidth, H = c.clientHeight;
    if (!W || !H) return;
    c.width = W * dpr; c.height = H * dpr;
    const g = c.getContext('2d'); g.setTransform(dpr, 0, 0, dpr, 0, 0); g.clearRect(0, 0, W, H);
    const Lm = 40, Rm = 12, Tm = 12, Bm = 26;
    let x0 = pts[0].x, x1 = pts[pts.length - 1].x;
    if (x1 - x0 < 30) { x0 -= 15; x1 += 15; }
    // y range from the data (or fixed)
    let lo = cfg.min, hi = cfg.max;
    if (lo === undefined || hi === undefined) {
      const vals = []; pts.forEach(p => cfg.series.forEach(s => { const v = p[s.k]; if (v !== null) vals.push(v); }));
      const dlo = vals.length ? Math.min(...vals) : 0, dhi = vals.length ? Math.max(...vals) : 1;
      if (lo === undefined) lo = Math.floor(dlo - 1); if (hi === undefined) hi = Math.ceil(dhi + 1);
    }
    if (hi <= lo) hi = lo + 1;
    const X = v => Lm + (v - x0) / (x1 - x0) * (W - Lm - Rm);
    const Y = v => Tm + (1 - (Math.max(lo, Math.min(hi, v)) - lo) / (hi - lo)) * (H - Tm - Bm);
    // pump bands + alarm strip
    for (let i = 1; i < pts.length; i++) {
      const a = pts[i - 1], b = pts[i]; if (b.gap) continue;
      if (cfg.pumpBands && a.pump) { g.fillStyle = 'rgba(31,122,115,.13)'; g.fillRect(X(a.x), Tm, X(b.x) - X(a.x), H - Tm - Bm); }
      if (cfg.alarmStrip && a.alarm) { g.fillStyle = 'rgba(184,64,43,.55)'; g.fillRect(X(a.x), Tm, X(b.x) - X(a.x), 5); }
    }
    // grid + labels
    g.strokeStyle = '#eceef0'; g.fillStyle = '#5f6b76'; g.font = '12px Noto Sans, sans-serif'; g.lineWidth = 1;
    const ystep = Math.max(1, Math.ceil((hi - lo) / 5 / (cfg.yround || 1)) * (cfg.yround || 1));
    for (let v = Math.ceil(lo / ystep) * ystep; v <= hi; v += ystep) { g.beginPath(); g.moveTo(Lm, Y(v)); g.lineTo(W - Rm, Y(v)); g.stroke(); g.fillText(v, 6, Y(v) + 4); }
    const span = x1 - x0, maxLabels = Math.max(2, Math.floor((W - Lm - Rm) / 70));
    const xstep = [5, 10, 15, 30, 60, 120, 180, 240, 360].find(s => span / s <= maxLabels) || 720;
    for (let v = Math.ceil(x0 / xstep) * xstep; v <= x1; v += xstep) { const xx = X(v); g.fillText(hhmm(v), xx - 16, H - 7); g.beginPath(); g.moveTo(xx, H - Bm); g.lineTo(xx, H - Bm + 4); g.stroke(); }
    // reference lines
    (cfg.refs || []).forEach(r => { if (r.v < lo || r.v > hi) return; g.setLineDash([6, 5]); g.strokeStyle = r.color; g.beginPath(); g.moveTo(Lm, Y(r.v)); g.lineTo(W - Rm, Y(r.v)); g.stroke(); g.setLineDash([]); });
    // series (break at gaps and missing values)
    cfg.series.forEach(s => {
      g.strokeStyle = s.color; g.lineWidth = s.w || 2; g.beginPath();
      let pen = false;
      pts.forEach(p => {
        const v = p[s.k];
        if (v === null || p.gap) pen = false;
        if (v === null) return;
        if (!pen) { g.moveTo(X(p.x), Y(v)); pen = true; } else g.lineTo(X(p.x), Y(v));
      });
      g.stroke();
      if (pts.length < 3) { g.fillStyle = s.color; pts.forEach(p => { if (p[s.k] !== null) { g.beginPath(); g.arc(X(p.x), Y(p[s.k]), 3.5, 0, 7); g.fill(); } }); }
    });
    if (cfg.lowMark && data.stats && data.stats.lowAt !== null) {
      g.fillStyle = '#c62828'; g.beginPath(); g.arc(X(data.stats.lowAt), Y(data.stats.lowDo), 5, 0, 7); g.fill();
    }
  }

  const legend = items => items.map(i => '<span class="lg"><i style="background:' + i[1] + (i[2] ? ';height:3px;border-top:2px dashed ' + i[1] + ';background:none' : '') + '"></i>' + esc(i[0]) + '</span>').join('');

  function render() {
    const box = $('anBox'); if (!box) return;
    const t = L(), st = data.stats, pts = data.pts;
    const nav = $('navAna'); if (nav) nav.textContent = t.nav;
    $('anTitle').textContent = t.title; $('anLead').textContent = isSample ? t.leadSample : t.lead;
    $('anC1').textContent = t.c1; $('anC2').textContent = t.c2; $('anC3').textContent = t.c3;
    $('anEvT').textContent = t.evTitle; $('anCsv').textContent = t.csv;
    const age = lastAt ? Date.now() / 1000 - lastAt : null;
    const chip = $('anState');
    if (!pts.length) { chip.className = 'an-chip off'; chip.textContent = t.nodata; }
    else if (isSample) { chip.className = 'an-chip sample'; chip.textContent = t.sample; }
    else if (age !== null && age < ONLINE_SEC) { chip.className = 'an-chip on'; chip.textContent = t.live + (st.demo ? ' · ' + t.demo : ''); }
    else { chip.className = 'an-chip off'; chip.textContent = t.offline(lastAt ? hhmm(Math.floor(istMin(lastAt))) : '--'); }
    $('anEmpty').textContent = t.empty;
    $('anEmpty').hidden = pts.length > 0; box.hidden = pts.length === 0;
    if (!pts.length) return;
    $('anRange').textContent = t.range(st.n, hhmm(st.from), hhmm(st.to), st.demo);
    const lvB = v => v === null ? '--' : '<b class="badge sm b' + v + '">' + t.lv[v] + '</b>';
    const nowF = st.nowFaults.map(k => { const [u, p] = k.split(':'); return (u === 'house' ? t.house + ': ' : '') + (t.pn[p] || p); });
    $('anStats').innerHTML = [
      [t.sLow, st.lowDo === null ? '--' : st.lowDo.toFixed(1) + ' mg/L · ' + t.at + ' ' + hhmm(st.lowAt)],
      [t.sRisk, lvB(st.maxLive)],
      [t.sPump, t.dur(st.pumpMin)],
      [t.sAlarms, String(st.alarms)],
      [t.sFaults, String(st.faults)],
      [t.sNowF, nowF.length ? esc(nowF.join(', ')) : t.none]
    ].map(r => '<div><dt>' + esc(r[0]) + '</dt><dd>' + r[1] + '</dd></div>').join('');
    $('anL1').innerHTML = legend([[t.gDo, '#0e6b68'], [t.gSat, '#c3c9ce'], [t.gDanger, '#c62828', 1], [t.gPump, 'rgba(31,122,115,.35)'], [t.gAlarm, 'rgba(184,64,43,.75)']]);
    $('anL2').innerHTML = legend([[t.gTop, '#c8693f'], [t.gBottom, '#1f7a73']]);
    $('anL3').innerHTML = legend([[t.gLight, '#d49a1f'], [t.gPump, 'rgba(31,122,115,.35)']]);
    chart('anChartDo', pts, { series: [{ k: 'sat', color: '#c3c9ce', w: 1.5 }, { k: 'do', color: '#0e6b68', w: 3 }], min: 0, max: 14, yround: 2,
      refs: [{ v: 3, color: '#c62828' }, { v: 4, color: 'rgba(154,103,0,.45)' }], pumpBands: true, alarmStrip: true, lowMark: true });
    chart('anChartT', pts, { series: [{ k: 'top', color: '#c8693f', w: 2.5 }, { k: 'bottom', color: '#1f7a73', w: 2.5 }] });
    chart('anChartL', pts, { series: [{ k: 'light', color: '#d49a1f', w: 2.5 }], min: 0, max: 100, yround: 20, pumpBands: true });
    // event timeline (newest first, max 25)
    const name = (u, p) => (u === 'house' ? t.house + ' → ' : '') + (t.pn[p] || p);
    const evs = st.events.slice(-25).reverse().map(e => {
      const tm = '<span class="ev-t">' + hhmm(e.x) + '</span>';
      if (e.kind === 'alarm') return '<li class="ev-bad">' + tm + '🔔 ' + esc(t.evAlarm) + '</li>';
      if (e.kind === 'silent') return '<li class="ev-bad">' + tm + '⚠ ' + esc(e.open ? t.evSilentNow(e.min) : t.evSilent(e.min)) + '</li>';
      if (e.kind === 'fault') return '<li class="ev-bad">' + tm + '⚠ ' + esc(name(e.unit, e.part)) + ' – ' + esc(e.unit === 'house' ? t.hFault : e.why === 'no reading' ? t.noRd : e.why) + '</li>';
      return '<li class="ev-ok">' + tm + '✓ ' + esc(name(e.unit, e.part)) + ' – ' + esc(t.evOk) + '</li>';
    });
    $('anEvents').innerHTML = evs.length ? evs.join('') : '<li class="mute">' + esc(t.evNone) + '</li>';
  }

  function update(history, last, at, smp) {
    lastAt = at || 0; isSample = !!smp;
    data = build(history, Date.now() / 1000);
    render();
  }

  function download() {
    if (!data.pts.length) return;
    const blob = new Blob([csv(data.pts)], { type: 'text/csv' });
    const a = document.createElement('a'); a.href = URL.createObjectURL(blob);
    a.download = 'usiru-pond-data.csv'; document.body.appendChild(a); a.click(); a.remove();
    setTimeout(() => URL.revokeObjectURL(a.href), 2000);
  }

  root.UsiruAna.update = update;
  const b0 = $('anCsv'); if (b0) b0.addEventListener('click', download);
  if (root.I18N) root.I18N.onChange(render);
  root.addEventListener('resize', render);
  render();
})(typeof window !== 'undefined' ? window : globalThis);

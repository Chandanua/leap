// node tools/test_analytics.js  - checks the real-data analytics in js/analytics.js and the "not fitted" rule in js/health.js
const A = require('../js/analytics.js');
const H = require('../js/health.js');
let fail = 0;
const ok = (c, m) => { console.log((c ? 'PASS ' : 'FAIL ') + m); if (!c) fail++; };
const base = { dev: 'pond', time: '20:00', demo: 0, do: 6.5, sat: 7.8, top: '--', bottom: '28.0', ph: '--', light: '40', level: '70', pump: 0, alarm: 0, live: 0, tonight: 1, lora: 'OK', gsm: 'OK', flags: 0 };
const T0 = 1796950000;

let r = A.build([], T0);
ok(r.pts.length === 0 && r.stats.n === 0, 'no data -> empty, nothing made up');

// normal night: every 2 min for 2 h, oxygen falls, pump on for the last 30 min, one alarm
const hist = [];
for (let i = 0; i <= 60; i++) {
  const d = { ...base, do: +(6.5 - i * 0.06).toFixed(2), pump: i >= 45 ? 1 : 0, alarm: i >= 50 && i <= 55 ? 1 : 0, live: i >= 45 ? 2 : 0 };
  hist.push({ t: T0 + i * 120, d });
}
r = A.build(hist, T0 + 60 * 120 + 30);
ok(r.pts.length === 61, 'normal mode keeps every message');
ok(Math.abs(r.stats.lowDo - 2.9) < 1e-9, 'lowest oxygen found');
ok(Math.abs(r.stats.pumpMin - 30) < 0.01, 'pump run time = 30 min');
ok(r.stats.alarms === 1 && r.stats.maxLive === 2, 'one alarm, highest risk DANGER');
ok(r.stats.faults === 0, 'single probe + no pH board are "not fitted", not faults');
ok(Math.abs((r.pts[1].x - r.pts[0].x) - 2) < 1e-9, 'x axis = real minutes');

// a gap of 20 min = the unit was silent; a sensor that worked and then died = fault
const h2 = hist.slice(0, 20).concat(hist.slice(30).map(h => ({ t: h.t, d: { ...h.d, bottom: h.t > T0 + 50 * 120 ? '--' : h.d.bottom } })));
r = A.build(h2, T0 + 60 * 120);
ok(r.pts.some(p => p.gap) && r.stats.events.some(e => e.kind === 'silent' && e.min === 22), 'gap -> "silent 22 min" event');
ok(r.stats.events.some(e => e.kind === 'fault' && e.part === 'bottom'), 'bottom probe lost -> fault event');
ok(r.stats.nowFaults.includes('pond:bottom'), 'bottom probe listed as current fault');

// firmware 1.2 hw object and house bits
const hw = { top: 'ok', bottom: 'ok', ph: 'ok', light: 'ok', level: 'ok', pump: 'ok', lcd: 'ok', lora: 'ok', gsm: 'ok', house: 'ok' };
r = A.build([{ t: T0, d: { ...base, hw, houseBits: 0 } }, { t: T0 + 120, d: { ...base, hw: { ...hw, gsm: 'modem not answering' }, houseBits: 8 } }], T0 + 130);
ok(r.stats.events.some(e => e.part === 'gsm' && e.why === 'modem not answering') && r.stats.events.some(e => e.unit === 'house' && e.part === 'green'), 'hw reasons + house bits -> fault events');

// DEMO: pond clock 60x, crosses midnight, earlier run is dropped after DEMO ON restart
const demo = [];
let t = T0;
['23:00', '23:20'].forEach(tm => demo.push({ t: (t += 20), d: { ...base, demo: 1, time: tm } }));
t += 600;                                  // 10 min later: DEMO ON again, clock restarts at 15:00
['15:00', '15:20', '23:40', '00:00', '00:20'].forEach(tm => demo.push({ t: (t += 20), d: { ...base, demo: 1, time: tm } }));
r = A.build(demo, t + 5);
const xs = r.pts.map(p => p.x);
ok(r.stats.demo && r.pts.length === 3 && xs[0] === 23 * 60 + 40 && xs[1] === 1440 && xs[2] === 1460, 'demo: newest run on the pond clock, midnight unwrapped (' + xs.join(',') + ')');
ok(A.hhmm(1460) === '00:20', 'time label wraps');

// CSV
const c = A.csv(A.build(hist, T0).pts);
ok(c.split('\n')[0].startsWith('time,unix,oxygen') && c.trim().split('\n').length === 62, 'CSV has header + one row per reading');

// health.js: not fitted vs lost
const hh = []; for (let i = 0; i < 5; i++) hh.push({ t: T0 + i * 120, d: base });
let s = H.evaluate(base, 60, hh);
ok(s.state === 'ok' && s.pond.find(x => x.part === 'top').state === 'na', 'health: probe never seen -> "not fitted", not a fault');
s = H.evaluate({ ...base, bottom: '--' }, 60, hh.concat([{ t: T0 + 700, d: { ...base, bottom: '--' } }]));
ok(s.state === 'fault' && s.reasons.some(x => x.part === 'bottom'), 'health: probe that worked and stopped -> fault');

console.log(fail ? fail + ' FAILED' : 'all passed');
process.exit(fail ? 1 : 0);

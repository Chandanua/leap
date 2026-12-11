// node tools/test_health.js  - checks the hardware-failure detection logic in js/health.js
const H = require('../js/health.js');
let fail = 0;
const ok = (c, m) => { console.log((c ? 'PASS ' : 'FAIL ') + m); if (!c) fail++; };
const allOk = { top: 'ok', bottom: 'ok', ph: 'ok', light: 'ok', level: 'ok', pump: 'ok', lcd: 'ok', lora: 'ok', gsm: 'ok', house: 'ok' };
const base = { dev: 'pond', top: '28.1', bottom: '27.4', ph: '7.80', light: '60', level: '70', do: 6.2, lora: 'OK', gsm: 'OK', flags: 0, hw: allOk, houseBits: 0, houseAge: 20 };

let r = H.evaluate(null, null, []);
ok(r.state === 'nodata', 'no data yet -> nodata');

r = H.evaluate(base, 60, []);
ok(r.state === 'ok' && r.reasons.length === 0, 'healthy pond + house -> ok');

r = H.evaluate({ ...base, top: '--', hw: { ...allOk, top: 'no reading (-127/85: wire or power)' } }, 60, []);
ok(r.state === 'fault' && r.reasons[0].unit === 'pond' && r.reasons[0].part === 'top', 'dead DS18B20 -> pond/top fault');

r = H.evaluate(base, 900, []);
ok(r.state === 'silent' && r.unitPond === 'silent' && r.pond.every(p => p.state === 'unknown'), 'no post for 15 min -> pond silent, parts unknown');
ok(r.unitHouse === 'unknown', 'pond silent -> house unknown (no route)');

r = H.evaluate({ ...base, houseAge: 600 }, 60, []);
ok(r.unitHouse === 'silent' && r.reasons.some(x => x.unit === 'house' && x.why === 'silent'), 'house heartbeat 10 min old -> house silent');

r = H.evaluate({ ...base, houseBits: 64 | 8 }, 60, []);
ok(r.unitHouse === 'fault' && r.reasons.filter(x => x.unit === 'house').map(x => x.part).join() === 'green,buzzer', 'house bits -> green LED + buzzer faults');

r = H.evaluate({ ...base, hw: { ...allOk, lora: 'radio not answering' } }, 60, []);
ok(r.unitHouse === 'unknown' && r.reasons.some(x => x.part === 'lora'), 'pond LoRa dead -> pond fault, house unknown');

// older firmware (no hw object): infer from values
const old = { dev: 'pond', top: '28.0', bottom: '--', ph: '--', light: '50', level: '40', do: 5, lora: 'MISSING', gsm: 'OK', flags: 1 };
r = H.evaluate(old, 60, []);
ok(['bottom', 'ph', 'lora', 'pump'].every(p => r.reasons.some(x => x.part === p)), 'old firmware: -- and MISSING inferred as faults');

r = H.evaluate({ ...base, do: '--' }, 60, []);
ok(r.reasons.some(x => x.part === 'do'), 'no oxygen estimate -> analytics fault');

// frozen: identical readings for 40 min
const now = 1e9, hist = [];
for (let i = 0; i <= 20; i++) hist.push({ t: now - 2400 + i * 120, d: base });
r = H.evaluate(base, 60, hist);
ok(r.reasons.some(x => x.why === 'frozen'), 'same readings for 40 min -> frozen');
const moving = hist.map((h, i) => ({ t: h.t, d: { ...base, top: String(28 + i * 0.1) } }));
r = H.evaluate(moving[moving.length - 1].d, 60, moving);
ok(!r.reasons.some(x => x.why === 'frozen'), 'changing readings -> not frozen');
r = H.evaluate({ ...base, demo: 1 }, 60, hist.map(h => ({ t: h.t, d: { ...base, demo: 1 } })));
ok(!r.reasons.some(x => x.why === 'frozen'), 'demo mode -> frozen check off');

console.log(fail ? fail + ' FAILED' : 'all passed'); process.exit(fail ? 1 : 0);

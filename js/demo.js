/* Sample data: a realistic pond night, shown ONLY while the pond unit has sent nothing in the
   last 12 h. It is always labelled "sample" on the page and is replaced by the real readings
   as soon as the unit posts. Open the page with ?sample=0 to switch it off.
   Shape of a real fish pond day: oxygen falls all night (no sunlight, fish + algae breathe),
   is lowest just before sunrise, then climbs with photosynthesis to above saturation in the
   afternoon. pH follows oxygen (algae use CO2 by day). Surface water cools at night. */
(function (root) {
  const K = arr => arr.map(([hm, v]) => [hm2m(hm), v]);
  function hm2m(s) { const [h, m] = s.split(':').map(Number); return h * 60 + m; }
  function lerp(points, m) {                       // points sorted by minute, 00:00 .. 24:00
    for (let i = 1; i < points.length; i++) {
      const [m1, v1] = points[i - 1], [m2, v2] = points[i];
      if (m <= m2) return v1 + (v2 - v1) * (m - m1) / (m2 - m1);
    }
    return points[points.length - 1][1];
  }
  const DO = K([['00:00', 5.9], ['01:00', 5.4], ['02:00', 4.9], ['03:00', 4.4], ['03:40', 4.1], ['04:30', 3.8], ['05:15', 3.5],
    ['05:50', 3.4], ['06:20', 3.6], ['07:00', 4.2], ['08:00', 5.3], ['09:00', 6.5], ['10:00', 7.6], ['11:00', 8.5], ['12:00', 9.2],
    ['13:00', 9.8], ['14:00', 10.3], ['15:00', 10.6], ['16:00', 10.7], ['17:00', 10.4], ['18:00', 9.8], ['19:00', 8.9],
    ['20:00', 8.0], ['21:00', 7.3], ['22:00', 6.8], ['23:00', 6.3], ['24:00', 5.9]]);
  const TOP = K([['00:00', 28.1], ['03:00', 27.5], ['06:00', 27.1], ['09:00', 28.0], ['12:00', 29.8], ['14:00', 30.6], ['16:00', 30.4],
    ['18:00', 29.6], ['21:00', 28.8], ['24:00', 28.1]]);
  const BOT = K([['00:00', 27.9], ['06:00', 27.0], ['12:00', 28.1], ['15:00', 28.6], ['18:00', 28.6], ['24:00', 27.9]]);
  const LIGHT = K([['00:00', 0], ['06:10', 0], ['07:30', 30], ['10:00', 70], ['12:30', 88], ['14:30', 80], ['17:00', 45], ['18:20', 8],
    ['18:40', 0], ['24:00', 0]]);
  const PH = K([['00:00', 7.7], ['03:00', 7.45], ['05:30', 7.2], ['08:00', 7.5], ['11:00', 8.0], ['15:00', 8.5], ['18:00', 8.3],
    ['21:00', 8.0], ['24:00', 7.7]]);
  const sat = T => 14.62 - 0.3898 * T + 0.006969 * T * T - 0.00005897 * T * T * T;   // mg/L, fresh water, sea level
  const noise = (t, k) => { const x = Math.sin(t * 12.9898 + k * 78.233) * 43758.5453; return (x - Math.floor(x)) - 0.5; };   // -0.5..0.5, fixed per reading
  const istMin = sec => { const d = new Date((sec + 19800) * 1000); return d.getUTCHours() * 60 + d.getUTCMinutes(); };
  const hhmm = m => String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0');
  const between = (m, a, b) => m >= hm2m(a) && m < hm2m(b);
  const OK = { top: 'ok', bottom: 'ok', ph: 'ok', light: 'ok', level: 'ok', pump: 'ok', lcd: 'ok', lora: 'ok', gsm: 'ok', house: 'ok' };

  function reading(t) {
    const m = istMin(t);
    const top = lerp(TOP, m) + noise(t, 1) * 0.1, bottom = lerp(BOT, m) + noise(t, 2) * 0.1;
    const pump = between(m, '03:40', '06:40') ? 1 : 0;
    const alarm = between(m, '04:35', '05:05') ? 1 : 0;
    const live = between(m, '04:20', '06:00') ? 2 : (between(m, '02:30', '04:20') || between(m, '06:00', '07:00')) ? 1 : 0;
    return {
      sample: 1, dev: 'pond', ver: 'USIRU-POND 1.1.0', time: hhmm(m), demo: 0,
      do: +(lerp(DO, m) + noise(t, 3) * 0.08).toFixed(2), sat: +sat(top).toFixed(2),
      live, tonight: m < hm2m('06:30') ? 2 : 1, alarm, alarmWhy: alarm ? 'DO_LOW' : '', danger: m < hm2m('06:30') ? '05:40' : '05:20',
      top: top.toFixed(1), bottom: bottom.toFixed(1), ph: (lerp(PH, m) + noise(t, 4) * 0.02).toFixed(2),
      light: String(Math.max(0, Math.round(lerp(LIGHT, m) + (lerp(LIGHT, m) > 0 ? noise(t, 5) * 3 : 0)))),
      level: String(Math.round(73 - (m / 1440) + noise(t, 6) * 0.6)), flow: pump ? (7.2 + noise(t, 7) * 0.3).toFixed(1) : '0.0',
      pump, pumpWhy: pump ? 'auto: oxygen low' : '', flags: 0, gsm: 'OK', lora: 'OK', wifi: '192.168.43.57',
      hw: OK, fail: '', houseBits: 0, houseAge: 20 + Math.round((noise(t, 8) + 0.5) * 30)
    };
  }

  // 12 h of readings, one every 2 min, the newest at the last 2-minute mark
  function history(nowSec) {
    const end = Math.floor(nowSec / 120) * 120, out = [];
    for (let t = end - 43200; t <= end; t += 120) out.push({ t, d: reading(t) });
    return out;
  }

  root.UsiruDemo = { history, reading };
})(typeof window !== 'undefined' ? window : globalThis);

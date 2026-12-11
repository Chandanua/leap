/* Live data: real readings from the pond unit + real weather for Mysuru.
   Nothing here is made up. If the board is not online, the page says so.
   - Pond unit posts its status JSON to the relay below (firmware CLOUD_URL), about every 2 min,
     every 20 s in DEMO mode, and at once when the verdict, pump or alarm changes.
   - Weather comes from Open-Meteo (free, no key). */
(function () {
  const RELAY = 'https://ntfy.sh/usiru-gpp-pond-2026/json?poll=1&since=';   // + 'latest' or '12h' (first load: frozen check + analytics)
  // testing only: ?relay=<same-site path> reads recorded posts instead of the live relay
  const qRelay = new URLSearchParams(location.search).get('relay');
  const RELAY_URL = qRelay && qRelay.startsWith('/') ? qRelay + '?since=' : RELAY;
  const WEATHER = 'https://api.open-meteo.com/v1/forecast?latitude=12.2958&longitude=76.6394'
    + '&current=temperature_2m,cloud_cover,relative_humidity_2m&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset,cloud_cover_mean'
    + '&timezone=Asia%2FKolkata&forecast_days=1';
  const ONLINE_SEC = 330;   // newer than 5.5 min = online (normal mode sends every 2 min)
  const SAMPLE_OFF = new URLSearchParams(location.search).get('sample') === '0';

  const TXT = {
    kn: {
      online: 'ಸಾಧನ ಸಂಪರ್ಕದಲ್ಲಿದೆ', offline: 'ಸಾಧನ ಸಂಪರ್ಕದಲ್ಲಿಲ್ಲ', never: 'ಇನ್ನೂ ಯಾವುದೇ ಮಾಹಿತಿ ಬಂದಿಲ್ಲ. ಕೊಳದ ಘಟಕವನ್ನು ಇಂಟರ್ನೆಟ್ Wi‑Fi ಗೆ ಜೋಡಿಸಿ.',
      ago: s => s < 60 ? s + ' ಸೆಕೆಂಡ್ ಹಿಂದೆ' : s < 3600 ? Math.round(s / 60) + ' ನಿಮಿಷ ಹಿಂದೆ' : Math.round(s / 3600) + ' ಗಂಟೆ ಹಿಂದೆ',
      sampleState: 'ಮಾದರಿ ಮಾಹಿತಿ', sampleAge: 'ಮಾದರಿ ಮಾಹಿತಿ: ಕೊಳದ ಘಟಕ ಇನ್ನೂ ಜೋಡಣೆಯಾಗಿಲ್ಲ. ನಿಜವಾದ ರೀಡಿಂಗ್ ಬಂದ ತಕ್ಷಣ ತಾನಾಗಿಯೇ ಬದಲಾಗುತ್ತದೆ.',
      last: 'ಕೊನೆಯ ಮಾಹಿತಿ', devTime: 'ಸಾಧನದ ಸಮಯ', demo: 'DEMO (60x ವೇಗ)',
      do: 'ಆಮ್ಲಜನಕ (ಅಂದಾಜು)', top: 'ಮೇಲ್ಮೈ ತಾಪ', bottom: 'ತಳದ ತಾಪ', ph: 'pH', light: 'ಬೆಳಕು', level: 'ನೀರಿನ ಮಟ್ಟ',
      pump: 'ಪಂಪ್', on: 'ಚಾಲೂ', off: 'ನಿಂತಿದೆ', now: 'ಈಗ', tonight: 'ಇಂದು ರಾತ್ರಿ', danger: 'ಅಪಾಯದ ಸಮಯ', alarm: 'ಅಲಾರಂ', none: 'ಇಲ್ಲ',
      lv: ['ಸುರಕ್ಷಿತ', 'ಎಚ್ಚರ', 'ಅಪಾಯ'], parts: 'ಭಾಗಗಳು',
      wTitle: 'ಮೈಸೂರು ಹವಾಮಾನ (ನೇರ)', wNow: 'ಈಗ', wCloud: 'ಮೋಡ', wMax: 'ಇಂದಿನ ಗರಿಷ್ಠ', wMin: 'ಕನಿಷ್ಠ', wSun: 'ಸೂರ್ಯೋದಯ / ಸೂರ್ಯಾಸ್ತ', wAvg: 'ಇಂದಿನ ಸರಾಸರಿ', wHum: 'ತೇವಾಂಶ',
      hwTitle: 'ಸಾಧನದ ಆರೋಗ್ಯ', pondUnit: 'ಕೊಳದ ಘಟಕ', houseUnit: 'ಮನೆಯ ಘಟಕ', ok: 'ಸರಿ', fault: 'ದೋಷ', unknown: 'ಗೊತ್ತಿಲ್ಲ', na: 'ಜೋಡಿಸಿಲ್ಲ', silent: 'ಮಾಹಿತಿ ಬರುತ್ತಿಲ್ಲ',
      bOk: 'ಎಲ್ಲಾ ಭಾಗಗಳು ಸರಿಯಾಗಿ ಕೆಲಸ ಮಾಡುತ್ತಿವೆ', bFault: 'ಹಾರ್ಡ್‌ವೇರ್ ದೋಷ: ', bNoData: 'ಇನ್ನೂ ಮಾಹಿತಿ ಇಲ್ಲ, ಸಾಧನದ ಆರೋಗ್ಯ ತಿಳಿಯದು',
      bSilent: m => 'ಕೊಳದ ಘಟಕದಿಂದ ' + m + ' ನಿಮಿಷದಿಂದ ಮಾಹಿತಿ ಬಂದಿಲ್ಲ: ವಿದ್ಯುತ್, Wi‑Fi ಅಥವಾ ಬೋರ್ಡ್ ಹಾಳಾಗಿರಬಹುದು. ಘಟಕವನ್ನು ಪರಿಶೀಲಿಸಿ.',
      frozen: m => 'ರೀಡಿಂಗ್‌ಗಳು ' + m + ' ನಿಮಿಷದಿಂದ ಬದಲಾಗಿಲ್ಲ (ಸೆನ್ಸರ್/ಫರ್ಮ್‌ವೇರ್ ನಿಂತಿದೆ)', hSilent: 'ಮನೆಯ ಘಟಕ ಮೌನವಾಗಿದೆ (ವಿದ್ಯುತ್/LoRa)',
      pn: { top: 'ಮೇಲ್ಮೈ ತಾಪ ಸೆನ್ಸರ್', bottom: 'ತಳದ ತಾಪ ಸೆನ್ಸರ್', ph: 'pH ಸೆನ್ಸರ್', light: 'ಬೆಳಕಿನ ಸೆನ್ಸರ್ (LDR)', level: 'ನೀರಿನ ಮಟ್ಟ ಸೆನ್ಸರ್', pump: 'ಪಂಪ್ / ಹರಿವು ಸೆನ್ಸರ್', lcd: 'LCD ಪರದೆ', lora: 'LoRa ರೇಡಿಯೋ', gsm: '4G ಮೋಡೆಮ್ (SMS)',
        button: 'ಬಟನ್', pondlink: 'ಕೊಳದ ಸಂಪರ್ಕ', green: 'ಹಸಿರು LED', yellow: 'ಹಳದಿ LED', red: 'ಕೆಂಪು LED', buzzer: 'ಬಜರ್', do: 'ಆಮ್ಲಜನಕ ಅಂದಾಜು', sensors: 'ಸೆನ್ಸರ್‌ಗಳು', unit: 'ಘಟಕ' },
      wFail: 'ಹವಾಮಾನ ಸಿಗಲಿಲ್ಲ (ಇಂಟರ್ನೆಟ್ ಪರಿಶೀಲಿಸಿ)', wSrc: 'ಮೂಲ: Open-Meteo', wSet: 'ಕೆಳಗಿನ ಲೆಕ್ಕಕ್ಕೆ ಇಂದಿನ ಹವಾಮಾನವನ್ನೇ ಆಯ್ಕೆ ಮಾಡಲಾಗಿದೆ.'
    },
    en: {
      online: 'Device online', offline: 'Device offline', never: 'No data yet. Connect the pond unit to an internet Wi‑Fi.',
      ago: s => s < 60 ? s + ' s ago' : s < 3600 ? Math.round(s / 60) + ' min ago' : Math.round(s / 3600) + ' h ago',
      sampleState: 'Sample data', sampleAge: 'Sample data: the pond unit is not connected yet. Switches to real readings automatically.',
      last: 'Last reading', devTime: 'Device time', demo: 'DEMO (60x speed)',
      do: 'Oxygen (estimate)', top: 'Surface temp', bottom: 'Bottom temp', ph: 'pH', light: 'Light', level: 'Water level',
      pump: 'Pump', on: 'ON', off: 'OFF', now: 'Now', tonight: 'Tonight', danger: 'Danger time', alarm: 'Alarm', none: 'none',
      lv: ['SAFE', 'CAREFUL', 'DANGER'], parts: 'Parts',
      wTitle: 'Mysuru weather (live)', wNow: 'Now', wCloud: 'Cloud', wMax: 'Today max', wMin: 'min', wSun: 'Sunrise / sunset', wAvg: 'today average', wHum: 'Humidity',
      hwTitle: 'Device health', pondUnit: 'Pond unit', houseUnit: 'House unit', ok: 'OK', fault: 'FAULT', unknown: 'unknown', na: 'not fitted', silent: 'not sending',
      bOk: 'All parts are working', bFault: 'Hardware fault: ', bNoData: 'No data yet, device health unknown',
      bSilent: m => 'Pond unit has sent nothing for ' + m + ' min: power, Wi‑Fi or the board may have failed. Check the unit.',
      frozen: m => 'readings unchanged for ' + m + ' min (sensor or firmware stuck)', hSilent: 'House unit is silent (power/LoRa)',
      pn: { top: 'Surface temp sensor', bottom: 'Bottom temp sensor', ph: 'pH sensor', light: 'Light sensor (LDR)', level: 'Water level sensor', pump: 'Pump / flow sensor', lcd: 'LCD screen', lora: 'LoRa radio', gsm: '4G modem (SMS)',
        button: 'Button', pondlink: 'Pond link', green: 'Green LED', yellow: 'Yellow LED', red: 'Red LED', buzzer: 'Buzzer', do: 'Oxygen estimate', sensors: 'Sensors', unit: 'Unit' },
      wFail: 'Could not load weather (check internet)', wSrc: 'Source: Open-Meteo', wSet: 'The forecast below is set from today\'s real weather.'
    }
  };
  const L = () => TXT[window.I18N && window.I18N.lang === 'en' ? 'en' : 'kn'];
  const $ = id => document.getElementById(id);
  const num = (v, u) => (v === undefined || v === null || v === '--' || v === '' || isNaN(Number(v))) ? '--' : Number(v) + (u || '');

  let last = null, lastAt = 0, weather = null, weatherErr = false;
  let history = [], firstPoll = true, lastId = '', sample = false;   // [{t, d}] oldest -> newest, last 12 h (the relay keeps 12 h)

  async function pollDevice() {
    try {
      const txt = await fetch(RELAY_URL + (firstPoll ? '12h' : (lastId || 'latest')), { cache: 'no-store' }).then(r => r.text());
      firstPoll = false;
      const lines = txt.trim().split('\n').filter(Boolean);
      for (const ln of lines) {                       // oldest first
        let ev; try { ev = JSON.parse(ln); } catch (e) { continue; }
        if (ev.event !== 'message') continue;
        if (ev.id) lastId = ev.id;
        let d; try { d = JSON.parse(ev.message); } catch (e) { continue; }
        if (d.test || d.dev !== 'pond') continue;        // ignore test posts
        if (!history.length || ev.time > history[history.length - 1].t) history.push({ t: ev.time, d });
        if (ev.time >= lastAt) { last = d; lastAt = ev.time; }
      }
      const cut = Date.now() / 1000 - 43200; history = history.filter(h => h.t >= cut);
    } catch (e) { /* keep the old value, the age shows it */ }
    drawDevice();
    const V = view();
    if (window.UsiruAna && window.UsiruAna.update) window.UsiruAna.update(V.history, V.last, V.lastAt, sample);
  }

  // real data if the pond unit sent anything in 12 h, else the labelled sample night (js/demo.js)
  function view() {
    if (history.length || SAMPLE_OFF || !window.UsiruDemo) { sample = false; return { last, lastAt, history }; }
    sample = true;
    const h = window.UsiruDemo.history(Date.now() / 1000), z = h[h.length - 1];
    return { last: z.d, lastAt: z.t, history: h };
  }

  function drawDevice() {
    const box = $('liveBox'); if (!box) return;
    const t = L(), V = view(), last = V.last, lastAt = V.lastAt;
    const age = lastAt ? Math.max(0, Math.round(Date.now() / 1000 - lastAt)) : null;
    const online = age !== null && age < ONLINE_SEC;
    $('liveDot').className = 'dot ' + (online ? 'on' : 'off');
    $('liveState').textContent = sample ? t.sampleState : (online ? t.online : t.offline);
    $('liveAge').textContent = sample ? t.sampleAge : last ? t.last + ': ' + t.ago(age) + (last.time ? ' · ' + t.devTime + ' ' + last.time : '') + (last.demo ? ' · ' + t.demo : '') : t.never;
    box.classList.toggle('stale', !online);
    const d = last || {};
    const set = (id, v) => { $(id).textContent = v; };
    set('lvDo', last ? num(d.do, ' mg/L') : '--');
    set('lvTop', last ? num(d.top, '°C') : '--');
    set('lvBottom', last ? num(d.bottom, '°C') : '--');
    set('lvPh', last ? num(d.ph) : '--');
    set('lvLight', last ? num(d.light, '%') : '--');
    set('lvLevel', last ? num(d.level, '%') : '--');
    set('lvPump', last ? (d.pump ? t.on : t.off) + (d.pumpWhy ? ' (' + d.pumpWhy + ')' : '') : '--');
    const lvl = (k, el) => { const v = last ? d[k] : null; const e = $(el); e.textContent = v === null || v === undefined ? '--' : t.lv[v]; e.className = 'badge sm' + (v === null || v === undefined ? '' : ' b' + v); };
    lvl('live', 'lvNow'); lvl('tonight', 'lvTonight');
    set('lvDanger', last ? (d.danger || t.none) : '--');
    set('lvAlarm', last ? (d.alarm ? (d.alarmWhy || 'ON') : t.none) : '--');
    set('lvParts', last ? 'GSM ' + d.gsm + ' · LoRa ' + d.lora + ' · ' + (d.ver || '') : '--');
    drawHealth(age, V);
  }

  function drawHealth(age, V) {
    const box = $('hwBox'); if (!box || !window.UsiruHealth) return;
    const t = L(), H = window.UsiruHealth.evaluate(V.last, age, V.history);
    const name = p => t.pn[p] || p;
    const reasonTxt = r => r.why === 'silent' ? (r.unit === 'house' ? t.hSilent : t.silent)
      : r.why === 'frozen' ? t.frozen(r.min) : r.why;
    const ban = $('hwBanner');
    let cls = 'ok', msg = t.bOk;
    if (H.state === 'nodata') { cls = 'mute'; msg = t.bNoData; }
    else if (H.state === 'silent') { cls = 'bad'; msg = t.bSilent(Math.round(age / 60)); }
    else if (H.state === 'fault') {
      cls = 'bad';
      msg = t.bFault + H.reasons.map(r => (r.unit === 'house' ? t.houseUnit : t.pondUnit) + ' → ' + name(r.part) + ' (' + reasonTxt(r) + ')').join(' · ');
    }
    ban.className = 'hw-banner ' + cls; ban.textContent = (cls === 'bad' ? '⚠ ' : cls === 'ok' ? '✓ ' : '') + msg;
    const unitHead = (u, s) => u + ' · <span class="hw-st ' + s + '">' + (t[s] || s) + '</span>';
    const list = arr => arr.map(x => '<li class="' + x.state + '"><span>' + name(x.part) + '</span><b>' + (x.state === 'fault' ? x.why : t[x.state]) + '</b></li>').join('');
    $('hwTitle').textContent = t.hwTitle;
    $('hwPondT').innerHTML = unitHead(t.pondUnit, H.unitPond);
    $('hwHouseT').innerHTML = unitHead(t.houseUnit, H.unitHouse);
    $('hwPond').innerHTML = list(H.pond);
    $('hwHouse').innerHTML = list(H.house);
  }

  async function loadWeather() {
    try {
      const w = await fetch(WEATHER, { cache: 'no-store' }).then(r => r.json());
      weather = w; weatherErr = false;
      // set the simulator from today's real weather (user can still change it)
      const cloudy = w.daily.cloud_cover_mean[0] >= 70, hot = w.daily.temperature_2m_max[0] >= 33;
      if (window.UsiruSim) window.UsiruSim.setFromWeather({ cloudy, hot });
    } catch (e) { weatherErr = true; }
    drawWeather();
  }

  function drawWeather() {
    const box = $('wBox'); if (!box) return;
    const t = L();
    if (!weather) { box.innerHTML = '<p class="mute">' + (weatherErr ? t.wFail : '…') + '</p>'; return; }
    const c = weather.current, d = weather.daily, hm = s => s.slice(11, 16);
    box.innerHTML =
      '<div class="wrow"><span>' + t.wNow + '</span><b>' + c.temperature_2m + '°C</b></div>' +
      '<div class="wrow"><span>' + t.wCloud + '</span><b>' + c.cloud_cover + '% · ' + t.wAvg + ' ' + d.cloud_cover_mean[0] + '%</b></div>' +
      '<div class="wrow"><span>' + t.wMax + ' / ' + t.wMin + '</span><b>' + d.temperature_2m_max[0] + '° / ' + d.temperature_2m_min[0] + '°</b></div>' +
      '<div class="wrow"><span>' + t.wHum + '</span><b>' + c.relative_humidity_2m + '%</b></div>' +
      '<div class="wrow"><span>' + t.wSun + '</span><b>' + hm(d.sunrise[0]) + ' / ' + hm(d.sunset[0]) + '</b></div>' +
      '<p class="small mute">' + t.wSrc + ' · ' + hm(c.time) + '. ' + t.wSet + '</p>';
    $('wTitle').textContent = t.wTitle;
  }

  function relabel() {
    const t = L();
    const map = { lkDo: 'do', lkTop: 'top', lkBottom: 'bottom', lkPh: 'ph', lkLight: 'light', lkLevel: 'level', lkPump: 'pump', lkNow: 'now', lkTonight: 'tonight', lkDanger: 'danger', lkAlarm: 'alarm', lkParts: 'parts' };
    for (const [id, k] of Object.entries(map)) { const e = $(id); if (e) e.textContent = t[k]; }
    drawDevice(); drawWeather();
  }

  if (window.I18N) window.I18N.onChange(relabel);
  relabel();
  pollDevice(); setInterval(pollDevice, 15000);
  setInterval(drawDevice, 5000);        // keeps "x s ago" honest
  loadWeather(); setInterval(loadWeather, 15 * 60000);
})();

/* Tiny language switch. Kannada text lives in the HTML; English is here. */
(function () {
  const EN = {
    navHome: 'Home', navLive: 'Live', navSim: 'Tonight',
    liveTitle: 'Live from the pond', liveNote: 'These numbers come straight from the pond unit sensors. Until the unit connects, clearly marked sample numbers are shown.', navHow: 'How it works', navFarmer: 'Farmer page',
    pill: 'LEAP Hackathon 2026 · Agritech',
    heroTitle: 'Warn the farmer before the pond runs out of oxygen at night',
    heroLead: 'Fish ponds lose oxygen between midnight and dawn and the fish die. USIRU estimates oxygen from pH, water temperature and light, and tells the farmer about tonight\'s danger hours in advance.',
    f1: 'No costly oxygen sensor', f2: 'Works without internet (LoRa)', f3: 'Kannada SMS and a house alarm', heroCta: 'See live data', heroCta2: 'Farmer page',
    s1k: 'Costly DO sensor', s1v: 'Not needed', s2k: 'Internet', s2v: 'Not needed (LoRa)', s3k: 'Alerts', s3v: 'SMS + house alarm', s4k: 'Language',
    simTitle: 'How will tonight be? (model)',
    simLead: 'Pick today\'s conditions. The same math model that runs inside the pond unit calculates 24 hours of oxygen.',
    tCloudy: 'Cloudy day', tHot: 'Hot day', tAlgae: 'Algae crash', tLow: 'Low water', tPump: 'Pump on in daytime',
    chartNote: 'Thick line = oxygen (mg/L). Red dotted line = 3 mg/L danger level. Yellow band = power hours (9–16).',
    kLow: 'Oxygen at dawn', kDanger: 'Danger time', kPeak: 'Daytime peak',
    howTitle: 'How it works',
    h1: 'Measures', h1p: 'pH, surface and bottom temperature, light, water level and pump water flow.',
    h2: 'Estimates', h2p: 'Algae release oxygen for every bit of carbon they eat. We read oxygen from the pH change.',
    h3: 'Predicts', h3p: 'At 4:15 pm it tells tonight\'s risk and the time danger starts.',
    h4: 'Alerts', h4p: 'Runs the pump while power is on, sends a Kannada SMS, rings a buzzer and lamp in the house.',
    unitsTitle: 'Two units',
    u1: 'Pond unit (ESP1)', u1p: 'ESP32, 2 temperature probes, pH, light, water level, flow sensor, pump, LCD, 4G SMS, LoRa. Its own Wi‑Fi hotspot page and OTA updates.',
    u2: 'House unit (ESP2)', u2p: 'ESP32, LoRa, green/yellow/red lamps, buzzer and an "I\'m awake" button. Alerts from 2–5 km away with no internet.',
    pass: 'password',
    devTitle: 'Connect to the device', devLead: 'Join your phone to the USIRU-POND or USIRU-HOUSE Wi‑Fi, then press the button. The device page shows live data.',
    devGo: 'Open device page',
    foot: 'Team git push and pray · Chandan, Monika, Srujan · LEAP Hackathon, Mysuru',
    // dynamic texts
    lv0: 'SAFE', lv1: 'CAREFUL', lv2: 'DANGER', none: 'none',
    adv0: 'Normal night. Feed as usual. No action needed.',
    adv1: 'Be careful tonight: give only half feed and keep the aerator ready.',
    adv2: 'Danger tonight! No feed. Run the pump before power goes, keep the diesel pump ready. Alarm will ring before the danger time.',
    why: 'Reasons', cloudy: 'cloudy day', hot: 'hot water', algae: 'algae crash', lowWater: 'low water'
  };
  const KN = {
    lv0: 'ಸುರಕ್ಷಿತ', lv1: 'ಎಚ್ಚರ', lv2: 'ಅಪಾಯ', none: 'ಇಲ್ಲ',
    adv0: 'ಸಾಮಾನ್ಯ ರಾತ್ರಿ. ಎಂದಿನಂತೆ ಆಹಾರ ಕೊಡಿ. ಯಾವುದೇ ಕ್ರಮ ಬೇಡ.',
    adv1: 'ಇಂದು ರಾತ್ರಿ ಎಚ್ಚರ: ಅರ್ಧ ಆಹಾರ ಮಾತ್ರ ಕೊಡಿ, ಏರೇಟರ್ ಸಿದ್ಧವಾಗಿಡಿ.',
    adv2: 'ಇಂದು ರಾತ್ರಿ ಅಪಾಯ! ಆಹಾರ ಬೇಡ. ವಿದ್ಯುತ್ ಹೋಗುವ ಮೊದಲೇ ಪಂಪ್ ಚಾಲೂ ಮಾಡಿ, ಡೀಸೆಲ್ ಪಂಪ್ ಸಿದ್ಧವಾಗಿಡಿ. ಅಪಾಯದ ಸಮಯಕ್ಕೂ ಮೊದಲು ಅಲಾರಂ ಮೊಳಗುತ್ತದೆ.',
    why: 'ಕಾರಣಗಳು', cloudy: 'ಮೋಡ ಕವಿದ ದಿನ', hot: 'ಬಿಸಿ ನೀರು', algae: 'ಪಾಚಿ ಸಾವು', lowWater: 'ನೀರು ಕಡಿಮೆ'
  };
  const knHtml = {};
  document.querySelectorAll('[data-i18n]').forEach(el => { knHtml[el.dataset.i18n] = el.textContent; });
  // Always open in Kannada. A switch to English lasts only for this visit (tab). ?lang=en also works.
  try { localStorage.removeItem('usiru-lang'); } catch (e) {}
  const q = new URLSearchParams(location.search).get('lang');
  let lang = (q === 'en' || q === 'kn') ? q : (sessionStorage.getItem('usiru-lang') || 'kn');
  const listeners = [];
  function t(key) { return lang === 'en' ? (EN[key] ?? key) : (KN[key] ?? knHtml[key] ?? EN[key] ?? key); }
  function apply() {
    document.documentElement.lang = lang; document.documentElement.setAttribute('translate', 'no'); document.documentElement.classList.add('notranslate');
    document.querySelectorAll('[data-i18n]').forEach(el => { el.textContent = lang === 'en' ? (EN[el.dataset.i18n] ?? el.textContent) : knHtml[el.dataset.i18n]; });
    const b = document.getElementById('langBtn'); if (b) b.textContent = lang === 'en' ? 'ಕನ್ನಡ' : 'English';
    listeners.forEach(f => f(lang));
  }
  window.I18N = {
    t, get lang() { return lang; },
    set(l) { lang = l; sessionStorage.setItem('usiru-lang', l); apply(); },
    onChange(f) { listeners.push(f); }
  };
  const b = document.getElementById('langBtn');
  if (b) b.addEventListener('click', () => window.I18N.set(lang === 'en' ? 'kn' : 'en'));
  document.addEventListener('DOMContentLoaded', apply);
  if (document.readyState !== 'loading') apply();
})();

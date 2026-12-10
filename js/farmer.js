/* Farmer page - a simple React page (no build step, React from CDN, no JSX).
   1) Settings form in Kannada  ->  makes the SMS / Serial commands for the pond unit
   2) "Tonight check" form       ->  runs the same oxygen model as the pond unit */
(function () {
  const h = React.createElement;
  const { useState, useEffect, useMemo } = React;

  const TXT = {
    kn: {
      title: 'ರೈತರ ಪುಟ', lead: 'ನಿಮ್ಮ ಕೆರೆಯ ವಿವರ ತುಂಬಿ. ಕೆರೆ ಘಟಕಕ್ಕೆ ಕಳುಹಿಸಬೇಕಾದ SMS ಆದೇಶಗಳು ಕೆಳಗೆ ತಾನಾಗಿ ಸಿದ್ಧವಾಗುತ್ತವೆ.',
      setTitle: 'ಕೆರೆ ಘಟಕದ ಸೆಟ್ಟಿಂಗ್‌ಗಳು',
      name: 'ರೈತರ ಹೆಸರು', namePh: 'ಉದಾ: ರಾಮಣ್ಣ', pond: 'ಕೆರೆಯ ಹೆಸರು', pondPh: 'ಉದಾ: ದೊಡ್ಡ ಕೆರೆ',
      owner: 'ಮಾಲೀಕರ ಫೋನ್ ಸಂಖ್ಯೆ', helper: 'ಸಹಾಯಕರ ಫೋನ್ ಸಂಖ್ಯೆ', officer: 'ಮೀನುಗಾರಿಕೆ ಅಧಿಕಾರಿಯ ಫೋನ್ ಸಂಖ್ಯೆ',
      unit: 'ಕೆರೆ ಘಟಕದ SIM ಸಂಖ್ಯೆ', alk: 'ಕ್ಷಾರೀಯತೆ (mg/L CaCO₃)', winS: 'ವಿದ್ಯುತ್ ಆರಂಭ', winE: 'ವಿದ್ಯುತ್ ಮುಕ್ತಾಯ',
      sunrise: 'ಸೂರ್ಯೋದಯ', sunset: 'ಸೂರ್ಯಾಸ್ತ', lang: 'SMS ಭಾಷೆ', calls: 'ಕರೆ ಮಾಡಬೇಕೇ?', yes: 'ಹೌದು', no: 'ಬೇಡ (SMS ಮಾತ್ರ)',
      cmdTitle: 'ಕಳುಹಿಸಬೇಕಾದ ಆದೇಶಗಳು', cmdLead: 'ಪ್ರತಿ ಸಾಲನ್ನು ಮಾಲೀಕರ ಫೋನಿನಿಂದ ಕೆರೆ ಘಟಕದ SIM ಗೆ SMS ಆಗಿ ಕಳುಹಿಸಿ, ಅಥವಾ Serial Monitor ನಲ್ಲಿ ಟೈಪ್ ಮಾಡಿ.',
      copy: 'ನಕಲಿಸಿ', copied: 'ನಕಲಿಸಲಾಗಿದೆ ✓', sms: 'SMS ತೆರೆಯಿರಿ', save: 'ಉಳಿಸಲಾಗಿದೆ (ಈ ಫೋನಿನಲ್ಲಿ)',
      badPhone: 'ಫೋನ್ ಸಂಖ್ಯೆ +91 ನಂತರ 10 ಅಂಕೆ ಇರಬೇಕು', badAlk: 'ಕ್ಷಾರೀಯತೆ 20 ರಿಂದ 400 ರ ನಡುವೆ ಇರಬೇಕು',
      chkTitle: 'ಇಂದು ರಾತ್ರಿ ಪರೀಕ್ಷೆ', chkLead: 'ಇಂದಿನ ಹವಾಮಾನ ಮತ್ತು ಕೆರೆಯ ಸ್ಥಿತಿ ಆಯ್ಕೆ ಮಾಡಿ.',
      sky: 'ಇಂದಿನ ಆಕಾಶ', sunny: 'ಬಿಸಿಲು', cloudy: 'ಮೋಡ', temp: 'ನೀರಿನ ತಾಪಮಾನ', normal: 'ಸಾಮಾನ್ಯ', hot: 'ತುಂಬಾ ಬಿಸಿ (32°C ಮೇಲೆ)',
      algae: 'ನೀರಿನ ಬಣ್ಣ', green: 'ಹಸಿರು (ಸಾಮಾನ್ಯ)', brown: 'ಕಂದು / ಪಾಚಿ ಸತ್ತಿದೆ', water: 'ನೀರಿನ ಮಟ್ಟ', full: 'ಸಾಮಾನ್ಯ', low: 'ಕಡಿಮೆ',
      result: 'ಫಲಿತಾಂಶ', dawn: 'ಬೆಳಗಿನ ಜಾವದ ಆಮ್ಲಜನಕ', dangerAt: 'ಅಪಾಯದ ಸಮಯ', none: 'ಇಲ್ಲ',
      lv: ['ಸುರಕ್ಷಿತ', 'ಎಚ್ಚರ', 'ಅಪಾಯ'],
      adv: ['ಎಂದಿನಂತೆ ಆಹಾರ ಕೊಡಿ.', 'ಅರ್ಧ ಆಹಾರ ಮಾತ್ರ ಕೊಡಿ. ಏರೇಟರ್ ಸಿದ್ಧವಾಗಿಡಿ.', 'ಆಹಾರ ಬೇಡ! ವಿದ್ಯುತ್ ಇರುವಾಗಲೇ ಪಂಪ್ ಓಡಿಸಿ. ಡೀಸೆಲ್ ಪಂಪ್ ಸಿದ್ಧವಾಗಿಡಿ.'],
      hello: 'ನಮಸ್ಕಾರ'
    },
    en: {
      title: 'Farmer page', lead: 'Fill in your pond details. The SMS commands for the pond unit are made for you below.',
      setTitle: 'Pond unit settings',
      name: 'Farmer name', namePh: 'e.g. Ramanna', pond: 'Pond name', pondPh: 'e.g. Big pond',
      owner: 'Owner phone number', helper: 'Helper phone number', officer: 'Fisheries officer phone number',
      unit: 'Pond unit SIM number', alk: 'Alkalinity (mg/L CaCO₃)', winS: 'Power starts', winE: 'Power ends',
      sunrise: 'Sunrise', sunset: 'Sunset', lang: 'SMS language', calls: 'Make phone calls?', yes: 'Yes', no: 'No (SMS only)',
      cmdTitle: 'Commands to send', cmdLead: 'Send each line as an SMS from the owner phone to the pond unit SIM, or type it in the Serial Monitor.',
      copy: 'Copy', copied: 'Copied ✓', sms: 'Open SMS', save: 'Saved (on this phone)',
      badPhone: 'Phone must be +91 followed by 10 digits', badAlk: 'Alkalinity must be between 20 and 400',
      chkTitle: 'Tonight check', chkLead: 'Pick today\'s weather and pond condition.',
      sky: 'Sky today', sunny: 'Sunny', cloudy: 'Cloudy', temp: 'Water temperature', normal: 'Normal', hot: 'Very hot (above 32°C)',
      algae: 'Water colour', green: 'Green (normal)', brown: 'Brown / algae died', water: 'Water level', full: 'Normal', low: 'Low',
      result: 'Result', dawn: 'Oxygen at dawn', dangerAt: 'Danger time', none: 'none',
      lv: ['SAFE', 'CAREFUL', 'DANGER'],
      adv: ['Feed as usual.', 'Give only half feed. Keep the aerator ready.', 'No feed! Run the pump while power is on. Keep the diesel pump ready.'],
      hello: 'Hello'
    }
  };

  const DEF = { name: '', pond: '', owner: '+91', helper: '', officer: '', unit: '', alk: '120', winS: '09:00', winE: '16:00', sunrise: '06:20', sunset: '18:10', lang: 'KN', calls: 'OFF' };
  const phoneOk = p => p === '' || p === '+91' || /^\+91\d{10}$/.test(p.replace(/\s/g, ''));
  const hhmm = m => { m = ((Math.round(m) % 1440) + 1440) % 1440; return String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0'); };

  function useLang() {
    const [lang, setLang] = useState(window.I18N.lang);
    useEffect(() => { window.I18N.onChange(setLang); }, []);
    return lang === 'en' ? 'en' : 'kn';
  }

  function Field({ label, children, error }) {
    return h('div', null, h('label', null, label), children, error ? h('div', { className: 'err' }, error) : null);
  }

  function Settings({ L }) {
    const [f, setF] = useState(() => { try { return Object.assign({}, DEF, JSON.parse(localStorage.getItem('usiru-farmer') || '{}')); } catch (e) { return DEF; } });
    const [copied, setCopied] = useState(false);
    useEffect(() => { localStorage.setItem('usiru-farmer', JSON.stringify(f)); }, [f]);
    const set = k => e => setF(Object.assign({}, f, { [k]: e.target.value }));
    const inp = (k, extra) => h('input', Object.assign({ value: f[k], onChange: set(k) }, extra || {}));

    const alkBad = !(Number(f.alk) >= 20 && Number(f.alk) <= 400);
    const cmds = useMemo(() => {
      const c = [];
      const clean = p => p.replace(/\s/g, '');
      if (phoneOk(f.owner) && f.owner.length > 3) c.push('OWNER ' + clean(f.owner));
      if (phoneOk(f.helper) && f.helper.length > 3) c.push('HELPER ' + clean(f.helper));
      if (phoneOk(f.officer) && f.officer.length > 3) c.push('OFFICER ' + clean(f.officer));
      if (!alkBad) c.push('ALK ' + Number(f.alk));
      c.push('WINDOW ' + f.winS + '-' + f.winE);
      c.push('SUNRISE ' + f.sunrise);
      c.push('SUNSET ' + f.sunset);
      c.push('LANG ' + f.lang);
      c.push('CALLS ' + f.calls);
      c.push('STATUS');
      return c;
    }, [f, alkBad]);

    const copy = () => { navigator.clipboard && navigator.clipboard.writeText(cmds.join('\n')).then(() => { setCopied(true); setTimeout(() => setCopied(false), 1500); }); };
    const smsHref = 'sms:' + (f.unit || '').replace(/\s/g, '') + '?body=' + encodeURIComponent(cmds.join('\n'));

    return h('div', { className: 'grid g2' },
      h('div', { className: 'card' },
        h('h2', null, L.setTitle),
        f.name ? h('p', null, L.hello + ', ' + f.name + ' 🙏') : null,
        h('div', { className: 'row' },
          h(Field, { label: L.name }, inp('name', { placeholder: L.namePh, lang: 'kn' })),
          h(Field, { label: L.pond }, inp('pond', { placeholder: L.pondPh, lang: 'kn' }))),
        h(Field, { label: L.owner, error: phoneOk(f.owner) ? null : L.badPhone }, inp('owner', { inputMode: 'tel', placeholder: '+919876543210' })),
        h('div', { className: 'row' },
          h(Field, { label: L.helper, error: phoneOk(f.helper) ? null : L.badPhone }, inp('helper', { inputMode: 'tel', placeholder: '+91...' })),
          h(Field, { label: L.officer, error: phoneOk(f.officer) ? null : L.badPhone }, inp('officer', { inputMode: 'tel', placeholder: '+91...' }))),
        h(Field, { label: L.unit, error: phoneOk(f.unit) ? null : L.badPhone }, inp('unit', { inputMode: 'tel', placeholder: '+91...' })),
        h('div', { className: 'row' },
          h(Field, { label: L.alk, error: alkBad ? L.badAlk : null }, inp('alk', { type: 'number', min: 20, max: 400 })),
          h(Field, { label: L.lang }, h('select', { value: f.lang, onChange: set('lang') }, h('option', { value: 'KN' }, 'ಕನ್ನಡ'), h('option', { value: 'EN' }, 'English')))),
        h('div', { className: 'row' },
          h(Field, { label: L.winS }, inp('winS', { type: 'time' })),
          h(Field, { label: L.winE }, inp('winE', { type: 'time' }))),
        h('div', { className: 'row' },
          h(Field, { label: L.sunrise }, inp('sunrise', { type: 'time' })),
          h(Field, { label: L.sunset }, inp('sunset', { type: 'time' }))),
        h(Field, { label: L.calls }, h('select', { value: f.calls, onChange: set('calls') }, h('option', { value: 'OFF' }, L.no), h('option', { value: 'ON' }, L.yes))),
        h('p', { className: 'small mute' }, L.save)),
      h('div', { className: 'card' },
        h('h2', null, L.cmdTitle),
        h('p', { className: 'mute' }, L.cmdLead),
        h('div', { className: 'cmds' }, cmds.join('\n')),
        h('div', { style: { display: 'flex', gap: 8, marginTop: 12, flexWrap: 'wrap' } },
          h('button', { className: 'btn', onClick: copy }, copied ? L.copied : L.copy),
          h('a', { className: 'btn alt', href: smsHref, style: { textDecoration: 'none' } }, L.sms))));
  }

  function TonightCheck({ L }) {
    const [o, setO] = useState({ sky: 'sunny', temp: 'normal', algae: 'green', water: 'full' });
    const set = k => e => setO(Object.assign({}, o, { [k]: e.target.value }));
    const r = useMemo(() => Usiru.simulateDay({ cloudy: o.sky === 'cloudy', hot: o.temp === 'hot', algaeCrash: o.algae === 'brown', lowWater: o.water === 'low' }), [o]);
    const sel = (k, opts) => h('select', { value: o[k], onChange: set(k) }, opts.map(([v, txt]) => h('option', { key: v, value: v }, txt)));
    return h('div', { className: 'card', style: { marginTop: 14 } },
      h('h2', null, L.chkTitle), h('p', { className: 'mute' }, L.chkLead),
      h('div', { className: 'grid g4' },
        h(Field, { label: L.sky }, sel('sky', [['sunny', '☀️ ' + L.sunny], ['cloudy', '☁️ ' + L.cloudy]])),
        h(Field, { label: L.temp }, sel('temp', [['normal', L.normal], ['hot', L.hot]])),
        h(Field, { label: L.algae }, sel('algae', [['green', L.green], ['brown', L.brown]])),
        h(Field, { label: L.water }, sel('water', [['full', L.full], ['low', L.low]]))),
      h('div', { className: 'verdict', style: { marginTop: 16 } },
        h('div', { className: 'badge b' + r.level }, L.lv[r.level]),
        h('div', { className: 'stat' }, h('div', { className: 'k' }, L.dawn), h('div', { className: 'v' }, r.low.DO.toFixed(1) + ' mg/L')),
        h('div', { className: 'stat' }, h('div', { className: 'k' }, L.dangerAt), h('div', { className: 'v' }, r.danger ? hhmm(r.danger.tot) : L.none))),
      h('div', { className: 'advice' }, L.adv[r.level]));
  }

  function App() {
    const lang = useLang();
    const L = TXT[lang];
    return h('div', null,
      h('section', { className: 'hero' }, h('h1', null, L.title), h('p', { className: 'lead' }, L.lead)),
      h(Settings, { L }),
      h(TonightCheck, { L }));
  }

  ReactDOM.createRoot(document.getElementById('root')).render(h(App));
})();

/* Home page: simulator chart + verdict (plain JavaScript) */
(function () {
  const opts = { cloudy: false, hot: false, algaeCrash: false, lowWater: false, pump: false };
  const t = k => window.I18N.t(k);
  const hhmm = m => { m = ((Math.round(m) % 1440) + 1440) % 1440; return String(Math.floor(m / 60)).padStart(2, '0') + ':' + String(m % 60).padStart(2, '0'); };

  document.querySelectorAll('#toggles .tg').forEach(el => {
    el.addEventListener('click', () => { opts[el.dataset.k] = !opts[el.dataset.k]; el.classList.toggle('on', opts[el.dataset.k]); render(); });
  });
  document.getElementById('devGo').addEventListener('click', () => {
    const ip = document.getElementById('devIp').value.trim().replace(/^https?:\/\//, '');
    // opens a preview of the device page (sample data) with a link to the real one at http://<ip>/
    if (/^[\w.-]+(:\d+)?$/.test(ip)) window.open('device.html?ip=' + encodeURIComponent(ip), '_blank', 'noopener');
  });

  function draw(r) {
    const c = document.getElementById('chart');
    const dpr = window.devicePixelRatio || 1;
    const W = c.clientWidth, H = c.clientHeight;
    c.width = W * dpr; c.height = H * dpr;
    const g = c.getContext('2d'); g.setTransform(dpr, 0, 0, dpr, 0, 0);
    const L = 40, R = 12, T = 14, B = 28, maxY = 14;
    const x = tot => L + (tot - 360) / 1440 * (W - L - R);
    const y = v => T + (1 - Math.min(v, maxY) / maxY) * (H - T - B);
    g.clearRect(0, 0, W, H);
    // night shading
    g.fillStyle = 'rgba(14,107,104,.06)'; g.fillRect(x(r.sunset), T, x(r.sunrise + 1440) - x(r.sunset), H - T - B);
    // power window
    g.fillStyle = 'rgba(224,160,48,.14)'; g.fillRect(x(r.winStart), T, x(r.winEnd) - x(r.winStart), H - T - B);
    // grid
    g.strokeStyle = '#eceef0'; g.fillStyle = '#5f6b76'; g.font = '12px Noto Sans, sans-serif'; g.lineWidth = 1;
    for (let v = 0; v <= maxY; v += 2) { g.beginPath(); g.moveTo(L, y(v)); g.lineTo(W - R, y(v)); g.stroke(); g.fillText(v, 8, y(v) + 4); }
    for (let h = 6; h <= 30; h += 3) { const xx = x(h * 60); g.fillText(hhmm(h * 60), xx - 16, H - 8); }
    // danger + caution lines
    g.setLineDash([6, 5]);
    g.strokeStyle = '#c62828'; g.beginPath(); g.moveTo(L, y(3)); g.lineTo(W - R, y(3)); g.stroke();
    g.strokeStyle = 'rgba(154,103,0,.45)'; g.beginPath(); g.moveTo(L, y(4)); g.lineTo(W - R, y(4)); g.stroke();
    g.setLineDash([]);
    // saturation
    g.strokeStyle = '#c3c9ce'; g.beginPath();
    r.pts.forEach((p, i) => i ? g.lineTo(x(p.tot), y(p.sat)) : g.moveTo(x(p.tot), y(p.sat))); g.stroke();
    // DO
    g.strokeStyle = '#0e6b68'; g.lineWidth = 3; g.beginPath();
    r.pts.forEach((p, i) => i ? g.lineTo(x(p.tot), y(p.DO)) : g.moveTo(x(p.tot), y(p.DO))); g.stroke();
    // danger marker
    if (r.danger) { g.fillStyle = '#c62828'; g.beginPath(); g.arc(x(r.danger.tot), y(r.danger.DO), 6, 0, 7); g.fill(); }
  }

  function render() {
    const r = Usiru.simulateDay(opts);
    draw(r);
    const b = document.getElementById('badge');
    b.className = 'badge b' + r.level; b.textContent = t('lv' + r.level);
    document.getElementById('vLow').textContent = r.low.DO.toFixed(1) + ' mg/L';
    document.getElementById('vDanger').textContent = r.danger ? hhmm(r.danger.tot) : t('none');
    document.getElementById('vPeak').textContent = Math.max(...r.pts.map(p => p.DO)).toFixed(1) + ' mg/L';
    const why = r.reasons.map(k => t(k === 'algaeCrash' ? 'algae' : k)).join(', ');
    document.getElementById('advice').textContent = t('adv' + r.level) + (why ? '  ·  ' + t('why') + ': ' + why : '');
  }

  // live.js calls this with today's real Mysuru weather
  window.UsiruSim = {
    setFromWeather(w) {
      opts.cloudy = !!w.cloudy; opts.hot = !!w.hot;
      document.querySelectorAll('#toggles .tg').forEach(el => el.classList.toggle('on', !!opts[el.dataset.k]));
      render();
    }
  };

  window.I18N.onChange(render);
  window.addEventListener('resize', render);
  render();
})();

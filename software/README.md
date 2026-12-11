# ಉಸಿರು · USIRU — web app (`software` branch)

Live: **https://git-push-and-pray.onrender.com**

This branch holds **only the web app**. The ESP32 code is in the `firmware` branch.

| Page | Built with | What it does |
|---|---|---|
| `index.html` | HTML + CSS + plain JavaScript | Home page, "How will tonight be?" oxygen simulator (chart + verdict), the two units, link to the device page |
| `farmer.html` | simple React 18 (from CDN, no build step) | Farmer page in Kannada: settings form that makes the SMS commands for the pond unit, and a quick "tonight check" |

Kannada is the default language (font: Noto Sans Kannada). The **English / ಕನ್ನಡ** button switches every page.

## Files
```
index.html        home page
farmer.html       React page
css/style.css     all styles
js/model.js       oxygen model (same math as firmware/UsiruPond/usiru_model.h)
js/i18n.js        Kannada / English switch
js/app.js         home page simulator + chart
js/farmer.js      React farmer page
js/live.js        live pond data + Mysuru weather
js/health.js      hardware health: which unit + part failed (tests: node tools/test_health.js)
```

## Run on your laptop
Open `index.html` in a browser, or run `python -m http.server 8000` here and open http://localhost:8000.

## Deploy (Render)
Static Site → repo `Chandanua/leap`, branch `software`, build command empty, publish directory `.`.
Every push to `software` redeploys automatically.

## Device pages (offline)
The ESP32 boards serve their own pages over their Wi‑Fi hotspot (no internet needed):
- Pond unit: Wi‑Fi `USIRU-POND`, password `usiru1234`, open http://192.168.4.1
- House unit: Wi‑Fi `USIRU-HOUSE`, password `usiru1234`, open http://192.168.4.1

Team **git push and pray** — Chandan, Monika, Srujan · LEAP Hackathon 2026, Mysuru.

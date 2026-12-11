# ಉಸಿರು · USIRU — fish-pond oxygen early warning

LEAP Hackathon, Mysuru (Problem 8, Agritech) · Team **git push and pray**: Chandan, Monika, Srujan

USIRU warns the farmer before a fish pond runs out of oxygen at night. It estimates dissolved
oxygen from water temperature, light and pH (no costly oxygen sensor), switches the aerator pump
on by itself, and raises the alarm in Kannada by LoRa house unit, SMS and call. It works without internet.

| Folder | What | Also on branch |
|---|---|---|
| [`software/`](software/) | Web app: live readings, device-health check, real-data analytics, Kannada farmer page. Plain HTML/CSS/JS, no build step. Live: https://git-push-and-pray.onrender.com | `software` (Render deploys from it) |
| [`firmware/`](firmware/) | Two ESP32 Arduino sketches: `UsiruPond` (sensors, model, pump, 4G, LoRa, LCD) and `UsiruHouse` (LoRa, LEDs, buzzer, button). Setup steps in `firmware/README.md` | `firmware` |

How the data travels: pond ESP32 → Wi-Fi → ntfy.sh relay → website. The house ESP32 talks to the pond over LoRa.
No API keys are needed (ntfy.sh and Open-Meteo are free and keyless).

Tests (web app): `node software/tools/test_health.js` and `node software/tools/test_analytics.js`.

# Pond oxygen night alarm (software)

Fish ponds lose stock overnight when dissolved oxygen crashes. We have no oxygen probe, so we
**predict** the crash from the conditions that cause it, run the aerators by ourselves, and wake the farmer.
Everything works with **no internet, no SIM card and no SD card**.

```
Pond unit (ESP32)  --LoRa-->  House unit (ESP32)  --own WiFi-->  any phone / laptop
 sensors, score,               bedside alarm,                     http://192.168.4.1
 1-hour prediction,            hotspot + web server,              Dashboard, Alerts,
 pumps, pump-fail check,       30 nights in flash                 Control, Analytics
 SMS + calls (A7670C)
```

## What is in this repo

| Folder | What it is |
| --- | --- |
| `firmware/pond_unit/` | ESP32 code for the floating box. `danger_score.h` = the algorithm, `predictor.h` = 1-hour prediction, `config.h` = all settings |
| `firmware/house_unit/` | ESP32 code for the bedside unit: alarm, WiFi hotspot, web server, flash log. `web_page.h` is generated from `web/index.html` |
| `web/index.html` | The web app (one file). Opened from the house unit, over USB, or alone as a simulator |
| `tools/` | Laptop tests + the script that copies the web app into the firmware |
| `docs/HARDWARE_NOTES.md` | Pin plan + wiring warnings for the hardware teammate |
| `questions.md` | Open questions for the team |

## 1. Try it right now (no hardware)

Open `web/index.html` in Chrome. It runs a built-in **simulator** of a hot, cloudy night
(6 pm → 7 am in about 5 minutes). All pages and buttons work.

## 2. Flash the boards (Arduino IDE 2)

1. **Board package:** File → Preferences → Additional boards URL:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`, then Boards Manager → install **esp32 by Espressif**.
2. **Libraries** (Library Manager): `LoRa` (Sandeep Mistry), `OneWire`, `DallasTemperature`,
   `Adafruit BME280 Library` (+ `Adafruit Unified Sensor`), `RTClib` (Adafruit), `LiquidCrystal I2C` (Frank de Brabander).
   WiFi, WebServer, LittleFS and Preferences come with the board package.
3. Board: **ESP32 Dev Module**. Partition scheme: **Default 4MB with spiffs**. Upload speed 921600.
4. Open `firmware/pond_unit/pond_unit.ino` → Upload to the pond ESP32.
5. Open `firmware/house_unit/house_unit.ino` → Upload to the house ESP32.
6. Serial Monitor at **115200** shows what each board found (probes, BME280, LoRa…).

If a part is not connected yet, set it to `false` in `config.h` (for example `PH_SENSOR_FITTED`).
The code skips missing parts instead of crashing.

## 3. Open the dashboard

1. On a phone or laptop, join WiFi **PondAlarm-XXXX** (password `pond1234`, see `firmware/house_unit/config.h`).
2. Open **http://192.168.4.1** (laptops also: http://pond.local).
3. Control PIN: `1234`.
4. Tap **🔇 Sound off** once so the phone can play the siren on alarm.

**Backup over USB:** plug the house unit into a laptop, open `web/index.html` in Chrome or Edge →
**Data source** → `2` → pick the COM port.

## 4. The live demo (5-minute night)

- Press the pond unit's **test button** once (or Control → *Start 5-min demo night*).
- The story: GREEN at dusk → YELLOW (pump 1) → the prediction card warns **"RED expected in 1 hour"** and pump 1 starts early →
  RED after midnight (both pumps, house buzzer + Kannada voice, phone siren) → press **silence** → back to GREEN at sunrise.
- **Pump failure:** lift pump 1 out of the water (or Control → *Fake pump failure*). Within ~15 s: **AERATOR FAILED**, pump 2 starts.
- Hold the test button **3 s** = 30-second test alarm.

## 5. SMS and phone calls (A7670C + SIM)

1. Put an active SIM with an SMS pack in the A7670C. Connect its antenna, and give it its own 5 V 2 A supply.
2. In `firmware/pond_unit/config.h`, set `FARMER_PHONE` to the demo phone, for example `"+919876543210"`.
3. Upload. The dashboard tile **SMS / calls** should say **Ready** with a signal of 10/31 or more.
4. Control page: **Send test SMS** and **Test phone call**.

| When | What the farmer gets |
| --- | --- |
| Prediction says danger within 1 hour | Warning SMS (at most once an hour) |
| RED | Alert SMS with the reasons |
| Pump failure | Alert SMS "AERATOR FAILED" |
| Still nobody has responded after 90 s (25 s in demo) | Phone call, repeated every 5 min, up to 3 calls |
| 7 am | Night report SMS: highest score, minutes in red, pump minutes, failures |

The calls stop when the farmer does any of these:

- presses the silence button
- replies **OK**
- answers the call
- gives a **missed call** to the pond's SIM

The farmer can text these commands to the pond SIM. Only `FARMER_PHONE` and `HELPER_PHONE` are obeyed.

- **STATUS** sends back the current state.
- **OK** acknowledges the alarm and stops the calls.
- **P1 ON / P1 OFF / P2 ON / P2 OFF** switch a pump for 60 or 30 minutes. It then goes back to auto by itself.
- **AUTO** hands the pumps back to the algorithm.

A missed call from the farmer means "I'm awake", and the pond replies with a STATUS SMS. That works without any internet.

## 6. How the algorithm works

**Danger score (0–10)**:

| Rule | Points | Why |
| --- | --- | --- |
| Dark (LDR) | +2 | algae stop making oxygen |
| 2–6 am (RTC) | +2 | oxygen is lowest before sunrise |
| Water > 30 °C / 28–30 °C | +2 / +1 | warm water holds less oxygen |
| Cloudy day (light total) or pressure falling | +1 | less oxygen made in the day |
| Top–bottom water gap > 2 °C | +1 | layers can flip |
| Low water level | +1 | shallow water heats up faster |
| pH falling > 0.3 since 6 pm | +1 | CO₂ building up |
| Water probes broken at night | +1 | fail-safe: unknown = risky |

The levels are 0–3 GREEN, 4–6 YELLOW (pump 1), and 7+ RED (both pumps + alarm). Other parts of the algorithm:

- **Prediction:** a straight-line trend of water temp and pH over the last 30 min is projected 60 min ahead, then scored with the same rules. If the result is RED, pump 1 starts early.
- **Hold time:** the level goes up at once, but goes down only after 20 minutes. This stops pump flicker.
- **Pump-fail check:** if the pump is ON but the flow sensor counts fewer than 3 pulses in 2 s, twice in a row, the system raises an alarm and starts the backup pump.
- **Clean readings:** analog sensors are read 5 times and the median is used. Readings also get range checks and a stuck-sensor check.
- **Offline weather:** a BME280 pressure drop of more than 2 hPa in 3 hours means the weather is turning.
- **Thresholds:** the user sets limits in the app. They are stored on the pond unit, with a dead-band so a value on the edge doesn't spam alerts.

## 7. Tests (on a laptop)

```
g++ -std=c++17 -I firmware/pond_unit tools/test_score.cpp -o test_score && ./test_score
node tools/test_web_algo.js
```

The first runs the rule tests and a full simulated night. The second checks that the web app gives the same answer
as the firmware on 3000 random cases.

After changing `web/index.html`, run `python tools/embed_web.py` and re-upload the house unit.

## 8. Calibrating the pH probe (10 minutes)

1. Put the probe in pH 7 buffer. Note the voltage printed on USB, or compute `analogRead * 3.3 / 4095`. This is V7.
2. Put it in pH 4 buffer and note the voltage. This is V4.
3. In `firmware/pond_unit/config.h`, set `PH_V_AT_7 = V7` and `PH_PER_VOLT = (4 - 7) / (V4 - V7)`.

If the readings jump around in water, set `PH_SENSOR_FITTED false`. The score still works.

## 9. Field upgrades (already prepared)

- **A second phone (worker / neighbour):** set `HELPER_PHONE` in the pond `config.h`.
- **Push notification:** set `STA_SSID` and `NTFY_TOPIC` in the house `config.h`, and install the ntfy app on the farmer's phone.
- **Longer radio range:** set `LORA_SF 9` on both units.

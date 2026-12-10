# ಉಸಿರು · USIRU — ESP32 firmware (`firmware` branch)

Two Arduino sketches, one per board:

| Board | Folder | Upload to |
|---|---|---|
| **ESP1 – Pond unit** | `UsiruPond/UsiruPond.ino` + `UsiruPond/usiru_model.h` | the ESP32 at the pond (sensors, pump, 4G, LoRa, LCD) |
| **ESP2 – House unit** | `UsiruHouse/UsiruHouse.ino` | the ESP32 in the farmer's house (LoRa, 3 LEDs, buzzer, button) |

The web app is in the `software` branch (live at https://git-push-and-pray.onrender.com).

## 1. Arduino IDE setup (once)
1. Boards Manager → install **esp32 by Espressif** (2.0.17 or 3.x both work).
2. Library Manager → install exactly these 4:
   **OneWire**, **DallasTemperature**, **LiquidCrystal_I2C** (Frank de Brabander), **LoRa** (Sandeep Mistry).
   (WiFi, WebServer, ArduinoOTA, Update, HTTPUpdate, Preferences, Wire, SPI, ESPmDNS come with the ESP32 core.)
3. Board: **ESP32 Dev Module**. Partition scheme: **Default 4MB with spiffs** (has room for OTA). Upload speed 921600.
4. Open `UsiruPond/UsiruPond.ino` → Upload to ESP1. Open `UsiruHouse/UsiruHouse.ino` → Upload to ESP2.
5. Serial Monitor: **115200**, line ending **Newline**. Type `HELP`.

## 2. Passwords and keys (prototype – kept open on purpose)
| What | Pond unit (ESP1) | House unit (ESP2) |
|---|---|---|
| Wi‑Fi hotspot | `USIRU-POND` / `usiru1234` | `USIRU-HOUSE` / `usiru1234` |
| Page | http://192.168.4.1 | http://192.168.4.1 |
| Home Wi‑Fi it joins | `git-push-and-pray` / `pray12345` (change with `WIFI <ssid> <pass>`) | same |
| Web login (commands, OTA) | `admin` / `usiru1234` | `admin` / `usiru1234` |
| ArduinoOTA | host `usiru-pond`, password `usiru-ota` | host `usiru-house`, password `usiru-ota` |
| Internet OTA file | `.../releases/latest/download/UsiruPond.ino.bin` | `.../releases/latest/download/UsiruHouse.ino.bin` |
| Owner phone | `+919999999999` placeholder → send `OWNER +91...` | – |

## 3. Updating the code without a USB cable (OTA)
Three ways, from nearest to farthest:
1. **ArduinoOTA (Arduino IDE)** – laptop on the same Wi‑Fi (join `USIRU-POND`, or both on the `git-push-and-pray` hotspot).
   Tools → Port → *network port* `usiru-pond at 192.168.4.1` → Upload. Password `usiru-ota`.
2. **Web upload** – Sketch → *Export Compiled Binary*. Phone/laptop on the hotspot → http://192.168.4.1/update →
   login `admin` / `usiru1234` → choose `UsiruPond.ino.bin` → Upload. The board flashes and restarts.
3. **From anywhere (internet OTA)** – put the board on a Wi‑Fi with internet (`WIFI <ssid> <pass>`).
   Upload the exported `.bin` to a GitHub release of `Chandanua/leap` with the names above.
   Then send the command `OTA` – by **SMS from the owner/officer phone** (works from anywhere with mobile signal),
   from the web page button, or from the Serial Monitor. The board downloads the new firmware and restarts.
   Use `OTAURL <url>` to point it at another file. Without internet the board keeps working fully offline.

## 4. Step-by-step test (connect ONE module at a time, run `DIAG` after each)
Always: power off → connect the next module → power on → Serial Monitor → `DIAG`.

**Pond unit (ESP1)**
1. **Bare ESP32** – upload. Expect boot text, `DS18B20: found 0 of 2 -> MISSING`, `LCD: MISSING`, `LoRa: MISSING`,
   `GSM: MISSING`, `Hotspot: USIRU-POND`. Join the Wi‑Fi on your phone → open http://192.168.4.1 → page loads. ✔ Wi‑Fi + web OK.
2. **OTA check** – change `FW_VERSION`, Export binary, upload through http://192.168.4.1/update. After restart the new version prints. ✔
3. **LCD** (SDA 21, SCL 22, 5V) – `DIAG` → I2C scan shows `0x27` or `0x3F`, LCD shows `USIRU pond unit`.
   Blank screen? Turn the blue contrast screw.
4. **DS18B20 x2** (GPIO 4 + 4.7k to 3.3V) – `DIAG` → `DS18B20 count 2`, both near room temp. Hold the TOP probe in your hand:
   its number should rise. If the BOTTOM one rises, send `SWAP`.
5. **LDR** (GPIO 35 + 10k to 3.3V) – cover it: light % drops near 0. Torch on it: near 100.
6. **Water level strip** (S 39, + 33) – dry: ~0 %. Dip in a glass of water: level rises. Below 20 % = low water flag.
7. **pH module** (OUT via 10k/20k divider to 34) – probe in buffer 6.86 → wait 1 min → `CAL 6.86`.
   Rinse, buffer 4.00 → `CAL 4.00`. `DIAG` now shows pH close to the buffer. Tap water should read ~7–8.
8. **Flow sensor** (yellow via 10k/20k to 27) – blow through it: `Flow` > 1 Hz.
9. **Pump + L293D** (GPIO 32 → IN1) – `PUMPS ON` → motor runs, `PUMPS OFF` → stops, `PUMPS AUTO` → back to auto.
   Pump ON with no water flow for 2 min → `PUMP_FAULT` alarm (in demo 4 s).
10. **Buzzer** (GPIO 2) – `TESTCALL` opens a test alarm → buzzer chirps. Press BOOT → alarm acknowledged, silent.
11. **LoRa RA-02** (5/18/23/19, **3.3V only**) – `LoRa: OK`. Serial shows `LoRa -> U8,...` every 60 s (3 s in demo).
12. **A7670C 4G** (TXD→16, RXD→17, own 5V 2A supply, common GND, SIM + antenna) – `GSM: A7670C found`.
    `GSMDIAG` → `+CPIN: READY`, `+CSQ: 10..31`, `+CEREG: 0,1` (or `0,5`). Then `OWNER +91xxxxxxxxxx` and `TESTSMS` → SMS arrives.
    Reply `OK` from that phone → alarm closes. Send `STATUS` by SMS → the unit replies.

**House unit (ESP2)**
1. Bare board – LED sweep green → yellow → red at boot (once LEDs are wired), `Hotspot: USIRU-HOUSE`, page at http://192.168.4.1.
2. LEDs 13/32/33 + buzzer 27 – watch the boot sweep and beep.
3. LoRa (RST 14) – `LoRa: OK`. With the pond unit on: `LoRa <- U8,...` lines; green (or yellow/red) LED follows the pond.
4. Button GPIO 4 – on the pond send `TESTCALL` → house red blinks + buzzer. Press the button → buzzer stops, it sends `U8A`,
   the pond prints `ALARM acknowledged by house button`.
5. Switch the pond off → after ~5 packet gaps the house blinks yellow and beeps once a minute (link lost).

## 5. Demo for the judges (10 min)
`DEMO ON` on the pond unit: clock runs 60x from 15:00, one step every 5 s, LoRa every 3 s.
- 15:15 (≈15 s): tonight's verdict + SMS.
- Cover the LDR (night) and drop pH (or warm the TOP probe then cool it fast for a turnover).
- `DO 2.5` simulates a handheld meter reading → live RED → SMS + house alarm → press the house button.
`DEMO OFF` when done.

## 6. All commands
`STATUS` `DIAG` `GSMDIAG` `HELP` `OWNER/HELPER/OFFICER +91..` `ALK x` `DO x` `CAL 6.86` `CAL 4.00`
`WINDOW hh:mm-hh:mm` `SUNRISE hh:mm` `SUNSET hh:mm` `TIME hh:mm` `MARGIN x` `PUMPS ON/OFF/AUTO` `DEMO ON/OFF`
`CALLS ON/OFF` `LANG KN/EN` `SWAP` `VERDICT` `TESTSMS` `TESTCALL` `OK` `WIFI <ssid> <pass>` `OTA` `OTAURL <url>` `REBOOT`

By SMS only the owner and officer may send commands (strangers are ignored); owner and helper may send `OK`.

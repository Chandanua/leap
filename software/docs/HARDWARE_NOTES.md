# Hardware notes for the software (for the hardware teammate)

The firmware expects these pins. If you wire something differently, change `config.h`. Don't edit the main code.

## Pond unit (ESP32 DevKit V1)

| Part | Pin | Note |
| --- | --- | --- |
| LoRa RA-02 | SCK 18, MISO 19, MOSI 23, NSS 5, RST 14, DIO0 2 | **3.3 V only**. Antenna on before power-up |
| I2C bus | SDA 21, SCL 22 | BME280 + DS1307 RTC + LCD share it |
| 2x DS18B20 | GPIO 4 | one 4.7 kΩ pull-up to 3.3 V. Probe found first = "top"; if top/bottom are swapped, swap the probes |
| LDR | GPIO 34 | LDR to 3.3 V, 10 kΩ to GND, middle to GPIO 34 (more light = higher reading) |
| pH board | GPIO 35 | board output must stay **below 3.3 V** |
| Water level | GPIO 33 | analog |
| Flow sensor | GPIO 27 | 5 V signal → divider (10 kΩ + 20 kΩ) to bring it to ~3.3 V. Put it on **pump 1's** pipe |
| Relay 1 / 2 | GPIO 25 / 26 | most relay boards are ON when the pin is LOW (`RELAY_ON` in config) |
| Test button | **GPIO 32** | button between GPIO 32 and GND (no resistor needed) |
| SIMCom A7670C | its TX → GPIO 16, its RX → GPIO 17 | own 5 V **2 A** supply (buck #2), common GND, antenna fitted |

## House unit (ESP32 DevKit V1)

| Part | Pin | Note |
| --- | --- | --- |
| LoRa RA-02 | same as pond | 3.3 V only |
| LCD | SDA 21, SCL 22 | |
| Buzzer | GPIO 25 | |
| ISD1820 PLAYE | GPIO 26 | record the Kannada message first with the REC button |
| LEDs G / Y / R | 32 / 33 / 27 | 220 Ω each |
| Silence button | **GPIO 4** | **not GPIO 14**, because 14 is LoRa RST. Button between GPIO 4 and GND |

## Things that commonly go wrong

- **DS1307 and LCD backpacks run at 5 V** and their I2C pull-ups pull SDA/SCL to 5 V. That usually works, but if I2C
  is flaky, power the LCD backpack from 5 V and remove or bypass the pull-ups on the RTC module.
- **Mini pumps + flow sensor:** a YF-S201 needs about 1 L/min to spin. Test it early with the real pump. If it never
  counts, set `FLOW_SENSOR_FITTED false` and use the "Fake pump failure" button for the demo.
- **GPIO 2** (LoRa DIO0) is also the onboard LED pin. That's fine, it just blinks.
- **Pumps cause resets:** if the ESP32 reboots when a pump starts, give the pumps their own 5 V buck and add a
  capacitor (470–1000 µF) across the pump supply. Always use a common GND.
- **LoRa:** never power an RA-02 without its antenna.

## A7670C (SMS + calls)

- **Power:** it pulls up to 2 A in short bursts when it transmits. Give it its own LM2596 set to 5 V (or whatever the
  board's input label says). Add a big capacitor (1000 µF) near its power pins. If it resets while sending an SMS,
  the power is too weak.
- **Logic level:** the ESP32 is 3.3 V. Most A7670C breakout boards have a level shifter and accept 3.3 V. If your board
  says 1.8 V UART, or the ESP32 sees garbage, add a level shifter.
- **Antenna** must be connected, or there will be no network.
- **SIM:** needs an active plan with SMS. For phone calls on 4G-only networks (Jio), the SIM needs VoLTE.
  If SMS works but calls fail, try an Airtel/Vi SIM.
- **Check it:** with the pond unit running, the dashboard tile **SMS / calls** says *Ready* and shows the signal
  (10+/31 is fine). The USB Serial Monitor prints "Phone module: READY…".

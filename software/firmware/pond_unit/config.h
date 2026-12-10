// config.h  -  POND UNIT settings. Change things HERE, not in the main code.
#pragma once

// ---------------- Radio (must match the house unit) ----------------
#define LORA_FREQ          433E6     // RA-02 = 433 MHz
#define LORA_SYNC_WORD     0x5A      // private "channel": other teams' LoRa is ignored
#define LORA_SF            7         // 7 = fast + short airtime. 9-10 = longer range in the field
#define TEAM_TAG           "FG"      // first field of every packet

// ---------------- Pins (ESP32 DevKit V1) ----------------
#define PIN_LORA_SCK   18
#define PIN_LORA_MISO  19
#define PIN_LORA_MOSI  23
#define PIN_LORA_NSS    5
#define PIN_LORA_RST   14
#define PIN_LORA_DIO0   2
#define PIN_ONEWIRE     4    // both DS18B20 probes (4.7k pull-up to 3.3V)
#define PIN_LDR        34
#define PIN_PH         35
#define PIN_LEVEL      33
#define PIN_FLOW       27    // 5V signal -> use a voltage divider!
#define PIN_RELAY1     25
#define PIN_RELAY2     26
#define PIN_TEST_BTN   32    // button to GND. Press = demo night, hold 3 s = test alarm
#define PIN_GSM_RX     16    // only used if GSM_ENABLED
#define PIN_GSM_TX     17

// Most cheap relay boards switch ON when the pin is LOW.
// If the pumps run "upside down", swap these two lines.
#define RELAY_ON   LOW
#define RELAY_OFF  HIGH

// ---------------- I2C ----------------
#define LCD_ADDR      0x27   // try 0x3F if the LCD stays blank
#define BME_ADDR      0x76   // 0x77 is tried automatically too

// ---------------- Which sensors are fitted ----------------
// Set false if a part is missing -> the code skips it (and never alarms about it).
#define PH_SENSOR_FITTED    true
#define LEVEL_SENSOR_FITTED true
#define FLOW_SENSOR_FITTED  true

// ---------------- Sensor tuning ----------------
#define LDR_INVERT           false  // true if covering the LDR makes light % go UP
#define DARK_LIGHT_PCT       15     // below this % = dark
#define CLOUDY_AVG_LIGHT_PCT 45     // average 6am-6pm light below this = cloudy day
#define LEVEL_LOW_RAW        1200   // water-level ADC (0..4095) below this = LOW water

// pH two-point calibration (README): V7 = volts in pH 7 buffer, V4 = volts in pH 4 buffer
// PH_PER_VOLT = (4 - 7) / (V4 - V7)
#define PH_V_AT_7            2.50f
#define PH_PER_VOLT         -5.70f
#define PH_DROP_ALERT        0.30f  // pH this much below the evening value = "falling"

// Flow sensor (YF-S201 style ~7.5 pulses/s per L/min), on PUMP 1's pipe
#define FLOW_PULSES_PER_LPM  7.5f
#define FLOW_MIN_PULSES      3      // fewer pulses than this in one 2 s cycle = no flow
#define PUMP_SPINUP_MS       6000   // give a pump 6 s to start before judging it

// Offline weather: pressure drop over 3 hours that means "weather turning"
#define PRESSURE_DROP_HPA    2.0f

// ---------------- Default thresholds (changeable from the web app) ----------------
#define DEF_WATER_MAX   32.0f
#define DEF_WATER_MIN   20.0f
#define DEF_PH_MIN       6.5f
#define DEF_PH_MAX       9.0f
#define DEF_AIR_MAX     38.0f

// ---------------- Timing ----------------
#define READ_EVERY_MS       2000   // one full cycle every 2 s
#define HOLD_MINUTES        20     // stay at a level at least this long before stepping DOWN
#define MAX_MANUAL_MIN      120    // manual pump command can last at most 2 h

// ---------------- Demo modes ----------------
// 0 = LIVE (real clock, real sensors)
// 1 = FAST CLOCK (real sensors, clock runs 5 min per 2 s)
// 2 = SCRIPTED NIGHT (hot cloudy night story, same every time: green -> yellow -> red -> green)
#define DEFAULT_MODE        0
#define DEMO_STEP_MIN       5             // fake minutes per 2 s cycle -> 6pm..7am in ~5 min
#define DEMO_START_MINUTE   (18 * 60)     // demo night starts 6:00 pm

// ---------------- SMS + phone calls (SIMCom A7670C with a SIM) ----------------
#define GSM_ENABLED        true
#define FARMER_PHONE       "+91XXXXXXXXXX"   // <-- the farmer's (demo) phone. Alerts go here, commands accepted from here
#define HELPER_PHONE       ""                // optional 2nd number (pond worker). "" = none
#define SMS_ON_PREDICT     true     // SMS when danger is predicted 1 hour ahead
#define SMS_NIGHT_REPORT   true     // 7 am SMS: how the night went
#define GSM_COOLDOWN_MIN   15       // same kind of alert SMS at most once per 15 min
#define CALL_AFTER_SEC     90       // RED and nobody pressed silence / replied -> call after 90 s
#define CALL_AFTER_SEC_DEMO 25      // shorter wait in demo modes
#define CALL_REPEAT_MIN    5        // call again every 5 min while still not acknowledged
#define CALL_MAX           3        // at most 3 calls per alarm
#define CALL_RING_SEC      30       // let it ring 30 s

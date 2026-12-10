// config.h  -  HOUSE UNIT settings. Change things HERE, not in the main code.
#pragma once

// ---------------- Radio (must match the pond unit) ----------------
#define LORA_FREQ       433E6
#define LORA_SYNC_WORD  0x5A
#define LORA_SF         7
#define TEAM_TAG        "FG"

// ---------------- WiFi hotspot (works with NO internet) ----------------
#define AP_SSID_PREFIX  "PondAlarm"     // shown as e.g. PondAlarm-3F2A
#define AP_PASSWORD     "pond1234"      // at least 8 characters
#define CONTROL_PIN     "1234"          // needed to control pumps from the web app
#define MDNS_NAME       "pond"          // also reachable as http://pond.local on laptops

// Optional: ALSO join a WiFi that has internet (phone hotspot). Leave "" to skip.
#define STA_SSID        ""
#define STA_PASSWORD    ""
// Optional push notification through ntfy.sh (free, no account). Needs STA_SSID above.
// Install the "ntfy" app on the farmer's phone and subscribe to this topic name.
#define NTFY_TOPIC      ""              // e.g. "pond-alarm-team-fg-7391" (make it hard to guess)

// ---------------- Pins (ESP32 DevKit V1) ----------------
#define PIN_LORA_SCK   18
#define PIN_LORA_MISO  19
#define PIN_LORA_MOSI  23
#define PIN_LORA_NSS    5
#define PIN_LORA_RST   14
#define PIN_LORA_DIO0   2
#define PIN_BUZZER     25
#define PIN_VOICE      26   // ISD1820 PLAYE: a short HIGH pulse plays the recording
#define PIN_LED_GREEN  32
#define PIN_LED_YELLOW 33
#define PIN_LED_RED    27
#define PIN_SILENCE     4   // button to GND (GPIO 14 is LoRa RST, so the button lives on 4)
#define LCD_ADDR      0x27  // try 0x3F if the LCD stays blank

// ---------------- Alarm behaviour ----------------
#define NO_SIGNAL_MS     30000    // pond silent this long = NO SIGNAL warning
#define VOICE_REPEAT_MS  15000    // replay the Kannada message every 15 s
#define SILENCE_MS      600000    // silence lasts 10 min, then the alarm returns if still bad
#define ESCALATE_MS     300000    // nobody silenced for 5 min -> faster, harsher beeping

// ---------------- Storage (ESP32 flash instead of an SD card) ----------------
#define HISTORY_POINTS   720      // RAM: last 720 points (12 h at 1 per minute)
#define KEEP_NIGHTS      30       // flash: keep the last 30 night files
#define FLUSH_EVERY      10       // write to flash every 10 points (saves flash wear)

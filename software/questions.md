# Questions for the team

Answer any time. Nothing here blocks the demo, and the code has a safe default for each one.

0. **Farmer phone number (needed for SMS/calls).** Put the demo phone number in `firmware/pond_unit/config.h` → `FARMER_PHONE`
   (format `+91XXXXXXXXXX`). Which SIM operator is in the A7670C, and does it have an SMS pack (and VoLTE for calls)?

1. **Kannada text check.** Please have a native speaker read the Kannada lines in `web/index.html`
   (search for `ಸುರಕ್ಷಿತ` and the farmer page) and in the alarm popup. Fix the wording if needed.
2. **Real compile.** I checked both sketches with a strict C++ syntax check and laptop tests. The GSM driver is tested
   against a fake modem: SMS, call, incoming SMS, missed call. The first real ESP32 compile happens on your laptop.
3. **Flow sensor with mini pumps.** Does the YF-S201 actually spin with our mini pumps? If not, set
   `FLOW_SENSOR_FITTED false` in the pond `config.h` and demo the failure with the Control → "Fake pump failure" button.
4. **pH sensor in water.** Is the soil pH sensor giving stable readings in water? If not, set
   `PH_SENSOR_FITTED false`.
5. **WiFi name and password.** The hotspot is `PondAlarm-XXXX`, password `pond1234`, control PIN `1234`.
   Change them in `firmware/house_unit/config.h` if you like.
6. **Demo speed.** The demo night takes about 5 minutes (5 fake minutes per 2 seconds). Want it faster or slower?
   Change `DEMO_STEP_MIN` in the pond `config.h`.
7. **Pond location for the internet forecast.** It's set to Mysuru (12.30, 76.64). Is the demo pond somewhere else?
8. **Product name.** Left blank on purpose. The page title is "Pond oxygen monitor" until you choose a name.

# Bench test

Use the 10 mW test build. Record results here as they are done.
First run on the 3.6.4 base: 2026-12-31, USB power, no radio attached, two boots.

## Before flashing

- [x] Antenna or dummy load on **every** port
- [x] Full flash backup saved and verified with `scripts/backup.sh <port>` (it holds the original firmware, settings and any mesh identity).
      The original was ELRS 3.6.4. Backups can hold WiFi passwords and binding data, so they stay out of git.
      They do not cover the LR1121 or backpack chips' own firmware.
- [x] Test image built with `scripts/build.sh 3 test nomad`

If a 4.x build has run on the module, restore the original backup first: 4.x erases the settings 3.x had saved.

Flash the app only (use the `-bound.bin` from `scripts/copy_binding.py` to keep the binding): `.venv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 --port <port> write_flash 0x10000 firmware/nomad-elrs3-test.bin`

Restore the original (done and verified on 2026-12-31): `.venv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 --port <port> write_flash --flash_mode keep --flash_freq keep --flash_size keep 0 backups/<date>/flash.bin`

## Mesh mode

Power by XT30 with no radio attached. ELRS starts first, then the module restarts into mesh mode after 10 s.
The log is on USB serial at 460800 baud.

- [x] Log shows `Mesh mode, TEST BUILD` (`10 mW TEST BUILD` in older images) (about 14 s after reset)
- [x] LR1121 starts: `LR1121 begin, device type ...: 0`. If not, the module restarts and tries again.
      ELRS's own chip firmware reports type 0xF3. Result: 0xF3, status 0.
- [ ] GPIO26 (amplifier bias) matches the DAC value in the log (`power: asked ...`)
- [ ] Second LR1121 stays quiet. Its chip select is held high, but its antenna switch state is unknown.
- [x] Phone pairs over Bluetooth with the MeshCore Android app (default PIN 123456; change it afterwards)
- [x] A second phone can pair after the first disconnects (one phone at a time)
- [ ] App shows 866.688 MHz, BW 62.5, SF8, CR5 before anything is sent
- [ ] Messages are sent and received (needs a second MeshCore device)
- [ ] Changing frequency in the app keeps the selected power (`power: asked ...` in the log)

## Return to ELRS

- [x] Powering on with the radio attached starts ELRS, and with no radio starts mesh mode; switched both ways, ELRS settings kept
- [ ] Attaching a handset (CRSF on GPIO4) while mesh mode is running returns to ELRS
- [ ] Holding button 1 for 3 s returns to ELRS and it stays there
- [x] Saved ELRS settings survive mesh mode, and the mesh identity survives a restart
- [x] Mesh identity, mesh settings, binding ID and ELRS settings survive an app-only reflash of a `-bound.bin` image.
      2026-12-31: NVS and SPIFFS were byte-identical before and after, over two boots.
- [ ] Mesh contacts survive a reflash (none were saved at the time)

## ELRS mode, on the 10 mW test build

- [x] A 3.x receiver links and stays linked in a 2.4 GHz mode (bench only; packet rate and duration not recorded)

## ELRS mode, on the standard-power build (`scripts/build.sh 3 mesh nomad`)

- [x] Boots, switches to mesh mode with no radio attached, and keeps saved settings after the flash
- [x] Gemini links, FCC915 build (bench only; packet rate, power and duration not recorded)
- [x] X-Band links, FCC915 build (same)
- [x] Failsafe works in all modes the tester flies (bench only; individual modes not listed)
- [ ] 900 MHz-only modes
- [ ] Every power level can be selected, with no dropouts or excess heat

## Before any flight, on the full-power build

- [ ] Regulatory domain matches the receivers. The build uses FCC915; a receiver built for another sub-GHz domain will not link in 900 MHz modes
- [ ] ELRS bench test: binding, all packet rates used, telemetry (failsafe done, see above)
- [ ] ELRS range test against the standard build

## Radio rules (India)

866.688 MHz was chosen because it is inside the 865-867 MHz band; it is not an official MeshCore preset.
Every radio in the group must use the same settings. The app can still select out-of-band frequencies.
Mesh power is limited to 25 mW, based on a secondary source. Power and duty-cycle limits have **not** been confirmed
against the official 2021 rules, G.S.R. 853(E).

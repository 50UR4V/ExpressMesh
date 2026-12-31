# Bench test

Use the 10 mW test build. Record results here as they are done; nothing below has been checked yet.

## Before flashing

- [ ] Antenna or dummy load on **every** port
- [ ] Full flash backup saved and verified (it holds the original firmware, settings and any mesh identity)
- [ ] Test image built with `scripts/build.sh test`

## Mesh mode

Power by XT30 with no radio attached. ELRS starts first, then the module restarts into mesh mode after 10 s.
The log is on USB serial at 460800 baud.

- [ ] Log shows `Mesh mode, 10 mW TEST BUILD`
- [ ] LR1121 starts: `LR1121 begin, device type ...: 0`. If not, the module restarts and tries again.
      ELRS's own chip firmware reports type 0xF3, and RadioLib is untested with it.
- [ ] GPIO26 (amplifier bias) is 0 V except while transmitting (`PA on` / `PA off` in the log)
- [ ] Second LR1121 stays quiet. Its chip select is held high, but its antenna switch state is unknown.
- [ ] Phone pairs over Bluetooth (default PIN 123456; change it afterwards)
- [ ] App shows 866.688 MHz, BW 62.5, SF8, CR5 before anything is sent
- [ ] Messages are sent and received
- [ ] Changing frequency in the app keeps the selected power (`power: asked ...` in the log)

## Return to ELRS

- [ ] Attaching a handset (CRSF on GPIO4) returns to ELRS
- [ ] Holding button 1 for 3 s returns to ELRS and it stays there
- [ ] Mesh identity and contacts survive a reflash

## Before any flight, on the full-power build

- [ ] ELRS bench test: binding, all packet rates used, telemetry, failsafe
- [ ] ELRS range test against the standard build

## Radio rules (India)

866.688 MHz was chosen because it is inside the 865-867 MHz band; it is not an official MeshCore preset.
Every radio in the group must use the same settings. The app can still select out-of-band frequencies.
Power and duty-cycle limits have **not** been confirmed; check the 2021 DoT short-range device rules first.

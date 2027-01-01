# Mesh mode for ExpressLRS TX modules (prototype)

One optional firmware image: normal ELRS when a handset is attached, a MeshCore Bluetooth
companion radio when it is not. Tested on the RadioMaster Nomad (ESP32 + LR1121). Also built for other ESP32 modules with an
LR1121 or SX127x radio, and on ELRS 4.1.0, without hardware tests.

**Status, on ELRS 3.6.4: Bluetooth pairing, mode switching, and 2.4 GHz, Gemini and X-Band ELRS links work on the bench; the rest is untested. See "Before first power-on".**

## Boot flow

1. Every power-on, brownout, crash or watchdog reset starts ELRS.
2. If ELRS hears no handset on the CRSF pin (GPIO4) within 10 s (`MESH_AUTO_MS`), it sets a flag in RTC memory and restarts.
3. `setup()` sees the flag, clears it, and calls `MeshMode::run()`, which never returns.
4. Mesh mode returns to ELRS when it sees CRSF traffic on GPIO4, or when button 1 is held for 3 s.
   After the button, ELRS stays put, so its normal WiFi update page appears at the module's WiFi interval (60 s by default).

Once a handset has been heard, mesh mode cannot start until the next restart.

## Rule 1: no cost to ELRS

- The mode is chosen before any ELRS radio, timer or device starts. The two never run together.
- Nothing is added to `loop()`, the timer callback, or the radio interrupts.
- The only addition while ELRS runs is one timer check, once, on the secondary core.
- Large mesh objects are allocated only in mesh mode. Extra static RAM in ELRS mode: 952 bytes.
- Without `MESH_MODE` the library is excluded and every compiled function matches unmodified 3.6.4.

## Rule 2: memory and reflashing

| Build | Bytes | Slot 1,966,080 |
|---|---|---|
| ELRS LR1121 TX | 1,651,184 | 84.0% |
| ELRS + mesh | 1,846,080 | 93.9% |
| ELRS + mesh, 10 mW test build | 1,854,192 | 94.3% |

- Partition table unchanged, so both ELRS update slots still work and WiFi updates stay possible.
- MeshCore's Bluedroid interface is replaced by one on NimBLE, which ELRS already includes.
- Mesh identity, contacts and channels live in the ELRS 3.x SPIFFS partition, which app updates do not touch.
  ELRS 4.x uses LittleFS there instead: moving between 3.x and 4.x erases saved ELRS settings and mesh data.
  A full chip erase does remove them.
- MeshCore's factory reset is changed to delete only mesh files, not ELRS settings.
- An official ELRS build replaces this image and removes mesh mode until a mesh build is flashed again.
  The saved mesh data stays. Permanent fix: get this target merged upstream.

## Power amplifier

Requested power is rounded down to an ELRS power step. Chip drive and DAC values come from the
module's own hardware layout. The amplifier bias is set with the power and held, as ELRS
does. (The bench-tested Nomad images in the web flasher are older and apply it only while transmitting.)
Modules without a bias pin are set by chip drive alone. If a module's lowest ELRS step is 50 mW or more, the chip is turned
down by the difference, as far as it goes, and an LR1121 also uses its lowest duty cycle. That range is uncalibrated and has
not been measured. The step choice is in `meshmode/PowerStep.h`.
Mesh mode is limited to 14 dBm (25 mW) in `meshmode/library.json`. ELRS mode keeps its standard power levels,
except in the 10 mW test build.

## Bench test build

`Unified_ESP32_LR1121_MESH_TEST_TX_via_UART` caps both ELRS and mesh at the 10 mW step and logs mesh mode on USB serial
(GPIO1/3, 460800 baud). `scripts/build.sh` adds the module's pin layout after the build. SX127x modules use
`Unified_ESP32_900_MESH_TEST_TX_via_UART`.

## Before first power-on

Work through [BENCH-TEST.md](BENCH-TEST.md).

## Known gaps

- Default is 866.688 MHz, BW 62.5, SF8, CR5, inside India's 865-867 MHz band. MeshCore publishes no India preset, so
  every radio in the group must be set to match. The app can still select any other frequency.
- One status LED only: blinking blue = waiting for the app, green = app connected.
- Limited to 200 contacts and 16 channels to fit RAM and the 128 KB storage area.
- About 117 KB of flash is left. Dropping the unused screen drivers from a Nomad-only build would free more.
- Module screens are not used in mesh mode.
- Sources: ExpressLRS 3.6.4 (b61c9e) and 4.1.0 (a9d4a9), MeshCore companion v1.19.0, copied into `meshmode/core/`.

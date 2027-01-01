<p align="center"><img src="docs/assets/banner.png" alt="ExpressMesh: fly on ExpressLRS, message on MeshCore, with one module" width="100%"></p>

<p align="center">
  <img alt="Based on ExpressLRS 3.6.4 or 4.1.0" src="https://img.shields.io/badge/ExpressLRS-3.6.4_|_4.1.0-ff5a1f">
  <img alt="MeshCore companion 1.19.0" src="https://img.shields.io/badge/MeshCore-1.19.0-1d5cf0">
  <img alt="Hardware: RadioMaster Nomad" src="https://img.shields.io/badge/hardware-RadioMaster%20Nomad-15171c">
  <a href="LICENSE"><img alt="Licence: GPL-3.0" src="https://img.shields.io/badge/licence-GPL--3.0-5b606c"></a>
</p>

<p align="center"><a href="https://50ur4v.github.io/ExpressMesh/"><b>Website</b></a> · <a href="https://50ur4v.github.io/ExpressMesh/flash/"><b>Web flasher</b></a> · <a href="#build">Build</a> · <a href="#flash-from-the-browser">Flash</a> · <a href="#use-mesh-mode">Use mesh mode</a> · <a href="docs/ARCHITECTURE.md">Architecture</a> · <a href="#contributing">Contribute</a></p>

# ExpressMesh

**ExpressLRS and MeshCore in one firmware image for the RadioMaster Nomad.**

Attach the Nomad to your radio and it is a normal ExpressLRS transmitter module. Power it on its own and it becomes a
[MeshCore](https://github.com/meshcore-dev/MeshCore) node that you use from your phone over Bluetooth, so a group at an
airfield can message each other without mobile coverage.[^1]

## How it works

<p align="center"><img src="docs/assets/modes.svg" alt="At power-on ExpressLRS starts first. With a radio attached it stays in ExpressLRS. If no radio is heard for 10 seconds, it restarts as a MeshCore node." width="100%"></p>

- **Flying comes first.** ExpressLRS starts at every power-on, including after a crash or brownout.
- **One mode at a time.** The two never run together, and mesh mode does not talk to ELRS receivers.
- **The flight code is left alone.** Nothing is added to the ExpressLRS main loop, timer or radio interrupts.
- **Your setup stays put.** Settings, binding and mesh identity are kept when you switch modes.

To leave mesh mode, power-cycle the module with the radio attached. Attaching a running radio, or holding button 1 for
3 seconds, is also meant to work but has not been tested yet.

## Status

| Feature | State |
|---|---|
| Bluetooth pairing with the MeshCore Android app, one phone at a time | Works |
| 2.4 GHz ELRS link to a 3.x receiver | Works on the bench at 10 mW |
| Switching modes at power-on, with ELRS settings kept | Works |
| Settings, binding and mesh identity kept after a reflash | Works, using `copy_binding.py` |
| Web flasher | Tested against a simulated module, not yet on a real one |
| Sending and receiving mesh messages | Not tested, needs a second MeshCore device |
| Gemini and X-Band ELRS links, FCC915 | Work on the bench with the standard-power build |
| 900 MHz-only ELRS modes | Not tested |
| Failsafe when the radio is switched off | Works on the bench in the modes the tester flies |
| ExpressLRS 4.1.0 builds, and every module other than the Nomad | Compiled, not tested on hardware |
| Full power and range | Not tested |

The full checklist is in [docs/BENCH-TEST.md](docs/BENCH-TEST.md).

## What you need

- A RadioMaster Nomad (ESP32 with two LR1121 radios), the only module tested. Other ESP32 modules have firmware that is
  [not tested on hardware](#other-modules-not-tested-on-hardware).
- Receivers on **ExpressLRS 3.x** for the 3.6.4 build, or **4.x** for the 4.1.0 build. The two series cannot link with each
  other. Everything marked as working above was tested on 3.6.4 only.
- To flash from the browser: Chrome or Edge on a computer, and a USB data cable.
- To build it yourself: macOS or Linux with git, Python 3 and about 5 GB of free space. Builds have only been tested on macOS.
- For mesh mode, the MeshCore phone app.

## Flash from the browser

**Fit an antenna or dummy load to every port first.** Then open the [web flasher](https://50ur4v.github.io/ExpressMesh/flash/) in Chrome or Edge and
connect the module by USB. It saves a full backup, installs a prebuilt image, keeps your binding or sets a new phrase, and
lets you choose the module, ExpressLRS 3.6.4 or 4.1.0, and the 900 MHz region. Everything except the Nomad on 3.6.4 is
marked **not tested on hardware**. It can also restore a backup. Nothing read from the module leaves your computer.

To build and flash from the command line instead, continue below.

## Build

```bash
git clone https://github.com/50UR4V/ExpressMesh.git
cd ExpressMesh
scripts/setup.sh
```

**Set your regulatory domain before building.** The default is `FCC_915`. It applies only to
ELRS 900 MHz modes, including Gemini and X-Band, not to mesh mode. To change it, edit
`src/user_defines.txt` in `ExpressLRS/` (3.6.4) or `ExpressLRS-4/` (4.1.0) and leave exactly one 900 MHz `Regulatory_Domain` line uncommented. It must match your
receivers, or 900 MHz modes will not link.

Then build the 10 mW test image:

```bash
scripts/build.sh 3 test nomad
```

| Command | Output in `firmware/` | Use |
|---|---|---|
| `scripts/build.sh 3 test nomad` | `nomad-elrs3-test.bin` | Limited to 10 mW in both modes. **Start here.** |
| `scripts/build.sh 3 mesh nomad` | `nomad-elrs3-mesh.bin` | Standard ELRS power levels up to 1 W; mesh mode limited to 25 mW |
| `scripts/build.sh 3 standard nomad` | `nomad-elrs3-standard.bin` | ExpressLRS without mesh mode, for comparison |

Use `4` instead of `3` for ExpressLRS 4.1.0.

### Other modules (not tested on hardware)

**Nobody has run these builds on a real module yet.** Use them only if you can recover the module over USB and measure its
output. Build them with the module's [ExpressLRS target name](https://github.com/ExpressLRS/targets/blob/master/targets.json):

```bash
scripts/build.sh 3 test radiomaster.tx_900.bandit
```

| Modules | What they get |
|---|---|
| ESP32 with LR1121 (dual band, 900 MHz) or SX127x (900 MHz) | ExpressMesh or standard ExpressLRS |
| ESP32 with SX128x, or a 2.4 GHz-only LR1121 module | Standard ExpressLRS only. MeshCore networks use frequencies below 1 GHz |
| Modules built into a radio, and STM32, ESP8285, ESP32-C3 and ESP32-S3 modules | Not supported |

- **Mesh power may exceed 25 mW** on modules whose lowest ExpressLRS level is 50 mW or more. Mesh mode turns the radio chip
  down as far as it goes, but the real output is unknown until it is measured. The web flasher shows the level.
- The test build keeps ELRS at the module's lowest level if that is above 10 mW.
- Only button 1 of modules that list a single button leaves mesh mode. On others, power-cycle with the radio attached.

## Flash from the command line

**Fit an antenna or dummy load to every port before you power the module.** Then connect it by USB, and replace `<port>` with its serial port, for example
`/dev/cu.usbserial-0001`. Build first, because that also downloads the flashing tool.

1. **Back up the whole module.** This only reads from it.

   ```bash
   scripts/backup.sh <port>
   ```

   Keep the backup private. It can contain your WiFi password and binding ID.

2. **Keep your binding (optional).** If the module was running ELRS 3.x, copy its binding ID into the new image so your
   receivers do not need rebinding. This writes `firmware/nomad-elrs3-test-bound.bin`.

   ```bash
   scripts/copy_binding.py backups/<date>/flash.bin firmware/nomad-elrs3-test.bin
   ```

3. **Flash the image.** Use the `-bound.bin` file instead if you made one.

   ```bash
   .venv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 --port <port> write_flash 0x10000 firmware/nomad-elrs3-test.bin
   ```

Changing between ELRS 3.x and 4.x erases saved settings and mesh data, because they store them differently. The binding copied above is kept.

To go back to exactly what you had before:

```bash
.venv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py --chip esp32 --port <port> write_flash --flash_mode keep --flash_freq keep --flash_size keep 0 backups/<date>/flash.bin
```

## Use mesh mode

1. Power the module with no radio attached and wait about 15 seconds. The LED blinks blue while it waits for the app.
2. In the MeshCore app, connect to `MeshCore-…` with PIN `123456`. The LED turns green.
3. **Change the PIN in the app, then power-cycle the module.** Until you do, anyone nearby can connect to your node.
4. Set the same radio settings on every device in the group.

| Setting | Default |
|---|---|
| Frequency | 866.688 MHz |
| Bandwidth | 62.5 kHz |
| Spreading factor | 8 |
| Coding rate | 5 |
| Power | 25 mW (14 dBm), which is also the maximum |

These defaults were chosen for India's 865-867 MHz band and are not an official MeshCore preset. Mesh settings are
separate from the ELRS regulatory domain, and the app does not stop you choosing a frequency that is illegal where you are.

## Radio rules

You are responsible for using a frequency, power and duty cycle that are legal in your country. The limits for the
default settings have not been confirmed, including for India.

- **Mesh mode:** the 25 mW limit follows a [secondary source](https://www.autoabode.com/blog/lora-frequency-bands-india-wpc-rules-eta-compliance)
  on India's 2021 rules for 865-868 MHz, which also gives a 1% duty cycle. The official text has not been checked, and
  the firmware does not enforce that duty cycle. The limit is `MAX_LORA_TX_POWER` in `meshmode/library.json`.
- **ELRS mode:** `FCC_915` uses 902-928 MHz, which is outside India's 865-868 MHz licence-free band.

## Project layout

| Path | Contents |
|---|---|
| [`meshmode/`](meshmode) | Mesh mode. `core/` is a copy of MeshCore with small changes |
| [`patches/`](patches) | The changes made to ExpressLRS 3.6.4 and 4.1.0 |
| [`scripts/`](scripts) | Setup, build, backup and binding tools |
| [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) | Design, memory use and known gaps |
| [`docs/BENCH-TEST.md`](docs/BENCH-TEST.md) | Test checklist and results |
| [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) | Editing workflow and pinned versions |
| [`docs/flash/`](docs/flash) | Web flasher and the prebuilt images it installs |
| [`docs/index.html`](docs/index.html) | Project landing page. Artwork is in `docs/assets/` |

`ExpressLRS/`, `ExpressLRS-4/`, `firmware/` and `backups/` are created locally and are not committed.

## Contributing

Test results are the most useful contribution right now, especially mesh messaging between two devices and 900 MHz-only ELRS modes.
Open an issue with your build type, receiver version and what you saw. Never attach a flash backup or a `-bound.bin`
file, because they contain your binding ID and possibly your WiFi password.

Code changes must not slow ExpressLRS down or change its partition table. See
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Licence and credits

ExpressMesh is licensed under [GPL-3.0](LICENSE), following ExpressLRS. It comes with no warranty.

- [ExpressLRS](https://github.com/ExpressLRS/ExpressLRS), GPL-3.0
- [MeshCore](https://github.com/meshcore-dev/MeshCore), [MIT](meshmode/core/LICENSE-MeshCore.txt)
- [esptool-js](https://github.com/espressif/esptool-js), [Apache-2.0](docs/flash/vendor/LICENSE-esptool-js.txt), used by the web flasher
- [Ed25519 by Orson Peters](https://github.com/orlp/ed25519), [zlib](meshmode/core/LICENSE-ed25519.txt)

This is an independent project. It is not affiliated with or endorsed by ExpressLRS, MeshCore or RadioMaster.

[^1]: ExpressMesh is a prototype, bench-tested on one module. Full power and range have not been tested yet, so do your own
    failsafe and ground range checks before flying. Never power the module without an antenna or dummy load on every port.

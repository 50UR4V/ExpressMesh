# ExpressMesh

One firmware image for the RadioMaster Nomad (ESP32 + two LR1121) that is either:

- **a normal ExpressLRS transmitter module** when a radio is attached, or
- **a MeshCore Bluetooth companion** when it is powered on its own, used from the MeshCore phone app.

It is meant for a group coordinating at an airfield. Mesh mode does not talk to ELRS receivers.

> **Prototype. It has never run on a real Nomad.** Do not fly with it until ELRS mode has been bench- and range-tested.
> Never power the module without an antenna or dummy load on every port.

## Build

Needs git, Python 3 and about 2 GB for the toolchain.

```bash
scripts/setup.sh
scripts/build.sh test
```

| Command | Result |
|---|---|
| `scripts/build.sh test` | 10 mW cap in both modes, mesh log on USB serial. **Use this first.** |
| `scripts/build.sh mesh` | Full-power ELRS + mesh |
| `scripts/build.sh standard` | Plain ELRS, no mesh code, for comparison |

Images are written to `firmware/`, which is not committed.

## Layout

| Path | Contents |
|---|---|
| `meshmode/` | Mesh mode code. `core/` is vendored MeshCore |
| `patches/elrs-hooks.patch` | The small changes to ExpressLRS itself |
| `scripts/` | Setup and build |
| `docs/ARCHITECTURE.md` | How it works, sizes, known gaps |
| `docs/BENCH-TEST.md` | First power-on checklist |
| `docs/DEVELOPMENT.md` | Editing workflow, pinned versions, status |
| `ExpressLRS/` | Created by `setup.sh`, not committed |

## Licence

GPL-3.0, following ExpressLRS. MeshCore is MIT (`meshmode/core/LICENSE-MeshCore.txt`).

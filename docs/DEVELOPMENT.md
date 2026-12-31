# Development

## Editing

- `ExpressLRS/src/lib/MESHMODE` is a link to `meshmode/`, so edit `meshmode/` and rebuild.
- After changing ExpressLRS files, refresh the patch:

  ```bash
  git -C ExpressLRS diff -- . ':!src/lib/MESHMODE' > patches/elrs-hooks.patch
  ```

- Do not commit a binding phrase or WiFi password from `ExpressLRS/src/user_defines.txt`; it is part of that diff.
- `setup.sh` leaves an existing `ExpressLRS/` alone. To pick up a new patch, move that folder away and run it again.

## Pinned versions

| Part | Version |
|---|---|
| ExpressLRS | `4d7e86cbf0b5f872937e81d8bad69171263b1b16` |
| MeshCore | `0ec908371c9e3e6c9244edff323990cfcf794a88` (companion v1.19.0) |
| RadioLib | 7.8.1 |
| PlatformIO | 6.2.0 |

U8g2 2.36.12 and Arduino_GFX 1.6.0 are pinned by GitHub commit because the PlatformIO registry dropped them.

## Local changes to vendored MeshCore

- `core/Mesh.h` is renamed `core/MeshCoreMesh.h`. On macOS it clashed with the ESP32 SDK's `mesh.h`.
- Bluedroid is replaced by NimBLE, and factory reset deletes only mesh files.

## Rules for changes

1. No cost to ELRS: nothing in `loop()`, the timer callback or the radio interrupts.
2. Stay inside the 1,966,080-byte app slot, and leave the partition table alone.

## Status

| Check | State |
|---|---|
| Standard, mesh and test targets build (macOS) | Done |
| Standard firmware code identical with and without the patch | Done |
| ELRS hot-path functions identical in the mesh build | Done |
| Mode switch, crash fallback, identity kept (QEMU, radio stubbed) | Done on the original patch, not repeated since |
| Real hardware | Not started, see `BENCH-TEST.md` |

## References

- Nomad pin map: `TX/Radiomaster Nomad.json` in https://github.com/ExpressLRS/targets
- Meshtastic Nomad port: https://github.com/meshtastic/firmware, branch `nomad-gemini`, PR 5318

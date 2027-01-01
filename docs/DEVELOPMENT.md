# Development

## Editing

- `ExpressLRS/src/lib/MESHMODE` is a link to `meshmode/`, so edit `meshmode/` and rebuild.
- After changing ExpressLRS files, refresh the patch:

  ```bash
  git -C ExpressLRS diff -- . ':!src/lib/MESHMODE' > patches/elrs-hooks.patch
  ```

- Do not commit a binding phrase or WiFi password from `ExpressLRS/src/user_defines.txt`; it is part of that diff.
- `setup.sh` leaves an existing `ExpressLRS/` alone. To pick up a new patch, move that folder away and run it again.

## Adding a module

Only LR1121 modules on ESP32 with 4 MB of flash and the standard antenna switch wiring (no `radio_rfsw_ctrl` in their
ExpressLRS layout) fit the current code. Add the board to `scripts/build.sh` with its ExpressLRS target name. All boards share
one compiled image; only the layout after the app differs. In the web flasher, mark a board as not tested on
hardware until it has passed [BENCH-TEST.md](BENCH-TEST.md), by setting `untested` in `docs/flash/flash.js`.

## Updating the web flasher

`docs/flash/` is served as it is, with no build step. To publish new images, commit the source first, build all three
targets (for BAYCKRC, name all three boards in each build command), then run:

```bash
scripts/publish_images.py nomad|bayckrc <source commit>
```

It removes your home folder path from the images, stops if they hold a binding ID or WiFi details, and updates the
checksums. Also update the source links in the footer of `docs/flash/index.html`. `vendor/` holds esptool-js 0.8.1
(`bundle.js` and `lib/md5.js`), unmodified.

## Pinned versions

| Part | Version |
|---|---|
| ExpressLRS | 3.6.4, `b61c9e24305b2f80046a5e0b3c4edf56c4f059a3` |
| MeshCore | `0ec908371c9e3e6c9244edff323990cfcf794a88` (companion v1.19.0) |
| RadioLib | 7.8.1 |
| PlatformIO | 6.2.0 |

U8g2 2.34.4 and Arduino_GFX 1.2.8 are pinned by GitHub commit because the PlatformIO registry dropped them.
NimBLE is 1.4.1, the version ELRS 3.6.4 uses; its callback signatures differ from 2.x.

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
| Standard firmware code identical with and without the patch | Done on 3.6.4, all functions |
| ELRS hot-path functions identical in the mesh build | Done on 3.6.4 (`setup()` differs, as intended) |
| Mode switch, crash fallback, identity kept (QEMU, radio stubbed) | Done on the original 4.x patch, not repeated since |
| Real hardware | Boots into mesh mode and the radio chip starts; the rest is open, see `BENCH-TEST.md` |

## References

- Nomad pin map: `TX/Radiomaster Nomad.json` in https://github.com/ExpressLRS/targets
- Meshtastic Nomad port: https://github.com/meshtastic/firmware, branch `nomad-gemini`, PR 5318

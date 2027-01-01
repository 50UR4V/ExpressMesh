# Development

## Editing

- `src/lib/MESHMODE` in both `ExpressLRS/` and `ExpressLRS-4/` is a link to `meshmode/`, so edit `meshmode/` and rebuild.
- After changing ExpressLRS files, refresh the patch for that version:

  ```bash
  git -C ExpressLRS diff -- . ':!src/lib/MESHMODE' > patches/elrs-3.6.4.patch
  git -C ExpressLRS-4 diff -- . ':!src/lib/MESHMODE' > patches/elrs-4.1.0.patch
  ```

- Do not commit a binding phrase or WiFi password from `ExpressLRS/src/user_defines.txt`; it is part of that diff.
- `setup.sh` leaves an existing `ExpressLRS/` alone. To pick up a new patch, move that folder away and run it again.

## Modules

Modules with the same radio chip share one compiled image; only the names and pin layout after the app differ. Mesh mode
supports LR1121 and SX127x radios on a classic ESP32 with 4 MB of flash. `scripts/publish_images.py` picks the modules from
ExpressLRS's own target list. Everything is marked as not tested on hardware until it has passed
[BENCH-TEST.md](BENCH-TEST.md); then add it to the `tested` rule in `docs/flash/flash.js`.

## Updating the web flasher

`docs/flash/` is served as it is, with no build step. To publish new images, commit the source first, then run:

```bash
scripts/build.sh 3 all
scripts/build.sh 4 all
scripts/publish_images.py <source commit>
```

It removes your home folder path from the images, stops if they hold a binding ID or WiFi details, and updates the
checksums. Also update the source links in the footer of `docs/flash/index.html`. `vendor/` holds esptool-js 0.8.1
(`bundle.js` and `lib/md5.js`), unmodified.

## Pinned versions

| Part | Version |
|---|---|
| ExpressLRS | 3.6.4, `b61c9e24305b2f80046a5e0b3c4edf56c4f059a3` |
| ExpressLRS | 4.1.0, `a9d4a9cb5b5687c4c9d7e9e7fbdf44ad93651da6` |
| ExpressLRS targets | `04f001af256bb138afd1d28d42dcf92cb1f7d709` |
| MeshCore | `0ec908371c9e3e6c9244edff323990cfcf794a88` (companion v1.19.0) |
| RadioLib | 7.8.1 |
| PlatformIO | 6.2.0 |

U8g2 2.34.4 and Arduino_GFX 1.2.8 are pinned by GitHub commit because the PlatformIO registry dropped them.
NimBLE is the version each ELRS release uses: 1.4.1 on 3.6.4, 2.3.6 on 4.1.0. Their callbacks differ, so the build sets
`MESH_ELRS`. ELRS 4.x also uses LittleFS, which `meshmode/MeshFS.h` maps to the SPIFFS name MeshCore uses.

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

#!/usr/bin/env python3
"""Prepare built images and the module list for the web flasher in docs/flash/firmware/.

Usage: scripts/publish_images.py <commit the images were built from>
First run `scripts/build.sh 3 all` and `scripts/build.sh 4 all`.

The compiler stores full source paths, which include your user name, in the images. This overwrites that part of each
path with a neutral one of the same length and recalculates the image checksum and hash. No code changes.
It stops if an image contains a binding ID or WiFi details.

Modules with the same radio chip run the same code, so each image is published once. modules.json holds the names and
pin layout of each module, which the flasher adds. The bench-tested Nomad images (nomad-*.bin) are left as they are.
"""
import hashlib
import json
import pathlib
import shutil
import struct
import sys

from copy_binding import options, trailer

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "docs/flash/firmware"
HARDWARE = ROOT / "ExpressLRS/src/hardware"
VERSIONS = {"3.6.4": "ExpressLRS", "4.1.0": "ExpressLRS-4"}
RADIOS = {"LR1121": "lr1121", "900": "sx127x", "2400": "sx128x"}
KINDS = {"test": "_MESH_TEST", "mesh": "_MESH", "standard": ""}
LEVELS = (10, 25, 50, 100, 250, 500, 1000, 2000)  # mW
PRIVATE = {"uid", "wifi-ssid", "wifi-password"}
NOT_MODULES = {"radiomaster.tx_dual.ax12", "diy.tx_2400.ble"}  # a complete radio, and a joystick without a radio link
SLOT = 1966080


def clean(data):
    home = str(pathlib.Path.home()).encode()
    data = bytearray(data.replace(home, b"/build".ljust(len(home), b"_")))
    if pathlib.Path.home().name.encode() in data:
        sys.exit("Your user name is still in the image")
    pos, check = 24, 0xEF
    for _ in range(data[1]):
        size = struct.unpack("<I", data[pos + 4:pos + 8])[0]
        for byte in data[pos + 8:pos + 8 + size]:
            check ^= byte
        pos += 8 + size
    pos = (pos + 16) & ~15
    data[pos - 1] = check
    if data[23]:
        data[pos:pos + 32] = hashlib.sha256(data[:pos]).digest()
    return bytes(data)


def images():
    for version, folder in VERSIONS.items():
        for radio, name in RADIOS.items():
            for kind, part in KINDS.items():
                if radio == "2400" and part:
                    continue  # MeshCore needs a radio below 1 GHz
                path = ROOT / folder / f"src/.pio/build/Unified_ESP32_{radio}{part}_TX_via_UART/firmware.bin"
                data = path.read_bytes()
                found = PRIVATE & set(options(data, trailer(data, 0)))
                if found:
                    sys.exit(f"{path} contains private options: {', '.join(sorted(found))}")
                yield f"elrs-{version}-{name}-{kind}.bin", clean(data)


def modules():
    """ESP32 modules that plug into a radio and can be flashed by USB. Built-in ones share the USB pins (serial_rx 3)."""
    for brand, groups in json.loads((HARDWARE / "targets.json").read_text()).items():
        for group, entries in groups.items() if isinstance(groups, dict) else ():
            for key, config in entries.items() if group.startswith("tx_") else ():
                target = f"{brand}.{group}.{key}"
                radio = config["firmware"].removeprefix("Unified_ESP32_").removesuffix("_TX")
                if radio not in RADIOS or "uart" not in config["upload_methods"] or target in NOT_MODULES:
                    continue
                layout = json.loads((HARDWARE / "TX" / config["layout_file"]).read_text()) | config.get("overlay", {})
                if layout["serial_rx"] == 3:
                    continue
                yield {"id": target, "product": config["product_name"], "lua": config["lua_name"], "radio": RADIOS[radio],
                       "mesh": radio != "2400" and layout.get("power_values") is not None,
                       "lowest": LEVELS[layout.get("power_min", 0)], "layout": json.dumps(layout),
                       **({"logo": config["logo_file"]} if "logo_file" in config else {})}


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    path = OUT / "manifest.json"
    manifest = {name: entry for name, entry in json.loads(path.read_text()).items() if name.startswith("nomad-")}
    files = dict(images())
    found = sorted(modules(), key=lambda m: m["product"].lower())
    if len({m["product"] for m in found}) != len(found):
        sys.exit("Two modules share a product name")
    files["modules.json"] = (json.dumps(found, indent=1) + "\n").encode()
    files |= {m["logo"]: (HARDWARE / "logo" / m["logo"]).read_bytes() for m in found if "logo" in m}
    for module in found:
        if len(module["layout"]) >= 2048 or len(module["product"]) >= 128 or len(module["lua"]) > 16:
            sys.exit(f"{module['id']}: the names or layout are too long")
        largest = max(len(data) for name, data in files.items() if f"-{module['radio']}-" in name)
        if largest + len(files.get(module.get("logo"), b"")) > SLOT:
            sys.exit(f"{module['id']}: the image does not fit")
    for name, data in files.items():
        (OUT / name).write_bytes(data)
        manifest[name] = {"size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "source": sys.argv[1]}
        print(name, len(data))
    shutil.copyfile(ROOT / "ExpressLRS/src/.pio/build/Unified_ESP32_LR1121_MESH_TX_via_UART/boot_app0.bin", OUT / "boot_app0.bin")
    path.write_text(json.dumps(manifest, indent=2) + "\n")
    print(len(found), "modules,", sum(m["mesh"] for m in found), "with mesh mode")


if __name__ == "__main__":
    main()

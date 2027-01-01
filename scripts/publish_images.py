#!/usr/bin/env python3
"""Prepare built images for the web flasher in docs/flash/firmware/.

Usage: scripts/publish_images.py nomad|bayckrc <commit the images were built from>

The compiler stores full source paths, which include your user name, in the images. This overwrites that part of each
path with a neutral one of the same length and recalculates the image checksum and hash. No code changes.
It stops if an image contains a binding ID or WiFi details.

BAYCKRC modules run the same code, so it is published once, with a small file per module holding its names and layout.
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
NOMAD = ("nomad-mesh-10mW-test.bin", "nomad-mesh.bin", "nomad-standard.bin")
BAYCKRC = ("bayck-nano", "bayck-nano-gemini", "bayck-micro-gemini")
PRIVATE = {"uid", "wifi-ssid", "wifi-password"}
NAMES_LEN = 144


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


def load(name):
    """The cleaned image, and where its names and layout start."""
    data = (ROOT / "firmware" / name).read_bytes()
    at = trailer(data, 0)
    found = PRIVATE & set(options(data, at))
    if found:
        sys.exit(f"{name} contains private options: {', '.join(sorted(found))}")
    return clean(data), at - NAMES_LEN


def main():
    if len(sys.argv) != 3 or sys.argv[1] not in ("nomad", "bayckrc"):
        sys.exit(__doc__)
    files = {}
    if sys.argv[1] == "nomad":
        files = {name: load(name)[0] for name in NOMAD}
    else:
        for kind in ("mesh-test", "mesh", "standard"):
            images = {board: load(f"{board}-{kind}.bin") for board in BAYCKRC}
            if len({data[:at] for data, at in images.values()}) != 1:
                sys.exit(f"The {kind} images do not share the same code. Build them in one scripts/build.sh command.")
            files[f"bayck-{kind}.bin"] = images[BAYCKRC[0]][0]
            if kind == "mesh":
                files.update({f"layout-{board}.bin": data[at:] for board, (data, at) in images.items()})
    OUT.mkdir(parents=True, exist_ok=True)
    path = OUT / "manifest.json"
    manifest = json.loads(path.read_text()) if path.exists() else {}
    for name, data in files.items():
        (OUT / name).write_bytes(data)
        manifest[name] = {"size": len(data), "sha256": hashlib.sha256(data).hexdigest(), "source": sys.argv[2]}
        print(name, len(data))
    build = ROOT / "ExpressLRS/src/.pio/build/Unified_ESP32_LR1121_MESH_TX_via_UART"
    shutil.copyfile(build / "boot_app0.bin", OUT / "boot_app0.bin")
    path.write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()

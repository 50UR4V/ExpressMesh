#!/usr/bin/env python3
"""Prepare the built images for the web flasher in docs/flash/firmware/.

Usage: scripts/publish_images.py <commit the images were built from>

The compiler stores full source paths, which include your user name, in the images. This overwrites that part of each
path with a neutral one of the same length and recalculates the image checksum and hash. No code changes.
It stops if an image contains a binding ID or WiFi details.
"""
import hashlib
import json
import pathlib
import shutil
import struct
import sys

from copy_binding import options, trailer

IMAGES = ("nomad-mesh-10mW-test.bin", "nomad-mesh.bin", "nomad-standard.bin")
PRIVATE = {"uid", "wifi-ssid", "wifi-password"}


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


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    root = pathlib.Path(__file__).resolve().parent.parent
    out = root / "docs/flash/firmware"
    out.mkdir(parents=True, exist_ok=True)
    manifest = {"source": sys.argv[1], "images": {}}
    for name in IMAGES:
        data = (root / "firmware" / name).read_bytes()
        found = PRIVATE & set(options(data, trailer(data, 0)))
        if found:
            sys.exit(f"{name} contains private options: {', '.join(sorted(found))}")
        data = clean(data)
        (out / name).write_bytes(data)
        manifest["images"][name] = {"size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
        print(name, len(data))
    build = root / "ExpressLRS/src/.pio/build/Unified_ESP32_LR1121_MESH_TX_via_UART"
    shutil.copyfile(build / "boot_app0.bin", out / "boot_app0.bin")
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")


if __name__ == "__main__":
    main()

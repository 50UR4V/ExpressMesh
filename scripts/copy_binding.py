#!/usr/bin/env python3
"""Copy the binding ID and other build options from a flash backup into a built image.

Usage: scripts/copy_binding.py backups/<date>/flash.bin firmware/nomad-mesh-10mW-test.bin

The result holds your binding ID, so it is written next to the image as *-bound.bin and never committed.
Values are not printed. The regulatory domain is not copied: the image keeps the one it was built with.
"""
import json
import random
import re
import struct
import sys

APP0 = 0x10000
SLOT = 1966080
SPIFFS = (0x3D0000, 0x3F0000)
OPT_AT, OPT_LEN = 128 + 16, 512  # after the product and device names


def trailer(data, start):
    """Offset of the ELRS options block that follows the ESP32 app image."""
    if data[start] != 0xE9:
        sys.exit("No ESP32 app image found")
    pos = start + 24
    for _ in range(data[start + 1]):
        pos += 8 + struct.unpack("<I", data[pos + 4:pos + 8])[0]
    pos = start + ((pos - start + 16) & ~15)
    return pos + (32 if data[start + 23] else 0) + OPT_AT


def options(data, at):
    return json.loads(data[at:at + OPT_LEN].split(b"\0")[0])


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    backup = open(sys.argv[1], "rb").read()
    image = bytearray(open(sys.argv[2], "rb").read())
    old = options(backup, trailer(backup, APP0))
    # Settings saved from the module's web page win, under the same rule ELRS uses
    for text in re.findall(rb'\{"[^{}]{10,500}\}', backup[slice(*SPIFFS)]):
        try:
            saved = json.loads(text)
        except ValueError:
            continue
        if saved.get("flash-discriminator") == old["flash-discriminator"]:
            old.update(saved)
    if "uid" not in old:
        sys.exit("The backup's firmware has no binding ID")
    at = trailer(image, 0)
    new = options(image, at)
    if old.pop("domain", new.get("domain")) != new.get("domain"):
        print("Note: the backup used a different regulatory domain; keeping the one built into the image")
    new.update(old)
    # A fresh discriminator, so settings saved by another build are not mistaken for this one's
    new["flash-discriminator"] = random.randint(1, 2**32 - 1)
    text = json.dumps(new).encode()
    if len(text) >= OPT_LEN or len(image) > SLOT:
        sys.exit("Options or image too large")
    image[at:at + OPT_LEN] = text.ljust(OPT_LEN, b"\0")
    out = sys.argv[2].removesuffix(".bin") + "-bound.bin"
    with open(out, "wb") as f:
        f.write(image)
    print("Wrote", out, "with options:", ", ".join(sorted(new)))


if __name__ == "__main__":
    main()

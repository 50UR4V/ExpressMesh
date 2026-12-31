#!/usr/bin/env bash
# Read-only: save and verify the module's entire ESP32 flash. Never writes to the module.
# Usage: scripts/backup.sh /dev/cu.usbserial-XXXX   (BAUD=115200 if the link is unreliable)
set -euo pipefail
port="${1:?usage: scripts/backup.sh <serial port>}"
cd "$(dirname "$0")/.."
umask 077
py="$PWD/.venv/bin/python"
tool="${ESPTOOL:-$HOME/.platformio/packages/tool-esptoolpy/esptool.py}"
dir="backups/$(date +%Y%m%d-%H%M%S)"
mkdir -p "$dir"
# no_reset keeps the chip in its bootloader, so the old firmware cannot alter flash between steps.
esp() { "$py" "$tool" --chip esp32 --port "$port" --baud "${BAUD:-460800}" --after no_reset "$@"; }

esp flash_id | tee "$dir/chip.txt"
size=$(sed -n 's/^Detected flash size: \([0-9]*\)MB.*/\1/p' "$dir/chip.txt")
[ -n "$size" ] || { echo "Could not detect flash size; no backup made" >&2; exit 1; }
bytes=$((size * 1024 * 1024))
esp read_flash 0 "$bytes" "$dir/flash.partial"
[ "$(wc -c < "$dir/flash.partial")" -eq "$bytes" ] || { echo "Backup is the wrong size" >&2; exit 1; }
esp verify_flash --flash_mode keep --flash_freq keep --flash_size keep 0 "$dir/flash.partial"
mv "$dir/flash.partial" "$dir/flash.bin"
(cd "$dir" && shasum -a 256 flash.bin | tee SHA256SUMS)
echo "Verified backup: $dir/flash.bin"

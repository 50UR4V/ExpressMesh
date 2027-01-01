#!/usr/bin/env bash
# Usage: scripts/build.sh 3|4 test|mesh|standard <module>   ExpressLRS 3.6.4 or 4.1.0. Module: nomad, or an ExpressLRS target such as radiomaster.tx_900.bandit
#        scripts/build.sh 3|4 all                           Every image the web flasher offers, without a module's pin layout
# Output: firmware/<module>-elrs<version>-<kind>.bin. Run one build at a time per ExpressLRS version: they share generated files.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
usage() { sed -n 2,4p "$0"; exit 2; }
case "${1:-}" in 3) elrs=ExpressLRS ;; 4) elrs=ExpressLRS-4 ;; *) usage ;; esac
env_name() { # radio, kind
  case "$2" in
    test) echo "Unified_ESP32_$1_MESH_TEST_TX_via_UART" ;;
    mesh) echo "Unified_ESP32_$1_MESH_TX_via_UART" ;;
    standard) echo "Unified_ESP32_$1_TX_via_UART" ;;
    *) return 1 ;;
  esac
}
envs=()
if [ "${2:-}" = all ]; then
  for radio in LR1121 900; do for kind in test mesh standard; do envs+=(-e "$(env_name $radio $kind)"); done; done
  envs+=(-e "$(env_name 2400 standard)")
else
  [ $# -eq 3 ] || usage
  target=$3; [ "$3" != nomad ] || target=radiomaster.tx_dual.nomad
  firmware=$(python3 -c 'import json, sys
m = json.load(open(sys.argv[1]))
for key in sys.argv[2].split("."): m = m.get(key, {})
print(m.get("firmware", ""))' "$elrs/src/hardware/targets.json" "$target")
  radio=${firmware#Unified_ESP32_}; radio=${radio%_TX}
  case "$radio" in
    LR1121|900) ;;
    2400) [ "$2" = standard ] || { echo "2.4 GHz modules cannot run mesh mode. Use: standard" >&2; exit 2; } ;;
    *) echo "$target is not an ESP32 transmitter module" >&2; exit 2 ;;
  esac
  env=$(env_name "$radio" "$2") || usage
  envs=(-e "$env")
fi

lock=$elrs/.build-lock
mkdir "$lock" 2>/dev/null || { echo "Another build is running. If not, remove $lock" >&2; exit 1; }
trap 'rmdir "$lock"' EXIT
# The names and layout are added at link time, so always relink
for e in "${envs[@]}"; do [ "$e" = -e ] || rm -f "$elrs/src/.pio/build/$e/firmware.bin"; done
(cd "$elrs/src" && "$root/.venv/bin/pio" run ${JOBS:+-j "$JOBS"} "${envs[@]}" </dev/null)
[ "${2:-}" != all ] || exit 0
mkdir -p firmware
out=firmware/$3-elrs$1-$2.bin
cp "$elrs/src/.pio/build/$env/firmware.bin" "$out.partial"
options=$(.venv/bin/python -B -c 'import sys; sys.path.insert(0, "scripts"); import json; from copy_binding import options, trailer
data = open(sys.argv[1], "rb").read(); print(json.dumps(options(data, trailer(data, 0))))' "$out.partial")
(cd "$elrs/src" && "$root/.venv/bin/python" -B python/UnifiedConfiguration.py --target "$target" --options "$options" "$root/$out.partial")
mv "$out.partial" "$out"
ls -l "$out"

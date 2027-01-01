#!/usr/bin/env bash
# Usage: scripts/build.sh test|mesh|standard [board...]   Boards: nomad (default), bayck-nano, bayck-nano-gemini, bayck-micro-gemini
# Output: firmware/<board>-<name>.bin. The code is compiled once; only the pin and power layout differs between boards.
# Run one build at a time: ExpressLRS writes generated files into its source folder, and parallel builds corrupt them.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
usage() { sed -n 2p "$0"; exit 2; }
case "${1:-}" in
  test)     env=Unified_ESP32_LR1121_MESH_TEST_TX_via_UART; name=mesh-test ;;
  mesh)     env=Unified_ESP32_LR1121_MESH_TX_via_UART;      name=mesh ;;
  standard) env=Unified_ESP32_LR1121_NOMAD_TX_via_UART;     name=standard ;;
  *) usage ;;
esac
shift
[ $# -gt 0 ] || set -- nomad
target() {
  case "$1" in
    nomad)              echo radiomaster.tx_dual.nomad ;;
    bayck-nano)         echo bayckrc.tx_dual.nano ;;
    bayck-nano-gemini)  echo bayckrc.tx_dual.nano_gemini ;;
    bayck-micro-gemini) echo bayckrc.tx_dual.micro_gemini ;;
    *) return 1 ;;
  esac
}
for board in "$@"; do target "$board" >/dev/null || usage; done

lock=ExpressLRS/.build-lock
mkdir "$lock" 2>/dev/null || { echo "Another build is running. If not, remove $lock" >&2; exit 1; }
trap 'rmdir "$lock"' EXIT
built=ExpressLRS/src/.pio/build/$env/firmware.bin
rm -f "$built" # the layout is appended at link time, so always relink
(cd ExpressLRS/src && "$root/.venv/bin/pio" run ${JOBS:+-j "$JOBS"} -e "$env" </dev/null)
mkdir -p firmware
options=$(.venv/bin/python -B -c 'import json, sys; sys.path.insert(0, "scripts"); from copy_binding import options, trailer
data = open(sys.argv[1], "rb").read(); print(json.dumps(options(data, trailer(data, 0))))' "$built")
for board in "$@"; do
  out=firmware/$board-$name.bin
  [ "$board-$name" != nomad-mesh-test ] || out=firmware/nomad-mesh-10mW-test.bin
  cp "$built" "$out.partial"
  if [ "$board" != nomad ]; then # replace the Nomad names and layout after the app, keeping the build options
    (cd ExpressLRS/src && "$root/.venv/bin/python" -B python/UnifiedConfiguration.py \
      --target "$(target "$board")" --options "$options" "$root/$out.partial")
  fi
  mv "$out.partial" "$out"
  ls -l "$out"
done

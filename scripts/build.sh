#!/usr/bin/env bash
# Usage: scripts/build.sh test|mesh|standard     Output: firmware/nomad-<name>.bin (Nomad pin layout embedded)
set -euo pipefail
cd "$(dirname "$0")/.."
case "${1:-}" in
  test)     env=Unified_ESP32_LR1121_MESH_TEST_TX_via_UART; out=nomad-mesh-10mW-test.bin ;;
  mesh)     env=Unified_ESP32_LR1121_MESH_TX_via_UART;      out=nomad-mesh.bin ;;
  standard) env=Unified_ESP32_LR1121_TX_via_UART;           out=nomad-standard.bin ;;
  *) sed -n 2p "$0"; exit 2 ;;
esac
root=$PWD
# Without a layout the module only starts its WiFi setup page
export ELRS_UNIFIED_CONFIG=radiomaster.tx_dual.nomad
rm -f "ExpressLRS/src/.pio/build/$env/firmware.bin" # the layout is appended at link time, so always relink
(cd ExpressLRS/src && "$root/.venv/bin/pio" run ${JOBS:+-j "$JOBS"} -e "$env" </dev/null)
mkdir -p firmware
cp "ExpressLRS/src/.pio/build/$env/firmware.bin" "firmware/$out"
ls -l "firmware/$out"

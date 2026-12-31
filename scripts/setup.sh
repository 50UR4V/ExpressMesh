#!/usr/bin/env bash
# Fetch ExpressLRS at the pinned commit, add the mesh hooks, link meshmode/ in, and install the build tools.
set -euo pipefail
cd "$(dirname "$0")/.."
ELRS_COMMIT=4d7e86cbf0b5f872937e81d8bad69171263b1b16

if [ ! -d ExpressLRS ]; then
  git init -q ExpressLRS
  git -C ExpressLRS remote add origin https://github.com/ExpressLRS/ExpressLRS.git
  git -C ExpressLRS fetch -q --depth 1 origin "$ELRS_COMMIT"
  git -C ExpressLRS checkout -q -b mesh-mode "$ELRS_COMMIT"
  git -C ExpressLRS apply ../patches/elrs-hooks.patch
fi
[ -e ExpressLRS/src/lib/MESHMODE ] || ln -s ../../../meshmode ExpressLRS/src/lib/MESHMODE

[ -d .venv ] || "${PYTHON:-python3}" -m venv .venv
# The extra packages are needed by PlatformIO's bundled esptool
.venv/bin/pip install -q platformio==6.2.0 intelhex bitstring cryptography ecdsa reedsolo PyYAML
echo "Ready. Next: scripts/build.sh test"

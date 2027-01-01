#!/usr/bin/env bash
# Fetch both ExpressLRS versions at pinned commits, add the mesh hooks, link meshmode/ in, and install the build tools.
set -euo pipefail
cd "$(dirname "$0")/.."
TARGETS_COMMIT=04f001af256bb138afd1d28d42dcf92cb1f7d709 # module pin layouts

fetch() { # folder, repository, commit
  git init -q "$1"
  git -C "$1" remote add origin "$2"
  git -C "$1" fetch -q --depth 1 origin "$3"
  git -C "$1" checkout -q -b mesh-mode "$3"
}
elrs() { # folder, release, commit
  if [ ! -d "$1" ]; then
    fetch "$1" https://github.com/ExpressLRS/ExpressLRS.git "$3"
    git -C "$1" apply "../patches/elrs-$2.patch"
  fi
  [ -d "$1/src/hardware" ] || fetch "$1/src/hardware" https://github.com/ExpressLRS/targets.git "$TARGETS_COMMIT"
  [ -e "$1/src/lib/MESHMODE" ] || ln -s ../../../meshmode "$1/src/lib/MESHMODE"
}
elrs ExpressLRS 3.6.4 b61c9e24305b2f80046a5e0b3c4edf56c4f059a3
elrs ExpressLRS-4 4.1.0 a9d4a9cb5b5687c4c9d7e9e7fbdf44ad93651da6

[ -d .venv ] || "${PYTHON:-python3}" -m venv .venv
# The extra packages are needed by PlatformIO's bundled esptool
.venv/bin/pip install -q platformio==6.2.0 intelhex bitstring cryptography ecdsa reedsolo PyYAML
echo "Ready. Next: scripts/build.sh 3 test nomad"

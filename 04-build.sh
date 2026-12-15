#!/usr/bin/env bash
set -uo pipefail
cd "${1:-$PWD}"
[ -f build.sh ] || { echo "[x] no build.sh - run your normal cmake command"; exit 1; }
bash build.sh 2>&1 | tee .arctic-internal-backup/build.log
echo "[i] log: .arctic-internal-backup/build.log"
#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $(uname -sm) != "Linux x86_64" ]]; then
    echo 'This build uses Linux x86-64 native libraries.' >&2
    exit 1
fi
rm -f .work/linux/prebuilt.json
python3 -B Linux/native.py
cmake -S Linux -B .work/linux/build -DCMAKE_BUILD_TYPE=Release
cmake --build .work/linux/build --parallel "${MOCD_JOBS:-2}" --target "${1:-all}"

#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
if [[ $(uname -sm) != "Linux x86_64" ]]; then
    echo 'MOCD requires Linux x86-64. For Windows use the .cmd launchers.' >&2
    exit 1
fi
export PYTHONUTF8=1 PYTHONDONTWRITEBYTECODE=1 PYTHONNOUSERSITE=1
cli=.work/linux/bin/mocd
case "${1:-gui}" in
    build) exec bash Linux/build.sh ;;
    run|validate|plot)
        python="${MOCD_PYTHON:-python3}"
        exec "$python" -B Experiments/run.py "$@"
        ;;
    -h|--help)
        echo 'Usage: ./mocd.sh [gui [--no-browser] | all | check | --source | build | run [seed] | validate | plot]'
        exit 0 ;;
esac
if [[ ! -f .work/linux/prebuilt.json ]]; then
    bash Linux/build.sh mocd >&2
fi
case "${1:-gui}" in
    gui|--no-browser)
        if [[ ${1:-} == gui ]]; then shift; fi
        exec python3 -B Linux/studio.py "$@" ;;
    *) exec "$cli" "$@" ;;
esac

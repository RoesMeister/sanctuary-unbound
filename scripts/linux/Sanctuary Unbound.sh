#!/bin/sh
set -eu

cd -- "$(dirname -- "$0")"
if [ "${1:-}" = "--update-settings" ]; then
    exec python3 ./update.py --settings
fi

: "${D2_SAVE_DIR:=$PWD/save}"
export D2_SAVE_DIR
mkdir -p -- "$D2_SAVE_DIR"

if command -v python3 >/dev/null 2>&1; then
    python3 ./update.py "$$" </dev/null >/dev/null 2>&1 &
fi
exec ./d2port --fullscreen "$@"

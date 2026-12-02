#!/bin/sh
# CTR PlayStation (PS1 NTSC-U 926) Build Script
# Compiles and links SCUS_944.26 and overlays 221-233 in parallel directly from source.
# Zero retail files required (pass --disc [PATH] to also pack BIGFILe.bIg, ctr-u.bin, and ctr-u.cue).

set -eu

if ! command -v python3 >/dev/null 2>&1; then
    echo "ERROR: python3 not found" >&2
    exit 1
fi

exec python3 "$(dirname "$0")/tools/matching/psx_build.py" "$@"

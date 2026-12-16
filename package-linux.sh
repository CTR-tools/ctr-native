#!/usr/bin/env bash
# Package the current Linux x86 build for release.

set -euo pipefail

# Resolve the version the way the build does: an explicit argument wins,
# otherwise the nearest release tag. Tag names carry a "v" that is not part of
# the version itself.
if [[ $# -ge 1 ]]; then
    VERSION="$1"
else
    VERSION="$(git describe --tags --match 'v[0-9]*' --abbrev=0 2>/dev/null || echo "0.0.0-dev")"
fi
VERSION="${VERSION#v}"

BUILD_DIR="${BUILD_DIR:-build}"
DIST_DIR="${DIST_DIR:-dist}"
PACKAGE_NAME="crash-team-racing-expanded-v-${VERSION//./-}-linux-x86"
BINARY_PATH="${BUILD_DIR}/crash_team_racing_expanded"

if [[ ! -x "${BINARY_PATH}" ]]; then
    echo "ERROR: missing executable: ${BINARY_PATH}" >&2
    echo "Run ./build.sh first." >&2
    exit 1
fi

STAGING="$(mktemp -d)"
trap 'rm -rf -- "$STAGING"' EXIT
PACKAGE_DIR="${STAGING}/${PACKAGE_NAME}"
mkdir -p "${DIST_DIR}" "${PACKAGE_DIR}/resources/presets"

cp "${BINARY_PATH}" "${PACKAGE_DIR}/"
cp LICENSE "${PACKAGE_DIR}/"
cp THIRD_PARTY_NOTICES.md "${PACKAGE_DIR}/"
cp resources/presets/vanilla.ini resources/presets/expanded.ini "${PACKAGE_DIR}/resources/presets/"
cmake "-DSOURCE=$PWD" "-DDESTINATION=$PACKAGE_DIR" -P cmake/CopyTextCatalogs.cmake

cat >"${PACKAGE_DIR}/README.txt" <<EOF
Crash Team Racing Expanded Linux x86 ${VERSION} build

Game assets are not included.

Simple setup:
- Put your own NTSC-U retail CTR disc image at:

assets/
  ctr-u.bin

- Run:

./crash_team_racing_expanded

The disc image must be the common single-track raw PSX BIN layout:
MODE2/2352 sectors, with the data track starting at byte 0.
A cooked 2048-byte ISO does not preserve the XA/STR sector data needed for
audio and video playback.

Extracted asset override:

Extracted files are optional and mostly useful for development, modding, and
debugging. If present, they override files from ctr-u.bin.

assets/
  BIGFILE.BIG
  SOUNDS/KART.HWL
  TEST.STR
  XA/
    ENG.XNF
    ENG/EXTRA/S00.XA ... S05.XA
    ENG/GAME/S00.XA ... S20.XA
    MUSIC/S00.XA ... S01.XA

XA files must preserve CD-XA sector data. Use 2336-byte Mode2/Form2 sector data
or 2352-byte raw sectors. 2048-byte cooked XA extractions are not suitable.

Linux requirements:
- x86_64 Linux capable of running 32-bit/i386 binaries
- 32-bit glibc 2.34 or newer
- 32-bit OpenGL/Mesa or vendor OpenGL driver
- OpenGL 3.3 capable GPU/driver
- 32-bit X11 or Wayland runtime libraries
- 32-bit ALSA/PulseAudio/PipeWire runtime libraries

If the game does not launch, run it from a terminal and include:
- distro/version
- GPU/driver
- terminal output
- output of: ldd ./crash_team_racing_expanded
EOF

chmod +x "${PACKAGE_DIR}/crash_team_racing_expanded"

tar -czf "${DIST_DIR}/${PACKAGE_NAME}.tar.gz" -C "$STAGING" "$PACKAGE_NAME"
(
    cd "${DIST_DIR}"
    sha256sum "${PACKAGE_NAME}.tar.gz" >"${PACKAGE_NAME}.tar.gz.sha256"
)

echo "Wrote ${DIST_DIR}/${PACKAGE_NAME}.tar.gz"
echo "Wrote ${DIST_DIR}/${PACKAGE_NAME}.tar.gz.sha256"

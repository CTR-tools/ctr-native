#!/usr/bin/env bash
# Create the draft release and attach both archives and their checksums.
#
# Inputs from the environment:
#   GH_TOKEN  token with contents: write
#   TAG       the tag being released

set -euo pipefail

version="${TAG#v}"
prefix="dist/crash-team-racing-expanded-v-${version//./-}"
windows="$prefix-windows-x86.zip"
linux="$prefix-linux-x86.tar.gz"

gh release create "$TAG" \
    --draft \
    --title "Crash Team Racing Expanded $version" \
    --generate-notes \
    "$windows" "$windows.sha256" "$linux" "$linux.sha256"

echo "Draft release $TAG is ready."

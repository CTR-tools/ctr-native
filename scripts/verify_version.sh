#!/usr/bin/env bash
# Check that the built game reports the version CMake resolved for it.
#
# The expectation is read out of cmake/CtrNativeVersion.cmake, as
# verify_version.ps1 does, so this check cannot drift away from the rules the
# build follows. The 0.0.0-dev fallback is rejected outright.
#
# Usage: scripts/verify_version.sh [binary]   (default: build/crash_team_racing_expanded)

set -euo pipefail

cd "$(dirname "$0")/.."
binary="${1:-build/crash_team_racing_expanded}"

if [[ ! -x "$binary" ]]; then
    echo "No binary at $binary. Build the game before checking its version." >&2
    exit 1
fi

probe="$(mktemp)"
trap 'rm -f "$probe"' EXIT
cat >"$probe" <<'CMAKE'
include("${CMAKE_SOURCE_DIR}/cmake/CtrNativeVersion.cmake")
message(STATUS "EXPECTED_VERSION=${CRASH_TEAM_RACING_EXPANDED_VERSION}")
message(STATUS "EXPECTED_BUILD_ID=${CRASH_TEAM_RACING_EXPANDED_BUILD_ID}")
CMAKE

# `cmake -P` runs with the working directory as CMAKE_SOURCE_DIR.
resolved="$(cmake -P "$probe")"
version="$(sed -n 's/.*EXPECTED_VERSION=//p' <<<"$resolved")"
build_id="$(sed -n 's/.*EXPECTED_BUILD_ID=//p' <<<"$resolved")"
reported="$("$binary" --version)"
expected="Crash Team Racing Expanded $version ($build_id)"

echo "Binary reports: $reported"
echo "CMake resolved: $version ($build_id)"

if [[ -z "$version" || "$version" == "0.0.0-dev" ]]; then
    echo "The version resolved to the 0.0.0-dev fallback, so no release tag was reachable. Check that the checkout fetched its tags." >&2
    exit 1
fi
if [[ "$reported" != "$expected" ]]; then
    echo "The binary does not report the version CMake resolved for it." >&2
    echo "  expected: $expected" >&2
    echo "  reported: $reported" >&2
    exit 1
fi
echo "Version matches: $expected"

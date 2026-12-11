#!/bin/bash
# Runs the unattended race benchmark and files its reports under debug/perf/<name>/.
# usage: scripts/perf/bench.sh <name> [levelID=261] [frames=3600] [exe=build-diag/crash_team_racing_expanded.exe]
# Needs a CTR_DIAGNOSTICS build (--perf). See docs/PERFORMANCE_BENCHMARK.md.
set -e
cd "$(dirname "$0")/../.."
name=${1:?usage: bench.sh <name> [levelID] [frames] [exe]}
level=${2:-261}
frames=${3:-3600}
exe=${4:-build-diag/crash_team_racing_expanded.exe}

rm -rf "debug/perf/$name"
mkdir -p debug/perf
"./$exe" --perf --bench-level "$level" --bench-frames "$frames" > "debug/perf/$name.stdout.txt" 2>&1
mkdir -p "debug/perf/$name"
cp debug/perf/perf-latest/* "debug/perf/$name/"
echo "saved debug/perf/$name"

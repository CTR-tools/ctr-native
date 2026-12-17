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

[[ "$name" =~ ^[a-zA-Z0-9][a-zA-Z0-9._-]*$ ]] || { echo "Invalid run name" >&2; exit 1; }
mkdir -p debug/perf
mkdir "debug/perf/$name"
"./$exe" --perf --bench-level "$level" --bench-frames "$frames" --perf-dir "debug/perf/$name" > "debug/perf/$name/run.log" 2>&1
echo "saved debug/perf/$name"

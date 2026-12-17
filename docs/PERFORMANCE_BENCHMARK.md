# Performance benchmark

An unattended race for comparing frame cost between builds. It is inert unless
`--bench-level` is passed; a normal run never touches it.

## Running

Build with diagnostics (`CTR_DIAGNOSTICS`, Release recommended), then:

```
scripts/perf/bench.sh <name> [levelID=261] [frames=3600] [exe]
```

This runs `--perf --bench-level <id> --bench-frames <n>` and files the reports
under `debug/perf/<name>/`. The game skips the intro, starts the idle demo race on
that level (an AI kart with the demo camera) and exits after the requested frames.
`NativeBench_*` in `platform/native_bench.c` owns the option; the demo hooks are in
`MM_MenuFlow.c`, `MM_Title.c` and `MainMain.c`.

`frame_times.csv` gains `frame_vertices`, `frame_splits` and `frame_batches` columns,
filled by `NativePerf_CountBatch` in `DrawAllSplits`.

## Custom track reference runs

`--bench-level` accepts a numeric level ID or an installed track identity
such as `local:sunset-vista`. The game resolves identities after scanning
the library and exits with an error if the identity is missing.

```
build-diag/crash_team_racing_expanded.exe --bench-level local:sunset-vista --bench-frames 480 --bench-unpaced --bench-no-vsync --bench-full-detail --perf-dir debug/perf/full
```

`--bench-full-detail` bypasses the distant geometry reductions for single-player
custom tracks with extended draw distance and perspective correction. Enable
both settings before comparing runs. Omit the flag for the standard geometry.
`--bench-no-vsync` disables VSync and configuration saving for this run.
Unpaced runs measure work per tick. Run separately with `--bench-present-60`
in place of `--bench-unpaced` to evaluate presentation at 60 FPS.

## Comparing

```
python scripts/perf/compare.py bench-before-1 bench-before-2 bench-after-1 bench-after-2
```

- Run each variant at least twice: runs differ by about 3% on their own.
- Compare work per 100k vertices, not raw work: the AI path changes the vertex count.
- Frames at 30 fps have a 33.4 ms budget. The share of frames whose work exceeds it
  is the number players feel, because each of those takes 50 ms. Watch it alongside the mean.

## Sampling profile

`scripts/perf/sampler.py` samples the game's threads from outside, so it needs no
special build beyond debug info (`-g`):

```
python scripts/perf/sampler.py <exe> profile.json --perf --bench-level 261 --bench-frames 3600
python scripts/perf/analyze.py profile.json <exe> 40
```

Analyze with the exact binary that was sampled; a rebuild moves every address.
Time outside the executable is the GL driver, SDL and the system. Both scripts are
Windows-only (32-bit process sampled from 64-bit Python) and need MSYS2's `nm`.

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

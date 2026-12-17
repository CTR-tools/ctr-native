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

`frame_times.csv` reports `frame_vertices`, `frame_splits` and `frame_batches`
before submission. Compare `frame_draws` (triangle draw calls) with
`frame_empty_passes` (mixed-palette splits where the decoded texture region
rules out one pass). Consecutive compatible splits can share a draw after
texture preparation, so `frame_splits` remains the parser count. A split
can issue two calls for mixed transparency or none when clipped.
`renderer_draw_triangles_ms` measures CPU time inside
the draw calls, including any driver waits. It is part of `submit_splits_ms`.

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

`frame_times.csv` records one row per simulation tick. The two geometry
columns separate the confirmed scene (`mainframe_level_geometry_ms`) from
the sum of intermediate level draws (`sample_level_geometry_ms`), including
attempts that missed their presentation deadline.

`present_times.csv` records successful window swaps during measured ticks.
Join on `frame_index`. Phase zero identifies a confirmed scene. Positive
phases are interpolation fractions in units of 1/4096. Width and height
describe the main render target. Intervals measure time between completed
swap calls, which can differ from physical display timings.

Use `--perf-reference 500` with an unpaced benchmark to save the full
confirmed render target as `reference.bmp` and the synchronized PSX VRAM
as `reference.vram` in the report directory. The zero-based `frame_index`
includes loading. Choose a completed race tick from a previous run, use
a fresh output directory and check the log for confirmation. Capture forces
GPU readback, so collect timing data in separate runs.

Add `--bench-level-mesh` to exercise indexed vertex colors on the selected
single-player track. The probe uploads the source vertices and nine indices
per block, verifies both buffers by reading them back, and retains them until
the level renderer releases the scene. Classic still handles projection,
visibility, packet ordering and texture selection. The vertex shader fetches
the original color for matching opaque faces. Animated blocks, altered
vertices and blended draws retain their streamed colors.

Check the `[LevelMesh]` log for one verified upload per scene. At release,
`candidates` counts direct shaded faces on confirmed ticks, `matched` counts
those matching source geometry and colors, and `indexed` counts those using
the buffer lookup after the palette blend decision. `sampleIndexed` counts
the same lookup on interpolated draws. `replayIndexed` counts intermediate
draws reusing a frozen confirmed scene. Use `--bench-redraws 2` to exercise
both paths, then compare the confirmed image, VRAM and tick trace against
a run without the probe. A zero indexed count means the tested scene did
not exercise the shader lookup.

Use `--bench-level-projection` with PGXP Perspective to compare GPU projection
against the positions submitted by Classic. This implies `--bench-level-mesh`.
The vertex shader projects resident positions with the view's PGXP matrix.
A separate transform feedback pass reads the results without rasterizing them.
The displayed image still uses Classic coordinates. GPU readback stalls the
pipeline, so exclude these runs from performance comparisons.

The `[Projection]` line counts streamed vertex occurrences, including repeated
corners after triangulation. `measured` covers indexed vertices with positive
reference depth and a valid GPU result. `exact` requires matching X, Y and
depth. `meanXY` and `maxXY` use the larger absolute axis error in game screen
coordinates. `over1/256` counts errors above 1/256 of a game pixel. Inspect
`affine`, `invalid` and readback `failures` separately. A zero measured count
cannot establish projection accuracy.

Use `--bench-level-raster` with PGXP Perspective to draw eligible resident
faces with GPU-projected screen coordinates, depth and dithering. The 1P
renderer links a 24-byte native command into the existing ordering table
instead of writing a GT3 or GT4 and its PGXP shadow. The command carries
the block base, corner indices, UVs, page, palette and blend flag. Each
draw supplies its own display offset. Palette classification and split
ordering remain shared with the regular renderer. The CPU still computes
visibility, clipping, depth order and the camera transform. Animated,
modified and nonpositive-depth corners keep the regular packet path.

Combining it with `--bench-level-projection` deliberately retains the GT3/GT4
and PGXP reference data for coordinate comparisons on opaque faces. This
diagnostic path uses synchronous transform feedback and does not measure
direct command throughput. For validation, compare the
image and VRAM against Classic at the same tick, then compare the GPU run
with and without intermediate redraws. Small rounding differences can change
texture samples. Check spatial clusters, shared edges and stability in motion
alongside the number of differing pixels.

The 1P visibility and level draw columns include confirmed and intermediate
views. Within `draw_all_splits_ms`, compare format stamping, anisotropy
preparation, vertex upload and split submission. Submission includes the
triangle draw calls. CPU timings can include driver waits and do not measure
GPU execution directly.

## Comparing

```
python scripts/perf/compare.py bench-before-1 bench-before-2 bench-after-1 bench-after-2
```

- Run each variant at least twice: runs differ by about 3% on their own.
- Compare work per 100k vertices, not raw work: the AI path changes the vertex count.
- Check `ticks/s` for simulation throughput and `presented FPS` for swap rate.
  At 60 FPS the target interval is 16.67 ms. Inspect the p95 and p99 intervals
  for uneven pacing. Reports without swap data only support tick metrics.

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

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

Use `--bench-level-projection` with PGXP to compare GPU projection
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

Use `--bench-level-raster` with PGXP to draw eligible resident
faces with GPU-projected screen coordinates, depth and dithering. The 1P
renderer links a 24-byte native command into the existing ordering table
instead of writing a GT3 or GT4 and its PGXP shadow. The command carries
the block base, corner indices, UVs, page, palette and blend flag. Each
draw supplies its own display offset. Palette classification and split
ordering remain shared with the regular renderer. The CPU still computes
visibility, clipping, depth order and the camera transform. The Native
renderer can resolve animated textures per draw and project nearby grids
with inline detail textures on the GPU. Clipping and multi-tile detail
textures still require CPU work.

Combining it with `--bench-level-projection` deliberately retains the GT3/GT4
and PGXP reference data for coordinate comparisons on opaque faces. This
diagnostic path uses synchronous transform feedback and does not measure
direct command throughput. For validation, compare the
image and VRAM against Classic at the same tick, then compare the GPU run
with and without intermediate redraws. Small rounding differences can change
texture samples. Check spatial clusters, shared edges and stability in motion
alongside the number of differing pixels.

In Native mode, `draw_otag_parse_ms` includes decoding the confirmed command
array. The historical column name alone does not indicate a linked ordering
table traversal. Extra frames replay the confirmed array or a replacement
array. Reference captures can force a readback. Keep capture settings
identical across builds and exclude the capture frame from timing windows.

A Windows comparison of `55b001420` and `2ca36ffa8` used four alternating
pairs per track at 3840×2160 with 16 moving karts, one extra redraw per tick,
no pacing and no VSync. Mean `work_ms` over 60 moving ticks per run went
from 11.539 to 11.439 on Sunset Vista and from 8.138 to 7.945 on Dingo Canyon.
The differences were small relative to run-to-run variation. All eight pairs
matched in simulation traces and in confirmed, intermediate and VRAM captures
at frame 520 on Sunset Vista and 650 on Dingo Canyon.

The final migration comparison against 910d9f9dd used the same moving
16-kart window, four alternating pairs per track, 3840x2160 and one extra
redraw per tick. Mean work per tick went from 11.788 to 10.720 ms on Sunset
Vista and from 8.183 to 7.847 ms on Dingo Canyon. The fourth baseline run
was slow on both tracks. Median run means went from 11.182 to 10.722 ms
and from 7.702 to 7.801 ms respectively. Dingo Canyon shows no consistent
speedup. All eight pairs matched in confirmed, intermediate and VRAM captures
and in tick traces (672 ticks on Sunset Vista and 674 on Dingo Canyon).

Separate 1394-tick checks matched on Blizzard Bluff, Polar Pass and Dingo
Canyon. On Crash Cove both builds matched the frame 820 captures, then
driver 10 differed at tick 934 in actionsFlagSet. Two runs of the new
binary matched for all 1394 ticks. Cross-build determinism on that track
remains unresolved.

The 1P visibility and level draw columns include confirmed and intermediate
views. Within `draw_all_splits_ms`, compare format stamping, anisotropy
preparation, vertex upload and split submission. Submission includes the
triangle draw calls. CPU timings can include driver waits and do not measure
GPU execution directly.

Use `--bench-parallel-sectors` with `renderer = Native` to test a single
worker on one-player tracks with more than 3,072 blocks. It prepares depths
while the main thread draws models. Each interpolated camera gets a separate
job. Check the log for parallel batches and compare `sector_wait_ms` and
`work_ms` against the same run without the flag. Geometry time alone excludes
work moved to the worker. With `--bench-redraws`, work is measured per tick
including the extra draws. This does not measure monitor refresh rate.

## Comparing

For `--grid16` and `--suite`, select Native in the graphics menu or set
`renderer = Native` in the graphics section of `config.ini` before running the baseline.

### 16-kart race start on Windows

Build the Release diagnostics target in `build-diag`. Run from the repository
root and rebuild the candidate between the first and second commands.

```
python scripts/perf/series.py grid-base --init --grid16 --repeats 4
python scripts/perf/series.py grid-step1 --previous grid-base --grid16 --repeats 4
python scripts/perf/series.py grid-step1 --report
```

This separate comparison chain uses Native mode on Dingo Canyon. The
benchmark requests 16 racers from the full bot pool and disables config
saves. The camera follows the rear of the pack down the opening straight.

The main result covers 60 confirmed frames after skipping 288 demo frames.
Every measured frame requires 16 spawned drivers, 16 moving after the green
light and 16 distinct kart models emitting primitives. The parked control
covers 130 frames after skipping 106 in the same run. Queue and execute
times include all scene instances. Track geometry and effects change as the
camera moves, so the difference between windows cannot isolate kart cost.

The counters measure submission before rasterization. Karts may occlude
one another. The reference image at frame 645 is captured after the timed
window to avoid measuring readback. The report saves both windows under
the Dingo Canyon entry in `results.json`.

### Three-track Native comparisons on Windows

Build the Release diagnostics target in `build-diag` and install Sunset Vista
at `assets/tracks/sunset-vista`. Run these commands from the repository root,
rebuilding the game after the code change and before the second command.

```
python scripts/perf/series.py tracks-base --init --suite
python scripts/perf/series.py tracks-step1 --previous tracks-base --suite
python scripts/perf/series.py tracks-step1 --report
```

Each round visits Dingo Canyon, Hot Air Skyway and Sunset Vista.
The runner alternates builds on each track
and uses the playable Native renderer with the configured draw distance.
It disables VSync and frame pacing. Each build runs six times per track by
default. Use `--repeats` to change the number of rounds (minimum three).

The report compares matching race windows within each track and saves
`results.json` grouped by track. `geometry` includes visibility and level
drawing, while `level` measures the draw step alone. The manifest stores
the launch arguments. Start a new chain when the track list changes.
Start a separate comparison chain for the full-detail
Sunset Vista protocol below.

### Repeated Sunset Vista runs on Windows

Build the Release diagnostics target in `build-diag` with PGXP
selected. From the repository root, freeze the initial build once. After
each code change rebuild the target and provide the last measured series.

```
python scripts/perf/series.py base --init --repeats 8
python scripts/perf/series.py step1 --previous base
python scripts/perf/series.py step2 --previous step1
python scripts/perf/series.py step2 --report
python scripts/perf/test_series.py
```

Keep the snapshots in `build-diag/series-<name>` and the manifests, raw
reports and results in `debug/perf/series/<name>`. Each series needs a new
name. The manifest records the executable SHA-256 and checkout HEAD. A local
build can include uncommitted changes, so use the hash for binary identity.
The runner rotates launch order across the original baseline, previous
snapshot and candidate. It checks hashes for the executables, local INIs and
Sunset Vista files. A changed setup requires a new baseline. Historical
averages remain separate from newly measured reference runs.

Each process runs unpaced at full detail with VSync off and GPU raster
enabled. Timing runs exclude screenshots, tick tracing and projection
readback. The report skips 106 completed race ticks, then measures 130
consecutive ticks with one confirmed swap each. It checks driver, resolution
and race metadata. Check gameplay separately with deterministic traces.

The report lists mean, median, p95 and p99 wall time in ms per tick.
`main` and `other` use differences in cumulative thread and process CPU
times across the window. Other threads include audio and driver work.
The GPU CSV associates asynchronous queries with their originating
`frame_index`. Missing or duplicate samples yield an unavailable GPU mean.
GPU elapsed time can include idle gaps. CPU time, driver call durations
and GPU time overlap and must not be added together.

The summary takes the arithmetic mean of all launch means for each build
(six launches by default). Every completed window has the same number of
ticks and the same weight. The per-launch `otherCPU` label is diagnostic
only. It reports whether other threads used less than 10% or at least 20%
of wall time in both halves of the window. Mixed and unknown launches
contribute to the average too. Driver scheduling can still affect small
differences between builds.

### Single-run reports

```
python scripts/perf/compare.py bench-before-1 bench-before-2 bench-after-1 bench-after-2
```

- Use a fresh name with `bench.sh`. The run log lives alongside its CSVs.
- Inspect work per 100k vertices when AI paths change the vertex count.
  Single runs cannot establish the noise floor or a reliable speedup.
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

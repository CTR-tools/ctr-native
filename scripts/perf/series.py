"""Reproducible, unpaced 1P track comparisons. Run from the repository root."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import shutil
import statistics as stats
import subprocess

ROOT = Path("debug/perf/series")
EXE = Path("build-diag/crash_team_racing_expanded.exe")
TRACK = Path("assets/tracks/sunset-vista")
ARGS = ["--bench-level", "local:sunset-vista", "--bench-frames", "250",
        "--bench-no-vsync", "--bench-full-detail", "--bench-level-raster", "--bench-unpaced"]
WARMUP, COUNT = 106, 130
GRID_WINDOW = (4, 60)  # Offset from the first tick with all 16 karts moving.
GRID_STAGES = ("mainframe_queue_instances_ms", "mainframe_execute_instances_ms",
               "level_visibility_1p_ms", "draw_otag_parse_ms", "anisotropy_ms",
               "submit_splits_ms", "audio_vblank_ms",
               "renderer_vertex_upload_ms", "renderer_update_vram_ms")
TRACKS = {
    "dingo-canyon": "0", "hot-air-skyway": "7", "sunset-vista": "local:sunset-vista",
}


def suite_args():
    return {name: ["--bench-level", level, "--bench-frames", "250", "--bench-no-vsync",
                   "--bench-unpaced"] for name, level in TRACKS.items()}


def window(grid16):
    return GRID_WINDOW if grid16 else (WARMUP, COUNT)


def grid_args():
    return {name: ["--bench-level", TRACKS[name], "--bench-frames", "360",
                   "--bench-no-vsync", "--bench-unpaced",
                   "--bench-grid16", "--perf-reference", "645"]
            for name in ("dingo-canyon", "sunset-vista")}


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inputs():
    files = [Path("config.ini"), Path("profile.ini"), Path("controls.ini")]
    files += sorted(p for p in TRACK.rglob("*") if p.is_file())
    return {str(p): digest(p) if p.is_file() else None for p in files}


def folder(name):
    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_-]*", name):
        raise ValueError(f"Invalid series name {name!r}")
    return ROOT / name


def save(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def schedule(names, repeats, tracks=("",)):
    for i in range(repeats):
        # Rotate all positions for three builds, alternate AB/BA for two.
        shift = i % len(names)
        for track in tracks:
            for name in names[shift:] + names[:shift]:
                yield i + 1, track, name


def variant_args(snapshot):
    args = ["--bench-parallel-sectors"] if snapshot.get("parallel_sectors") else []
    if snapshot.get("settings", {}).get("detail"):
        args.append("--perf-detail")
    return args


def verified_log(path, raster):
    log = (path / "run.log").read_text(errors="replace")
    # Only the standalone raster benchmark requests a mesh independently of the renderer.
    if "[LevelMesh] verified" not in log:
        hint = "check the diagnostics build" if raster else "check renderer = Native and the diagnostics build"
        raise ValueError(f"{path}: missing native mesh; {hint}")
    if raster and "[Projection] raster=GPU fp32" not in log:
        raise ValueError(f"{path}: missing native raster")
    return log.splitlines()


def run(name, previous, repeats, suite=False, grid16=False, parallel_sectors=False, detail=False):
    dest = folder(name)
    warmup, count = window(grid16)
    args = grid_args() if grid16 else suite_args() if suite else ARGS
    settings = dict(args=args, warmup=warmup, count=count, inputs=inputs())
    if detail:
        settings["detail"] = True
    variants = {}
    if previous:
        prior = read(folder(previous) / "manifest.json")
        for role, ref in [("baseline", prior["baseline"]), ("previous", previous)]:
            manifest = read(folder(ref) / "manifest.json")
            if not (folder(ref) / "results.json").is_file():
                raise ValueError(f"{ref}: reference series not complete")
            if manifest["settings"] != settings:
                raise ValueError(f"{ref}: input or protocol changed; start a new baseline")
            variants[role] = ref
    variants["candidate"] = name
    dest.mkdir(parents=True, exist_ok=False)
    # Asset discovery searches at most two directories above the executable.
    exe = EXE.parent / f"series-{name}" / EXE.name
    exe.parent.mkdir(exist_ok=False)
    shutil.copy2(EXE, exe)
    shutil.copytree(EXE.parent / "resources", exe.parent / "resources")
    git = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    manifest = dict(baseline=variants.get("baseline", name), variants=variants,
                    settings=settings, head=git, sha256=digest(exe), repeats=repeats, parallel_sectors=parallel_sectors)
    save(dest / "manifest.json", manifest)
    races = settings["args"] if suite or grid16 else {"": ARGS}
    for index, track, variant in schedule(list(dict.fromkeys(variants.values())), repeats, races):
        source = folder(variant)
        binary = EXE.parent / f"series-{variant}" / EXE.name
        snapshot = read(source / "manifest.json")
        if digest(binary) != snapshot["sha256"] or inputs() != settings["inputs"]:
            raise ValueError(f"{variant}: binary or inputs changed")
        out = dest / track / f"{index:02}-{variant}"
        out.mkdir(parents=True)
        print(out, flush=True)
        with (out / "run.log").open("wb") as log:
            subprocess.run([str(binary), *races[track], *variant_args(snapshot), "--perf-dir", str(out)], stdout=log,
                           stderr=subprocess.STDOUT, check=True, timeout=180)
        if not (out / "summary.txt").exists() or inputs() != settings["inputs"]:
            raise ValueError(f"{out}: missing summary or changed inputs")
        verified_log(out, raster=not track)


def rows(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def percentile(values, p):
    return sorted(values)[math.ceil(len(values) * p) - 1]


def cpu_interval(left, right, count):
    def delta(key):
        return (float(right[key]) - float(left[key])) / count
    main = delta("thread_cpu_total_ms")
    return main, delta("process_cpu_total_ms") - main


def classify(before, frames):
    # Heuristic for this workload, independent of the timing being compared.
    # Require both halves to agree; keep transitions visible in the report.
    mid = len(frames) // 2
    modes = set()
    for left, part in [(before, frames[:mid]), (frames[mid-1], frames[mid:])]:
        if any(row.get(k) in (None, "") for row in (left, part[-1])
               for k in ("thread_cpu_total_ms", "process_cpu_total_ms")):
            return "unknown"
        _, other = cpu_interval(left, part[-1], len(part))
        ratio = other / stats.mean(float(r["total_ms"]) for r in part)
        modes.add("low" if ratio < .10 else "high" if ratio >= .20 else "mixed")
    return modes.pop() if len(modes) == 1 else "mixed"


def grid_metrics(frames, moving=True):
    for frame in frames:
        if frame.get("grid_spawned") != "16" or frame.get("grid_submitted") != "16":
            raise ValueError(f"frame {frame['frame_index']}: expected 16 spawned and submitted kart models")
        expected = "16" if moving else "0"
        if frame.get("grid_moving") != expected:
            raise ValueError(f"frame {frame['frame_index']}: expected {expected} moving karts")
    return {key: stats.mean(float(r[key]) for r in frames)
            for key in GRID_STAGES}


def grid_start(race, count):
    first = next((i for i, row in enumerate(race) if row.get("grid_moving") == "16"), None)
    if first is None or first < count:
        raise ValueError("missing grid start or parked interval")
    parked = race[first-count:first]
    start = int(race[first]["frame_index"]) - count
    if [int(row["frame_index"]) for row in parked] != list(range(start, start + count)):
        raise ValueError("non-contiguous parked interval")
    return first, parked


def detail_metrics(frames):
    # Paths and instance owners are two views of the same dispatch work.
    names = [k.removesuffix("_calls") for k in frames[0] if k.endswith("_calls")]
    if not names:
        raise ValueError("missing --perf-detail timings")
    return {name: dict(calls=stats.mean(int(r[name + "_calls"]) for r in frames),
                       ms=stats.mean(float(r[name + "_ms"]) for r in frames),
                       longest=max(float(r[name + "_max_ms"]) for r in frames))
            for name in names}


def measure(path, level=None, grid16=False, detail=False):
    if not (path / "summary.txt").is_file():
        raise ValueError(f"{path}: missing final summary")
    race = [r for r in rows(path/"frame_times.csv") if r["loading_stage"] == "-1"
            and r["bool_demo_mode"] == "1" and r["level_id"] != "39"]
    warmup, count = window(grid16)
    if grid16:
        start_grid, parked = grid_start(race, count)
        warmup += start_grid
    if len(race) < warmup + count:
        raise ValueError(f"{path}: incomplete race")
    before = race[warmup-1]
    frames = race[warmup:warmup+count]
    ids = [int(r["frame_index"]) for r in frames]
    start = int(before["frame_index"]) + 1
    if ids != list(range(start, start+count)) or any(r["frame_presents"] != "1" for r in frames):
        raise ValueError(f"{path}: incomplete or non-contiguous race window")
    swaps = [r for r in rows(path/"present_times.csv") if start <= int(r["frame_index"]) < start+count]
    sizes = {(r["width"], r["height"]) for r in swaps}
    if len(sizes) != 1 or [int(r["frame_index"]) for r in swaps] != ids or any(r["phase"] != "0" for r in swaps):
        raise ValueError(f"{path}: inconsistent presentation")
    gpu = [r for r in rows(path/"gpu_frame_times.csv") if start <= int(r["frame_index"]) < start+count]
    gpu_ms = stats.mean(float(r["gpu_ms"]) for r in gpu) if sorted(int(r["frame_index"]) for r in gpu) == ids else None
    log = verified_log(path, raster=level is None)
    def line(key):
        return next(v for v in log if key in v)
    if level is not None and level.isdecimal() and any(r["level_id"] != level for r in frames):
        raise ValueError(f"{path}: wrong track, expected {level}")
    scene = [[r[k] for k in ("timer", "level_id", "game_mode1", "num_plyr")] for r in frames]
    env = [line("*Video adapter:"), line("*OpenGL version:"), list(sizes.pop()),
           hashlib.sha256(json.dumps(scene).encode()).hexdigest()]
    times = [float(r["total_ms"]) for r in frames]
    mode = classify(before, frames)
    main, other = (None, None) if mode == "unknown" else cpu_interval(before, frames[-1], count)
    result = dict(mode=mode, env=env, version=line("Version:"), first=start,
                  mean=stats.mean(times), median=stats.median(times), p95=percentile(times, .95),
                  p99=percentile(times, .99), main=main, other=other, gpu=gpu_ms)
    for key in ("renderer_draw_triangles_ms", "swap_window_ms", "level_draw_1p_ms", "frame_draws", "frame_vertices"):
        result[key] = stats.mean(float(r[key]) for r in frames)
    if detail:
        result["detail"] = detail_metrics(frames)
    if level is not None:
        result["geometry_ms"] = stats.mean(float(r["mainframe_level_geometry_ms"]) for r in frames)
    if grid16:
        if "sector_wait_ms" in frames[0]:
            waits = [float(r["sector_wait_ms"]) for r in frames]
            result["sector_wait_ms"] = stats.mean(waits)
            result["sector_wait_p95_ms"] = percentile(waits, .95)
        result.update(grid_metrics(frames))
        result["parked"] = grid_metrics(parked, moving=False)
        result["parked"]["mean"] = stats.mean(float(r["total_ms"]) for r in parked)
    return result


def averages(records, variant):
    runs = [r for r in records if r["variant"] == variant]
    return {k: stats.mean(r[k] for r in runs) for k in ("mean", "level_draw_1p_ms", "frame_draws")}


def report(name):
    dest = folder(name)
    manifest = read(dest/"manifest.json")
    settings = manifest["settings"]
    expected_window = window(settings["args"] == grid_args())
    if settings["args"] not in (ARGS, suite_args(), grid_args()) or (settings["warmup"], settings["count"]) != expected_window:
        raise ValueError(f"{name}: use the protocol version that recorded this series")
    variants = manifest["variants"]
    builds = list(dict.fromkeys(variants.values()))
    snapshots = {v: read(folder(v) / "manifest.json") for v in builds}
    for role, variant in variants.items():
        print(f"{role}: {variant} sha256={snapshots[variant]['sha256']}", *variant_args(snapshots[variant]))
    results = {}
    tracks = {k: TRACKS[k] for k in settings["args"]} if isinstance(settings["args"], dict) else {"": None}
    for track, level in tracks.items():
        if track:
            print(track)
        results[track] = report_track(dest / track, builds, manifest, track, level)
    save(dest/"results.json", results if "" not in results else results[""])


def report_track(dest, builds, manifest, track, level):
    records = []
    print("run              otherCPU   mean median    p95    p99   main  other    GPU   draw   swap  level")
    for index, _, variant in schedule(builds, manifest["repeats"]):
        path = dest / f"{index:02}-{variant}"
        record = measure(path, level, manifest["settings"]["args"] == grid_args(), manifest["settings"].get("detail"))
        if records and record["env"] != records[0]["env"]:
            raise ValueError(f"{path}: driver, resolution or race sequence changed")
        record.update(variant=variant, repeat=index)
        records.append(record)
        keys = "mean median p95 p99 main other gpu renderer_draw_triangles_ms swap_window_ms level_draw_1p_ms"
        print(f"{path.name:18} {record['mode']:7}" + "".join(
            f"{record[k]:7.2f}" if record[k] is not None else "    n/a" for k in keys.split()))
    historical = {}
    for variant in builds:
        if variant != manifest["variants"]["candidate"]:
            prior = read(folder(variant) / "results.json")
            historical[variant] = prior[track] if track else prior
            if historical[variant][0]["env"] != records[0]["env"]:
                raise ValueError(f"{variant}: historical driver, resolution or race sequence changed")
    for variant in builds:
        avg = averages(records, variant)
        if "detail" in records[0]:
            profiles = [r["detail"] for r in records if r["variant"] == variant]
            print(f"{variant} CPU timings (overlapping groups)   calls/frame   ms/frame   max ms")
            for name in profiles[0]:
                calls = stats.mean(p[name]["calls"] for p in profiles)
                if calls:
                    mean = stats.mean(p[name]["ms"] for p in profiles)
                    longest = max(p[name]["longest"] for p in profiles)
                    print(f"  {name:40} {calls:10.1f} {mean:10.4f} {longest:9.4f}")
        if variant in historical:
            old = averages(historical[variant], variant)
            print(f"{variant} historical mean {old['mean']:.2f} ms")
        geometry = ""
        if track:
            mean = stats.mean(r["geometry_ms"] for r in records if r["variant"] == variant)
            geometry = f"geometry {mean:.2f} ms "
        if manifest["settings"]["args"] == grid_args():
            runs = [r for r in records if r["variant"] == variant]
            parked = stats.mean(r["parked"]["mean"] for r in runs)
            geometry += f"parked {parked:.2f} ms "
            if all(r["gpu"] is not None for r in runs):
                geometry += f"GPU {stats.mean(r['gpu'] for r in runs):.2f} ms "
            if all("sector_wait_ms" in r for r in runs):
                wait = stats.mean(r["sector_wait_ms"] for r in runs)
                tail = stats.mean(r["sector_wait_p95_ms"] for r in runs)
                geometry += f"worker wait {wait:.3f} ms (avg p95 {tail:.3f} ms) "
            print("  stage (ms)                    parked   moving")
            for stage in GRID_STAGES:
                idle = stats.mean(r["parked"][stage] for r in runs)
                moving = stats.mean(r[stage] for r in runs)
                print(f"  {stage.removesuffix('_ms'):30} {idle:6.3f}   {moving:6.3f}")
        print(f"{variant} n={manifest['repeats']} mean {avg['mean']:.2f} ms "
              f"{geometry}level {avg['level_draw_1p_ms']:.2f} ms draws {avg['frame_draws']:.1f}")
    return records


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--init", action="store_true", help="freeze the first baseline of a new comparison chain")
    action.add_argument("--previous", help="previous series, whose fixed baseline is also re-run")
    parser.add_argument("--repeats", type=int, default=6)
    action.add_argument("--report", action="store_true", help="read an existing series without launching the game")
    scenario = parser.add_mutually_exclusive_group()
    scenario.add_argument("--grid16", action="store_true", help="require 16 submitted karts on Dingo Canyon and Sunset Vista")
    scenario.add_argument("--suite", action="store_true", help="benchmark Dingo Canyon, Hot Air Skyway and Sunset Vista with playable Native settings")
    parser.add_argument("--parallel-sectors", action="store_true", help="enable sector worker for the new build only")
    parser.add_argument("--detail", action="store_true", help="time instance paths and GL operations on the render thread")
    args = parser.parse_args()
    if not args.report:
        if args.repeats < 3:
            parser.error("at least three independent launches per build required")
        run(args.name, args.previous, args.repeats, args.suite, args.grid16, args.parallel_sectors, args.detail)
    report(args.name)

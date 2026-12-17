"""Reproducible, unpaced 1P Sunset Vista comparisons. Run from the repository root."""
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


def schedule(names, repeats):
    for i in range(repeats):
        # Rotate all positions for three builds, alternate AB/BA for two.
        shift = i % len(names)
        for name in names[shift:] + names[:shift]:
            yield i + 1, name


def run(name, previous, repeats):
    dest = folder(name)
    settings = dict(args=ARGS, warmup=WARMUP, count=COUNT, inputs=inputs())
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
                    settings=settings, head=git, sha256=digest(exe), repeats=repeats)
    save(dest / "manifest.json", manifest)
    for index, variant in schedule(list(dict.fromkeys(variants.values())), repeats):
        source = folder(variant)
        binary = EXE.parent / f"series-{variant}" / EXE.name
        if digest(binary) != read(source / "manifest.json")["sha256"] or inputs() != settings["inputs"]:
            raise ValueError(f"{variant}: binary or inputs changed")
        out = dest / f"{index:02}-{variant}"
        out.mkdir()
        print(out, flush=True)
        with (out / "run.log").open("wb") as log:
            subprocess.run([str(binary), *ARGS, "--perf-dir", str(out)], stdout=log,
                           stderr=subprocess.STDOUT, check=True, timeout=180)
        if not (out / "summary.txt").exists() or inputs() != settings["inputs"]:
            raise ValueError(f"{out}: missing summary or changed inputs")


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


def measure(path):
    if not (path / "summary.txt").is_file():
        raise ValueError(f"{path}: missing final summary")
    race = [r for r in rows(path/"frame_times.csv") if r["loading_stage"] == "-1"
            and r["bool_demo_mode"] == "1" and r["level_id"] != "39"]
    if len(race) < WARMUP + COUNT:
        raise ValueError(f"{path}: incomplete race")
    before = race[WARMUP-1]
    frames = race[WARMUP:WARMUP+COUNT]
    ids = [int(r["frame_index"]) for r in frames]
    start = int(before["frame_index"]) + 1
    if ids != list(range(start, start+COUNT)) or any(r["frame_presents"] != "1" for r in frames):
        raise ValueError(f"{path}: incomplete or non-contiguous race window")
    swaps = [r for r in rows(path/"present_times.csv") if start <= int(r["frame_index"]) < start+COUNT]
    sizes = {(r["width"], r["height"]) for r in swaps}
    if len(sizes) != 1 or [int(r["frame_index"]) for r in swaps] != ids or any(r["phase"] != "0" for r in swaps):
        raise ValueError(f"{path}: inconsistent presentation")
    gpu = [r for r in rows(path/"gpu_frame_times.csv") if start <= int(r["frame_index"]) < start+COUNT]
    gpu_ms = stats.mean(float(r["gpu_ms"]) for r in gpu) if sorted(int(r["frame_index"]) for r in gpu) == ids else None
    log = (path/"run.log").read_text(errors="replace").splitlines()
    def line(key):
        return next(v for v in log if key in v)
    if "[Projection] raster=GPU fp32" not in log or not any("[LevelMesh] verified" in v for v in log):
        raise ValueError(f"{path}: missing native raster or mesh")
    scene = [[r[k] for k in ("timer", "level_id", "game_mode1", "num_plyr")] for r in frames]
    env = [line("*Video adapter:"), line("*OpenGL version:"), list(sizes.pop()),
           hashlib.sha256(json.dumps(scene).encode()).hexdigest()]
    times = [float(r["total_ms"]) for r in frames]
    mode = classify(before, frames)
    main, other = (None, None) if mode == "unknown" else cpu_interval(before, frames[-1], COUNT)
    result = dict(mode=mode, env=env, version=line("Version:"), first=start,
                  mean=stats.mean(times), median=stats.median(times), p95=percentile(times, .95),
                  p99=percentile(times, .99), main=main, other=other, gpu=gpu_ms)
    for key in ("renderer_draw_triangles_ms", "swap_window_ms", "level_draw_1p_ms", "frame_draws", "frame_vertices"):
        result[key] = stats.mean(float(r[key]) for r in frames)
    return result


def verdict(reference, current, identical=False):
    if min(len(reference), len(current)) < 3:
        return "insufficient"
    if max(current) < min(reference):
        return "drift" if identical else "faster"
    if min(current) > max(reference):
        return "drift" if identical else "slower"
    return "overlap"


def report(name):
    dest = folder(name)
    manifest = read(dest/"manifest.json")
    settings = manifest["settings"]
    if (settings["args"], settings["warmup"], settings["count"]) != (ARGS, WARMUP, COUNT):
        raise ValueError(f"{name}: use the protocol version that recorded this series")
    variants = manifest["variants"]
    builds = list(dict.fromkeys(variants.values()))
    snapshots = {v: read(folder(v) / "manifest.json") for v in builds}
    for role, variant in variants.items():
        print(f"{role}: {variant} sha256={snapshots[variant]['sha256']}")
    records = []
    print("run              otherCPU   mean median    p95    p99   main  other    GPU   draw   swap  level")
    for index, variant in schedule(builds, manifest["repeats"]):
        path = dest / f"{index:02}-{variant}"
        record = measure(path)
        if records and record["env"] != records[0]["env"]:
            raise ValueError(f"{path}: driver, resolution or race sequence changed")
        record.update(variant=variant, repeat=index)
        records.append(record)
        keys = "mean median p95 p99 main other gpu renderer_draw_triangles_ms swap_window_ms level_draw_1p_ms"
        print(f"{path.name:18} {record['mode']:7}" + "".join(
            f"{record[k]:7.2f}" if record[k] is not None else "    n/a" for k in keys.split()))
    historical = {}
    for variant in builds:
        if variant != name:
            historical[variant] = read(folder(variant) / "results.json")
            if historical[variant][0]["env"] != records[0]["env"]:
                raise ValueError(f"{variant}: historical driver, resolution or race sequence changed")
    save(dest/"results.json", records)
    modes = {r["mode"] for r in records}
    for variant, history in historical.items():
        modes.update(r["mode"] for r in history if r["variant"] == variant)
    for mode in sorted(modes):
        groups = {}
        for variant in builds:
            values = [r["mean"] for r in records if r["mode"] == mode and r["variant"] == variant]
            groups[variant] = values
            old = [r["mean"] for r in historical.get(variant, [])
                   if r["mode"] == mode and r["variant"] == variant]
            if old:
                print(f"{variant} {mode} historical n={len(old)} median {stats.median(old):.2f} ms")
            if values:
                print(f"{variant} {mode} n={len(values)} median of means {stats.median(values):.2f} ms "
                      f"range {min(values):.2f}..{max(values):.2f} SD {stats.pstdev(values):.2f}")
        if mode in ("high", "low"):
            for role, variant in variants.items():
                if role != "candidate":
                    identical = snapshots[variant]["sha256"] == snapshots[name]["sha256"]
                    status = verdict(groups[variant], groups[name], identical)
                    print(f"{mode} vs {role} ({variant}): {'A/A ' if identical else ''}{status}")
        else:
            print(f"{mode}: excluded from speed claims")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("name")
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--init", action="store_true", help="freeze the first baseline of a new comparison chain")
    action.add_argument("--previous", help="previous series, whose fixed baseline is also re-run")
    parser.add_argument("--repeats", type=int, default=6)
    action.add_argument("--report", action="store_true", help="read an existing series without launching the game")
    args = parser.parse_args()
    if not args.report:
        if args.repeats < 3:
            parser.error("at least three independent launches per build required")
        run(args.name, args.previous, args.repeats)
    report(args.name)

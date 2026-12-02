#!/usr/bin/env python3
"""Parallel, zero-retail-asset PlayStation (PS1) build for SCUS_944.26 and overlays."""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import os
import shutil
import sys
import tempfile
import threading
from dataclasses import dataclass
from pathlib import Path
from typing import Any

import disc as ctr_disc
import exe_link as ctr_exe_link
import pipeline as ctr_match
import resident as ctr_resident
from pipeline import MatchError, Toolchain


@dataclass(frozen=True)
class CompileJob:
    config: dict[str, Any]
    source: Path
    output_stem: Path


def compile_signature(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    config: dict[str, Any],
    source: Path,
    pipeline_sha256: str | None = None,
) -> dict[str, Any]:
    """Return a deterministic compile-parameter signature for deduplication and caching."""
    rel = str(source.relative_to(ctr_match.ROOT))
    is_c = source.suffix.lower() == ".c"
    return {
        "source": rel,
        "kind_resident": config["kind"] == "resident",
        "flags": ctr_match.effective_flags(config, rel) if is_c else [],
        "includes": list(config.get("include_directories", [])),
        "forced_includes": list(config.get("forced_includes", [])) if is_c else [],
        "small_data_limit": int(config["small_data_limit"]),
        "assembler": ctr_match.effective_assembler(config, rel) if is_c else "gas",
        "aspsx_version": config.get("aspsx_version", toolchain.default_aspsx_version)
        if is_c
        else "",
        "toolchain_sha256": ctr_match.sha256_json(manifest["toolchain"]),
        "pipeline_sha256": (
            pipeline_sha256
            if pipeline_sha256 is not None
            else ctr_match.pipeline_hash()
        ),
    }


def _atomic_write_text(dest: Path, text: str) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp_name: str | None = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w",
            encoding="utf-8",
            dir=dest.parent,
            prefix=f".{dest.name}.",
            suffix=".tmp",
            delete=False,
        ) as handle:
            tmp_name = handle.name
            handle.write(text)
        os.replace(tmp_name, dest)
    except Exception:
        if tmp_name is not None:
            Path(tmp_name).unlink(missing_ok=True)
        raise


def _atomic_copy(src: Path, dest: Path) -> None:
    dest.parent.mkdir(parents=True, exist_ok=True)
    tmp_name: str | None = None
    try:
        with tempfile.NamedTemporaryFile(
            dir=dest.parent,
            prefix=f".{dest.name}.",
            suffix=".tmp",
            delete=False,
        ) as handle:
            tmp_name = handle.name
        shutil.copy2(src, tmp_name)
        os.replace(tmp_name, dest)
    except Exception:
        if tmp_name is not None:
            Path(tmp_name).unlink(missing_ok=True)
        raise


def _meta_path_for_object(obj_path: Path) -> Path:
    return obj_path.with_suffix(".psx_build.json")


class _MemoizedHasher:
    """Thread-safe per-build SHA-256 cache for shared source/header inputs."""

    def __init__(self) -> None:
        self._lock = threading.Lock()
        self._cache: dict[Path, str] = {}

    def digest(self, path: Path) -> str:
        with self._lock:
            cached = self._cache.get(path)
        if cached is not None:
            return cached
        value = ctr_match.sha256_file(path)
        with self._lock:
            self._cache[path] = value
        return value


def _object_is_fresh(obj_path: Path, sig_hash: str, hasher: _MemoizedHasher) -> bool:
    meta_path = _meta_path_for_object(obj_path)
    if not obj_path.is_file() or not meta_path.is_file():
        return False
    try:
        meta = json.loads(meta_path.read_text())
        if meta.get("signature_sha256") != sig_hash:
            return False
        if meta.get("object_sha256") != ctr_match.sha256_file(obj_path):
            return False
        recorded_inputs = meta.get("inputs")
        if not isinstance(recorded_inputs, dict) or not recorded_inputs:
            return False
        for rel_path, expected_sha in recorded_inputs.items():
            dep_path = ctr_match.repository_path(rel_path)
            if not dep_path.is_file() or hasher.digest(dep_path) != expected_sha:
                return False
        return True
    except (OSError, ValueError, KeyError, TypeError, MatchError):
        return False


def _write_object_meta(
    obj_path: Path, sig_hash: str, dependencies: list[str], hasher: _MemoizedHasher
) -> None:
    inputs: dict[str, str] = {}
    for dep in sorted(set(dependencies)):
        dep_path = ctr_match.repository_path(dep)
        if dep_path.is_file():
            inputs[dep] = hasher.digest(dep_path)
    payload = {
        "signature_sha256": sig_hash,
        "object_sha256": ctr_match.sha256_file(obj_path),
        "inputs": inputs,
    }
    _atomic_write_text(
        _meta_path_for_object(obj_path), json.dumps(payload, indent=2) + "\n"
    )


def _target_output_stem(config: dict[str, Any], source: Path) -> Path:
    rel = source.relative_to(ctr_match.ROOT)
    if config["kind"] == "resident":
        return (
            ctr_match.BUILD
            / "namespaces"
            / config["name"]
            / "sources"
            / rel.with_suffix("")
            / source.name
        )
    return ctr_match.BUILD / "artifacts" / config["name"] / "objects" / rel


def _collect_compile_jobs(
    manifest: dict[str, Any], *, exe_only: bool
) -> tuple[list[dict[str, Any]], list[CompileJob]]:
    overlay_targets: list[dict[str, Any]] = []
    jobs: list[CompileJob] = []
    seen_objects: dict[Path, Path] = {}

    for config in ctr_match.configured_targets(manifest):
        kind = config["kind"]
        if config.get("artifact") == "exe" and kind in ("data", "resident"):
            sources = (
                ctr_resident.namespace_sources(config)
                if kind == "resident"
                else [ctr_match.repository_path(p) for p in ctr_match.source_paths(config)]
            )
        elif not exe_only and kind == "artifact":
            overlay_targets.append(config)
            sources = [
                ctr_match.repository_path(p) for p in ctr_match.source_paths(config)
            ]
        else:
            continue

        for src in sources:
            out_stem = _target_output_stem(config, src)
            obj_path = out_stem.with_suffix(".o")
            prev = seen_objects.get(obj_path)
            if prev is not None:
                if prev != src:
                    raise MatchError(
                        f"conflicting output object path {obj_path}: {prev} vs {src}"
                    )
                continue
            seen_objects[obj_path] = src
            jobs.append(CompileJob(config=config, source=src, output_stem=out_stem))

    return overlay_targets, jobs


def _compile_unique_group(
    toolchain: Toolchain,
    sig_hash: str,
    group: list[CompileJob],
    hasher: _MemoizedHasher,
    *,
    clean: bool,
) -> tuple[bool, int]:
    primary = group[0]
    primary_obj = primary.output_stem.with_suffix(".o")
    rebuilt = False
    if clean or not _object_is_fresh(primary_obj, sig_hash, hasher):
        obj_file, deps = ctr_match.build_object(
            toolchain, primary.config, primary.source, primary.output_stem
        )
        _write_object_meta(obj_file, sig_hash, deps, hasher)
        rebuilt = True
    primary_meta = _meta_path_for_object(primary_obj)
    for sibling in group[1:]:
        sib_obj = sibling.output_stem.with_suffix(".o")
        sib_meta = _meta_path_for_object(sib_obj)
        if not rebuilt and sib_obj.is_file() and sib_meta.is_file():
            if ctr_match.sha256_file(sib_obj) == ctr_match.sha256_file(primary_obj):
                continue
        _atomic_copy(primary_obj, sib_obj)
        if primary_meta.is_file():
            _atomic_copy(primary_meta, sib_meta)
    return rebuilt, len(group)


def _link_overlay_asset_free(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    config: dict[str, Any],
) -> dict[str, Any]:
    artifact = ctr_match.artifact_by_id(manifest, config["artifact"])
    sources = [ctr_match.repository_path(p) for p in ctr_match.source_paths(config)]
    object_files = [
        _target_output_stem(config, src).with_suffix(".o") for src in sources
    ]
    for obj in object_files:
        if not obj.is_file():
            raise MatchError(f"missing compiled overlay object {obj}")

    linker_script = ctr_match.repository_path(config["linker_script"])
    output = ctr_match.BUILD / "artifacts" / config["name"]
    output.mkdir(parents=True, exist_ok=True)
    linked_elf = output / f"{artifact['id']}.elf"
    candidate_bin = output / f"{artifact['id']}.bin"

    symbol_script = output / "retail-symbols.ld"
    ctr_match.write_symbol_script(ctr_match.SYMBOL_FILE, symbol_script)
    link_command = [
        str(toolchain.binutils["ld"]),
        "-T",
        str(linker_script),
        "-o",
        str(linked_elf),
        f"--defsym=__overlay_load_address={artifact['load_address']}",
        *config.get("linker_flags", []),
    ]
    if "overlay_id" in config:
        link_command.append(f"--defsym=__overlay_id={config['overlay_id']}")
    link_command.extend(("-T", str(symbol_script)))
    for symbol, address in config.get("address_aliases", {}).items():
        link_command.append(f"--defsym={symbol}={address}")
    link_command.extend(str(obj) for obj in object_files)
    ctr_match.run_checked(link_command)

    ctr_match.extract_binary_section(
        toolchain, linked_elf, config["output_section"], candidate_bin
    )
    actual = candidate_bin.read_bytes()
    reconstructed = ctr_match.BUILD / "reconstructed" / artifact["path"]
    reconstructed.parent.mkdir(parents=True, exist_ok=True)
    reconstructed.write_bytes(actual)

    actual_sha = ctr_match.sha256_bytes(actual)
    expected_size = int(artifact["size"])
    expected_sha = artifact["sha256"]
    exact = len(actual) == expected_size and actual_sha == expected_sha
    return {
        "id": artifact["id"],
        "name": config["name"],
        "output_path": str(reconstructed.relative_to(ctr_match.ROOT)),
        "expected_size": expected_size,
        "candidate_size": len(actual),
        "expected_sha256": expected_sha,
        "candidate_sha256": actual_sha,
        "exact": exact,
    }


def build_psx(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    *,
    jobs: int | None = None,
    exe_only: bool = False,
    clean: bool = False,
) -> dict[str, Any]:
    """Compile and link SCUS_944.26 (and overlays 221-233) in parallel with zero retail files."""
    if jobs is not None and (isinstance(jobs, bool) or jobs <= 0):
        raise MatchError(f"invalid worker count {jobs!r}; expected a positive integer")
    workers = jobs or max(1, os.cpu_count() or 1)

    overlay_targets, compile_jobs = _collect_compile_jobs(manifest, exe_only=exe_only)

    # Deduplicate identical compile units so shared sources compile once.
    pipe_sha = ctr_match.pipeline_hash()
    groups: dict[str, list[CompileJob]] = {}
    for job in compile_jobs:
        sig_hash = ctr_match.sha256_json(
            compile_signature(manifest, toolchain, job.config, job.source, pipe_sha)
        )
        groups.setdefault(sig_hash, []).append(job)

    compiled_count = 0
    cached_count = 0
    hasher = _MemoizedHasher()
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        futures = {
            pool.submit(
                _compile_unique_group, toolchain, sig_hash, group, hasher, clean=clean
            ): group[0].source
            for sig_hash, group in groups.items()
        }
        for future in concurrent.futures.as_completed(futures):
            rebuilt, _copies = future.result()
            if rebuilt:
                compiled_count += 1
            else:
                cached_count += 1

    # Link SCUS_944.26 with zero retail-file dependency (verifying header + SHA-256).
    exe_result = ctr_exe_link.link_full_exe(
        manifest, toolchain, references=None, skip_build=True, jobs=workers
    )

    # Link all 13 overlays in parallel (verifying each SHA-256 against manifest).
    overlay_results: list[dict[str, Any]] = []
    if overlay_targets:
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            ovl_futures = [
                pool.submit(_link_overlay_asset_free, manifest, toolchain, cfg)
                for cfg in overlay_targets
            ]
            overlay_results = [f.result() for f in ovl_futures]
        overlay_results.sort(key=lambda item: item["id"])

    all_exact = bool(exe_result["exact"]) and all(
        item["exact"] for item in overlay_results
    )
    return {
        "workers": workers,
        "unique_units": len(groups),
        "compiled_units": compiled_count,
        "cached_units": cached_count,
        "exe": exe_result,
        "overlays": overlay_results,
        "exact": all_exact,
    }


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="build-psx.sh",
        description="Build PlayStation SCUS_944.26 and overlays 221-233 directly from source.",
    )
    parser.add_argument("--manifest", default=str(ctr_match.DEFAULT_MANIFEST))
    parser.add_argument("-j", "--jobs", type=int, help="number of parallel compile workers")
    parser.add_argument(
        "--exe-only",
        action="store_true",
        help="build SCUS_944.26 only (skip overlays 221-233)",
    )
    parser.add_argument(
        "--clean",
        action="store_true",
        help="force recompilation of all PSX object files",
    )
    parser.add_argument(
        "--disc",
        nargs="?",
        const="",
        default=None,
        metavar="PATH",
        help="also pack BIGFILe.bIg, ctr-u.bin, and ctr-u.cue using PATH (or default assets/ctr-u.bin)",
    )
    return parser


def run_cli(args: argparse.Namespace) -> int:
    manifest = ctr_match.load_json(Path(args.manifest))
    toolchain = ctr_match.resolve_toolchain(manifest)
    print(f"OK      GCC {toolchain.compiler_banner}: {toolchain.compiler_hashes['gcc'][:12]}")
    print(f"OK      maspsx {toolchain.maspsx_commit[:12]}: {toolchain.maspsx_hashes['maspsx.py'][:12]}")
    print(f"OK      {toolchain.assembler_banner}: {toolchain.binutils_hashes['as'][:12]}")
    if args.exe_only and args.disc is not None:
        raise MatchError("--disc requires overlays and cannot be combined with --exe-only")

    result = build_psx(
        manifest,
        toolchain,
        jobs=args.jobs,
        exe_only=args.exe_only,
        clean=args.clean,
    )
    print(
        f"BUILD   {result['compiled_units']} compiled, {result['cached_units']} cached "
        f"({result['unique_units']} unique units, {result['workers']} workers)"
    )
    exe = result["exe"]
    exe_status = "MATCH" if exe["exact"] else "DIFF"
    print(
        f"{exe_status:<7} exe ({exe['output_path']}): "
        f"{exe['candidate_size']}/{exe['expected_size']} bytes "
        f"{exe['candidate_sha256'][:12]}"
    )
    for ovl in result["overlays"]:
        ovl_status = "MATCH" if ovl["exact"] else "DIFF"
        print(
            f"{ovl_status:<7} {ovl['id']} ({ovl['output_path']}): "
            f"{ovl['candidate_size']}/{ovl['expected_size']} bytes "
            f"{ovl['candidate_sha256'][:12]}"
        )
    if not result["exact"]:
        return 1

    if args.disc is not None:
        disc_override = args.disc if args.disc != "" else None
        references = ctr_match.reference_root(manifest, disc_override)
        bf = ctr_disc.pack_bigfile(manifest, toolchain, references, skip_build=True)
        bf_status = "MATCH" if bf["exact"] else "DIFF"
        print(
            f"{bf_status:<7} bigfile ({bf['output_path']}): "
            f"{bf['candidate_size']}/{bf['expected_size']} bytes "
            f"{bf['candidate_sha256'][:12]}"
        )
        if not bf["exact"]:
            return 1
        disc_res = ctr_disc.pack_disc(manifest, toolchain, references, skip_build=True)
        disc_status = "MATCH" if disc_res["exact"] else "DIFF"
        print(
            f"{disc_status:<7} disc ({disc_res['output_path']}): "
            f"{disc_res['candidate_size']}/{disc_res['expected_size']} bytes "
            f"{disc_res['candidate_sha256'][:12]} "
            f"({disc_res['sector_count']} sectors, {disc_res['accelerator']})"
        )
        if not disc_res["exact"]:
            return 1
        print(f"Build succeeded: {disc_res['output_path']} (+ {disc_res['cue_path']})")
        return 0

    ovl_note = f" (+ {len(result['overlays'])} overlays)" if result["overlays"] else ""
    print(f"Build succeeded: {exe['output_path']}{ovl_note}")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        return run_cli(args)
    except MatchError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())

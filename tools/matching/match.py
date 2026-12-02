#!/usr/bin/env python3
"""Verify and diff PlayStation (PS1 NTSC-U 926) binaries against retail."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path
from typing import Any, Iterable

import disc as ctr_disc
import pipeline as ctr_match
import psx_build as ctr_psx_build
from pipeline import (
    DEFAULT_MANIFEST,
    MatchError,
    Toolchain,
    artifact_by_id,
    binary_comparison,
    diff_disassembly,
    load_json,
    load_symbol_file,
    parse_int,
    reference_root,
    repository_path,
    resolve_reference_artifact,
    resolve_toolchain,
    sha256_file,
    verify_references,
)


def parse_selected(
    manifest: dict[str, Any], values: list[str] | None
) -> set[str] | None:
    if not values:
        return None
    known = {artifact["id"] for artifact in manifest["artifacts"]}
    unknown = sorted(set(values) - known)
    if unknown:
        raise MatchError(f"unknown artifact id(s): {', '.join(unknown)}")
    return set(values)


def print_verification(results: Iterable[dict[str, Any]]) -> bool:
    exact = True
    for result in results:
        if result["errors"]:
            exact = False
            print(f"FAIL    {result['id']}: {'; '.join(result['errors'])}")
        else:
            print(
                f"OK      {result['id']}: {result['actual_size']} bytes "
                f"{result['actual_sha256'][:12]}"
            )
    return exact


def print_toolchain(toolchain: Toolchain) -> None:
    print(f"OK      GCC {toolchain.compiler_banner}: {toolchain.compiler_hashes['gcc'][:12]}")
    print(f"OK      maspsx {toolchain.maspsx_commit[:12]}: {toolchain.maspsx_hashes['maspsx.py'][:12]}")
    print(f"OK      {toolchain.assembler_banner}: {toolchain.binutils_hashes['as'][:12]}")


def cmd_verify(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    selected = parse_selected(manifest, args.artifact)
    results = verify_references(
        manifest,
        reference_root(manifest, args.reference_root),
        selected,
    )
    return 0 if print_verification(results) else 1


def cmd_check(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    print_toolchain(toolchain)
    references = reference_root(manifest, args.reference_root)
    if not print_verification(verify_references(manifest, references)):
        return 1

    result = ctr_psx_build.build_psx(
        manifest, toolchain, jobs=args.jobs, clean=args.clean
    )
    print(
        f"BUILD   {result['compiled_units']} compiled, {result['cached_units']} cached "
        f"({result['unique_units']} unique units, {result['workers']} workers)"
    )

    all_exact = True
    exe = result["exe"]
    exe_art = artifact_by_id(manifest, "exe")
    exe_ref = resolve_reference_artifact(manifest, references, exe_art)
    if exe_ref is None:
        raise MatchError("missing reference EXE")
    exe_cand = ctr_match.ROOT / exe["output_path"]
    exe_cmp = binary_comparison(exe_ref.read_bytes(), exe_cand.read_bytes())
    exe_ok = bool(exe["exact"]) and exe_cmp["exact"]
    all_exact = all_exact and exe_ok
    print(
        f"{'MATCH' if exe_ok else 'DIFF':<7} exe ({exe['output_path']}): "
        f"{exe_cmp['matching_bytes']}/{exe_cmp['expected_size']} bytes "
        f"({exe_cmp['matching_byte_percent']:.2f}%) {exe_cmp['candidate_sha256'][:12]}"
    )

    for ovl in result["overlays"]:
        ovl_art = artifact_by_id(manifest, ovl["id"])
        ovl_ref = resolve_reference_artifact(manifest, references, ovl_art)
        if ovl_ref is None:
            raise MatchError(f"missing reference overlay {ovl['id']}")
        ovl_cand = ctr_match.ROOT / ovl["output_path"]
        ovl_cmp = binary_comparison(ovl_ref.read_bytes(), ovl_cand.read_bytes())
        ovl_ok = bool(ovl["exact"]) and ovl_cmp["exact"]
        all_exact = all_exact and ovl_ok
        print(
            f"{'MATCH' if ovl_ok else 'DIFF':<7} {ovl['id']:<4} ({ovl['output_path']}): "
            f"{ovl_cmp['matching_bytes']}/{ovl_cmp['expected_size']} bytes "
            f"({ovl_cmp['matching_byte_percent']:.2f}%) {ovl_cmp['candidate_sha256'][:12]}"
        )

    total = 1 + len(result["overlays"])
    if all_exact:
        print(f"{total}/{total} PlayStation binaries matched retail byte-for-byte")
    return 0 if all_exact else 1


def _exe_symbol_range(manifest: dict[str, Any], symbol_name: str) -> tuple[int, int]:
    """Resolve (address, size) for a mapped symbol inside SCUS_944.26."""
    exe_art = artifact_by_id(manifest, "exe")
    load_addr = parse_int(exe_art["load_address"])
    image_end = load_addr + parse_int(exe_art["mapped_size"])
    exe_cfg = manifest["exe"]
    layout = load_json(repository_path(exe_cfg["layout_file"]))
    target_sec = f".{symbol_name}"
    for entry in layout["placements"]:
        for _uid, sec in entry["sections"]:
            if sec == target_sec:
                return parse_int(entry["address"]), parse_int(entry["size"])

    syms = load_symbol_file(repository_path(exe_cfg["symbol_file"]))
    if symbol_name not in syms:
        raise MatchError(f"unknown EXE symbol or overlay id {symbol_name!r}")
    addr = syms[symbol_name]
    if addr < load_addr or addr >= image_end:
        raise MatchError(
            f"symbol {symbol_name!r} at 0x{addr:08x} is outside mapped EXE "
            f"0x{load_addr:08x}..0x{image_end:08x} (BSS or overlay)"
        )
    ordered = sorted(set(syms.values()))
    idx = ordered.index(addr)
    end_addr = (
        min(ordered[idx + 1], image_end)
        if idx + 1 < len(ordered)
        else image_end
    )
    return addr, end_addr - addr


def cmd_diff(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    references = reference_root(manifest, args.reference_root)

    target = args.target
    artifact_ids = {a["id"] for a in manifest["artifacts"] if a["kind"] in ("ps-x-exe", "overlay")}

    if target is None:
        # Summarize all differing binaries and differing EXE placements.
        any_diff = False
        for art in manifest["artifacts"]:
            if art["kind"] not in ("ps-x-exe", "overlay"):
                continue
            cand_path = ctr_match.BUILD / "reconstructed" / art["path"]
            if not cand_path.is_file():
                print(f"MISSING {art['id']:<4} ({art['path']}) — run ./build-psx.sh first")
                any_diff = True
                continue
            ref_path = resolve_reference_artifact(manifest, references, art)
            if ref_path is None:
                raise MatchError(f"missing reference artifact {art['id']}")
            cmp_res = binary_comparison(ref_path.read_bytes(), cand_path.read_bytes())
            if cmp_res["exact"]:
                continue
            any_diff = True
            print(
                f"DIFF    {art['id']:<4}: {cmp_res['matching_bytes']}/{cmp_res['expected_size']} bytes "
                f"({cmp_res['matching_byte_percent']:.2f}%)"
            )
            if art["id"] == "exe":
                ref_bytes = ref_path.read_bytes()
                cand_bytes = cand_path.read_bytes()
                load_addr = parse_int(art["load_address"])
                file_off = parse_int(art["mapped_file_offset"])
                layout = load_json(repository_path(manifest["exe"]["layout_file"]))
                for pl in layout["placements"]:
                    vma = parse_int(pl["address"])
                    size = parse_int(pl["size"])
                    off = file_off + (vma - load_addr)
                    if ref_bytes[off : off + size] != cand_bytes[off : off + size]:
                        label = pl["sections"][0][1] if pl["sections"] else pl["kind"]
                        print(f"        0x{vma:08x} ({size} B) {label}")
        if not any_diff:
            print("All 14 PlayStation binaries match retail byte-for-byte (no diffs).")
        return 1 if any_diff else 0

    if target in artifact_ids:
        art = artifact_by_id(manifest, target)
        cand_path = ctr_match.BUILD / "reconstructed" / art["path"]
        if not cand_path.is_file():
            raise MatchError(f"missing reconstructed {target} at {cand_path}; run ./build-psx.sh first")
        ref_path = resolve_reference_artifact(manifest, references, art)
        if ref_path is None:
            raise MatchError(f"missing reference artifact {target}")
        file_off = parse_int(art.get("mapped_file_offset", 0))
        load_addr = parse_int(art["load_address"])
        exp_bytes = ref_path.read_bytes()[file_off:]
        cand_bytes = cand_path.read_bytes()[file_off:]
        diff_text = diff_disassembly(
            toolchain, exp_bytes, cand_bytes, load_addr, f"retail/{target}", f"candidate/{target}"
        )
        if not diff_text:
            print(f"MATCH   {target}: 0 differing instructions")
            return 0
        sys.stdout.write(diff_text)
        return 1

    # Otherwise treat target as an EXE symbol name.
    exe_art = artifact_by_id(manifest, "exe")
    cand_path = ctr_match.BUILD / "reconstructed" / exe_art["path"]
    if not cand_path.is_file():
        raise MatchError(f"missing reconstructed SCUS_944.26 at {cand_path}; run ./build-psx.sh first")
    ref_path = resolve_reference_artifact(manifest, references, exe_art)
    if ref_path is None:
        raise MatchError("missing reference EXE")
    addr, size = _exe_symbol_range(manifest, target)
    file_off = parse_int(exe_art["mapped_file_offset"]) + (addr - parse_int(exe_art["load_address"]))
    exp_slice = ref_path.read_bytes()[file_off : file_off + size]
    cand_slice = cand_path.read_bytes()[file_off : file_off + size]
    diff_text = diff_disassembly(
        toolchain, exp_slice, cand_slice, addr, f"retail/{target}", f"candidate/{target}"
    )
    if not diff_text:
        print(f"MATCH   {target} 0x{addr:08x}: {size}/{size} bytes exact")
        return 0
    sys.stdout.write(diff_text)
    return 1


def reconstructed_output_status(manifest: dict[str, Any]) -> list[dict[str, Any]]:
    """Inspect reconstructed PlayStation outputs (exe, overlays, bigfile, disc)."""
    specs: list[tuple[str, str, int, str]] = []
    artifacts = {a["id"]: a for a in manifest.get("artifacts", [])}
    if "exe" in artifacts:
        exe = artifacts["exe"]
        specs.append(("exe", exe["path"], int(exe["size"]), exe["sha256"]))
    for art in manifest.get("artifacts", []):
        if art.get("kind") == "overlay":
            specs.append((art["id"], art["path"], int(art["size"]), art["sha256"]))
    if manifest.get("target"):
        layout_path = ctr_disc.default_disc_layout_path(manifest)
        if layout_path.is_file():
            try:
                bf = load_json(layout_path).get("bigfile")
            except MatchError:
                bf = None
            if bf and "path" in bf and "size" in bf and "sha256" in bf:
                specs.append(("bigfile", bf["path"], int(bf["size"]), bf["sha256"]))
    if "disc" in artifacts:
        disc = artifacts["disc"]
        specs.append(("disc", disc["path"], int(disc["size"]), disc["sha256"]))

    rows: list[dict[str, Any]] = []
    for name, rel_path, expected_size, expected_sha in specs:
        out_path = ctr_match.BUILD / "reconstructed" / rel_path
        if not out_path.is_file():
            rows.append({"name": name, "status": "MISSING", "detail": "not built"})
            continue
        actual_size = out_path.stat().st_size
        actual_sha = sha256_file(out_path)
        exact = actual_size == expected_size and actual_sha == expected_sha
        rows.append(
            {
                "name": name,
                "status": "MATCH" if exact else "DIFF",
                "detail": f"{actual_size}/{expected_size} bytes {actual_sha[:12]}",
            }
        )
    return rows


def cmd_status(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    print(f"target: {manifest['target']}")
    rows = reconstructed_output_status(manifest)
    for row in rows:
        print(f"{row['status']:<7} {row['name']:<12} {row['detail']}")
    matched = sum(r["status"] == "MATCH" for r in rows)
    print(f"summary: {matched}/{len(rows)} reconstructed outputs match retail")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="match.sh",
        description="CTR byte-matching verification and diff tool; use ./build-psx.sh for normal PS1 builds.",
    )
    parser.add_argument("--manifest", default=str(DEFAULT_MANIFEST))
    subparsers = parser.add_subparsers(dest="command", required=True)

    verify = subparsers.add_parser("verify", help="verify the retail disc/oracle")
    verify.add_argument("--reference-root")
    verify.add_argument("--artifact", action="append")
    verify.set_defaults(func=cmd_verify)

    check = subparsers.add_parser(
        "check", help="build and verify all 14 PlayStation binaries against retail"
    )
    check.add_argument("-j", "--jobs", type=int)
    check.add_argument("--clean", action="store_true")
    check.add_argument("--reference-root")
    check.set_defaults(func=cmd_check)

    diff = subparsers.add_parser(
        "diff", help="show MIPS disassembly diff for a symbol or binary (or list all diffs)"
    )
    diff.add_argument("target", nargs="?", help="EXE function name, 'exe', or overlay id (221-233)")
    diff.add_argument("--reference-root")
    diff.set_defaults(func=cmd_diff)

    status = subparsers.add_parser(
        "status", help="check SHA-256 status of reconstructed EXE, overlays, archive, and disc"
    )
    status.set_defaults(func=cmd_status)

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    try:
        return args.func(args)
    except MatchError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())

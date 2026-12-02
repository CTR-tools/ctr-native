#!/usr/bin/env python3
"""Build, compare, and inspect configured CTR matching targets."""

from __future__ import annotations

import argparse
import json
import sys
import subprocess
from pathlib import Path
from typing import Any, Iterable

import pipeline as ctr_match
from pipeline import (
    BUILD,
    DEFAULT_MANIFEST,
    MatchError,
    Toolchain,
    build_artifact,
    build_probe,
    compare_artifacts,
    configured_targets,
    load_json,
    probe_by_symbol,
    reference_root,
    resolve_toolchain,
    result_is_current,
    result_path,
    sha256_file,
    target_by_name,
    verify_references,
    repository_path,
)
from resident import (
    build_resident,
    discover_function_ranges,
    parse_symbols,
    selected_functions,
)
from exe_link import link_full_exe
from disc_pack import default_disc_layout_path, pack_bigfile, pack_disc
from psx_build import build_psx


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


def print_comparison(results: Iterable[dict[str, Any]]) -> bool:
    exact = True
    for result in results:
        if result["exact"]:
            print(
                f"MATCH   {result['id']}: {result['candidate_size']} bytes "
                f"{result['candidate_sha256'][:12]}"
            )
        else:
            exact = False
            detail = result.get("error")
            if detail is None:
                detail = (
                    "first difference at "
                    f"{result.get('first_difference_location', 'unknown')}; "
                    f"candidate size {result['candidate_size']}, "
                    f"expected {result['expected_size']}"
                )
            print(f"DIFF    {result['id']}: {detail}")
    return exact


def parse_selected(
    manifest: dict[str, Any], values: list[str] | None
) -> set[str] | None:
    if not values:
        return None
    selected = set(values)
    known = {artifact["id"] for artifact in manifest["artifacts"]}
    if unknown := selected - known:
        raise MatchError(f"unknown artifact(s): {', '.join(sorted(unknown))}")
    return selected


def print_toolchain(toolchain: Toolchain) -> None:
    print(
        f"OK      GCC {toolchain.compiler_banner}: "
        f"{toolchain.compiler_hashes['gcc'][:12]}"
    )
    print(
        f"OK      maspsx {toolchain.maspsx_commit[:12]}: "
        f"{toolchain.maspsx_hashes['maspsx.py'][:12]}"
    )
    print(
        f"OK      {toolchain.assembler_banner}: {toolchain.binutils_hashes['as'][:12]}"
    )


def cmd_toolchain(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    print_toolchain(resolve_toolchain(manifest))
    return 0


def cmd_verify(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    results = verify_references(
        manifest,
        reference_root(manifest, args.reference_root),
        parse_selected(manifest, args.artifact),
    )
    return 0 if print_verification(results) else 1


def cmd_compare(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    results = compare_artifacts(
        manifest,
        reference_root(manifest, args.reference_root),
        Path(args.candidate_root).expanduser().resolve(),
        parse_selected(manifest, args.artifact),
    )
    if args.report:
        report = Path(args.report)
        report.parent.mkdir(parents=True, exist_ok=True)
        report.write_text(json.dumps(results, indent=2) + "\n")
    return 0 if print_comparison(results) else 1


def print_artifact_result(result: dict[str, Any]) -> bool:
    status = "MATCH" if result["exact"] else "DIFF"
    print(
        f"{status:<7} {result['name']} ({result['scope']}): "
        f"{result['candidate_size']}/{result['expected_size']} bytes; "
        f"{result['matching_bytes']} bytes equal at the same offsets "
        f"({result['matching_byte_percent']:.2f}%)"
    )
    if not result["exact"]:
        print(f"        first difference: {result['first_mismatch_location']}")
    for item in result["ranges"]:
        detail = f"{item['matching_bytes']}/{item['size']} bytes"
        if item["kind"] == "code":
            detail += f", {item['matching_words']}/{item['total_words']} words"
        if item["placement_delta"]:
            detail += f", placement {item['placement_delta']:+#x}"
        print(f"        {item['name']}: {detail}")
        if not item["exact"] and item.get("objdump_diff"):
            print(f"        objdump diff: {item['objdump_diff']}")
    if result.get("objdump_diff"):
        print(f"        objdump diff: {result['objdump_diff']}")
    return bool(result["exact"])


def build_target(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    config: dict[str, Any],
    references: Path,
    functions: list[str] | None = None,
) -> dict[str, Any]:
    if functions and config["kind"] != "resident":
        raise MatchError(
            "--function selects resident functions; other targets build as a whole"
        )
    if config["kind"] == "resident":
        result = build_resident(manifest, toolchain, config, references, functions)
        print(
            f"{config['name']}: {result['exact_function_count']}/{result['selected_function_count']} function ranges exact"
        )
    elif config["kind"] in ("artifact", "data"):
        result = build_artifact(manifest, toolchain, config, references)
        print_artifact_result(result)
    else:
        result = build_probe(
            manifest,
            toolchain,
            config,
            config.get("aspsx_version", toolchain.default_aspsx_version),
            references,
        )
        status = "MATCH" if result["exact"] else "DIFF"
        print(
            f"{status:<7} {config['name']}: extracted function, {result['candidate_size']}/{result['expected_size']} bytes"
        )
    return result


def cmd_check(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    targets = (
        [target_by_name(manifest, name) for name in args.targets]
        if args.targets
        else configured_targets(manifest)
    )
    toolchain = resolve_toolchain(manifest)
    print_toolchain(toolchain)
    references = reference_root(manifest, args.reference_root)
    if not print_verification(verify_references(manifest, references)):
        return 1
    exact = 0
    for config in targets:
        try:
            result = build_target(manifest, toolchain, config, references)
            exact += int(result["exact"])
        except MatchError as exc:
            print(f"ERROR   {config['name']}: {exc}")
    print(f"{exact}/{len(targets)} configured targets matched at their declared scope")
    return 0 if exact == len(targets) else 1


def cmd_build(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    config = target_by_name(manifest, args.target)
    if args.inventory_only:
        if config["kind"] != "resident":
            raise MatchError("--inventory-only requires a resident target")
        functions = discover_function_ranges(
            config, parse_symbols(repository_path(config["symbol_file"]))
        )
        for function in selected_functions(functions, args.function):
            print(
                f"{function.name:<48} 0x{function.address:08x} 0x{function.size:x} {function.source}"
            )
        return 0
    toolchain = resolve_toolchain(manifest)
    print_toolchain(toolchain)
    references = reference_root(manifest, args.reference_root)
    artifact = config.get("artifact", config.get("region"))
    if not print_verification(verify_references(manifest, references, {artifact})):
        return 1
    result = build_target(manifest, toolchain, config, references, args.function)
    return 0 if result.get("selected_exact", result["exact"]) else 1


def cmd_probe(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    probe = probe_by_symbol(manifest, args.symbol)
    aspsx_version = args.aspsx_version or toolchain.default_aspsx_version
    result = build_probe(
        manifest,
        toolchain,
        probe,
        aspsx_version,
        reference_root(manifest, args.reference_root),
        args.optimization,
    )
    status = "MATCH" if result["exact"] else "DIFF"
    print(
        f"{status:<7} {result['symbol']} {result['address']}: "
        f"{result['candidate_size']}/{result['expected_size']} bytes; "
        f"GCC {result['compiler']}, ASPSX {result['aspsx_version']}"
    )
    if not result["exact"] and result["first_mismatch_offsets"]:
        offsets = ", ".join(
            f"0x{value:x}" for value in result["first_mismatch_offsets"]
        )
        print(f"        first mismatch offsets: {offsets}")
    return 0 if result["exact"] else 1


def cmd_matrix(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    probe = probe_by_symbol(manifest, args.symbol)
    compiler = toolchain.compiler_version
    references = reference_root(manifest, args.reference_root)

    matrix_results: list[dict[str, Any]] = []
    matches = 0
    total = 0
    optimizations: list[str | None]
    if args.all_optimizations:
        optimizations = ["0", "1", "2", "3"]
    elif args.optimization:
        optimizations = args.optimization
    else:
        optimizations = [None]

    for aspsx_version in probe["aspsx_versions"]:
        for optimization in optimizations:
            total += 1
            try:
                result = build_probe(
                    manifest,
                    toolchain,
                    probe,
                    aspsx_version,
                    references,
                    optimization,
                )
            except MatchError as exc:
                result = {
                    "compiler": compiler,
                    "aspsx_version": aspsx_version,
                    "optimization": optimization,
                    "exact": False,
                    "error": str(exc),
                }
                matrix_results.append(result)
                opt_label = (
                    f"O{optimization}" if optimization is not None else "default"
                )
                print(
                    f"ERROR   GCC {compiler:<7} {opt_label:<7} "
                    f"ASPSX {aspsx_version}: compile failed"
                )
                continue
            matrix_results.append(result)
            matches += int(result["exact"])
            status = "MATCH" if result["exact"] else "DIFF"
            opt_label = f"O{optimization}" if optimization is not None else "default"
            print(f"{status:<7} GCC {compiler:<7} {opt_label:<7} ASPSX {aspsx_version}")
    matrix_report = BUILD / "matrices" / f"{probe['symbol']}.json"
    matrix_report.parent.mkdir(parents=True, exist_ok=True)
    matrix_report.write_text(json.dumps(matrix_results, indent=2) + "\n")
    print(f"{matches}/{total} matrix entries matched")
    return 0


def cmd_build_psx(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    print_toolchain(toolchain)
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
        references = reference_root(manifest, disc_override)
        bf = pack_bigfile(manifest, toolchain, references, skip_build=True)
        bf_status = "MATCH" if bf["exact"] else "DIFF"
        print(
            f"{bf_status:<7} bigfile ({bf['output_path']}): "
            f"{bf['candidate_size']}/{bf['expected_size']} bytes "
            f"{bf['candidate_sha256'][:12]}"
        )
        if not bf["exact"]:
            return 1
        disc = pack_disc(manifest, toolchain, references, skip_build=True)
        disc_status = "MATCH" if disc["exact"] else "DIFF"
        print(
            f"{disc_status:<7} disc ({disc['output_path']}): "
            f"{disc['candidate_size']}/{disc['expected_size']} bytes "
            f"{disc['candidate_sha256'][:12]} "
            f"({disc['sector_count']} sectors, {disc['accelerator']})"
        )
        if not disc["exact"]:
            return 1

    ovl_note = f" (+ {len(result['overlays'])} overlays)" if result["overlays"] else ""
    print(f"Build succeeded: {exe['output_path']}{ovl_note}")
    return 0


def cmd_link_exe(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    print_toolchain(toolchain)
    references = reference_root(manifest, args.reference_root)
    if not print_verification(verify_references(manifest, references, {"exe"})):
        return 1
    result = link_full_exe(
        manifest, toolchain, references, skip_build=args.skip_build
    )
    status = "MATCH" if result["exact"] else "DIFF"
    print(
        f"{status:<7} exe ({result['output_path']}): "
        f"{result['candidate_size']}/{result['expected_size']} bytes "
        f"{result['candidate_sha256'][:12]} "
        f"({result['object_count']} objects, {result['placement_count']} placements)"
    )
    if not result["exact"] and result.get("first_mismatch_offsets"):
        offsets = ", ".join(f"0x{off:x}" for off in result["first_mismatch_offsets"][:8])
        print(f"        first mismatch offsets: {offsets}")
    return 0 if result["exact"] else 1


def cmd_pack_bigfile(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = None if args.skip_build else resolve_toolchain(manifest)
    if toolchain is not None:
        print_toolchain(toolchain)
    references = reference_root(manifest, args.reference_root)
    overlay_ids = {
        a["id"] for a in manifest["artifacts"] if a["kind"] == "overlay"
    }
    if not print_verification(verify_references(manifest, references, overlay_ids)):
        return 1
    result = pack_bigfile(
        manifest, toolchain, references, skip_build=args.skip_build
    )
    status = "MATCH" if result["exact"] else "DIFF"
    print(
        f"{status:<7} bigfile ({result['output_path']}): "
        f"{result['candidate_size']}/{result['expected_size']} bytes "
        f"{result['candidate_sha256'][:12]} "
        f"({result['entry_count']} entries, {result['reconstructed_overlays']} reconstructed overlays)"
    )
    return 0 if result["exact"] else 1


def cmd_pack_disc(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = None if args.skip_build else resolve_toolchain(manifest)
    if toolchain is not None:
        print_toolchain(toolchain)
    references = reference_root(manifest, args.reference_root)
    if not print_verification(verify_references(manifest, references)):
        return 1
    result = pack_disc(
        manifest, toolchain, references, skip_build=args.skip_build
    )
    status = "MATCH" if result["exact"] else "DIFF"
    print(
        f"{status:<7} disc ({result['output_path']}): "
        f"{result['candidate_size']}/{result['expected_size']} bytes "
        f"{result['candidate_sha256'][:12]} "
        f"({result['sector_count']} sectors, {result['accelerator']})"
    )
    return 0 if result["exact"] else 1


def reconstructed_output_status(manifest: dict[str, Any]) -> list[dict[str, Any]]:
    """Inspect reconstructed whole-image outputs (exe, bigfile, disc) against manifest oracles."""
    artifacts = {a["id"]: a for a in manifest.get("artifacts", [])}
    specs: list[tuple[str, str, int, str]] = []
    if "exe" in artifacts:
        exe = artifacts["exe"]
        specs.append(("exe", exe["path"], int(exe["size"]), exe["sha256"]))
    if manifest.get("target"):
        layout_path = default_disc_layout_path(manifest)
        if layout_path.is_file():
            try:
                bf = load_json(layout_path).get("bigfile")
            except MatchError:
                bf = None
            if bf and "path" in bf and "size" in bf and "sha256" in bf:
                specs.append(
                    ("bigfile", bf["path"], int(bf["size"]), bf["sha256"])
                )
    if "disc" in artifacts:
        disc = artifacts["disc"]
        specs.append(("disc", disc["path"], int(disc["size"]), disc["sha256"]))

    rows: list[dict[str, Any]] = []
    for name, rel_path, expected_size, expected_sha in specs:
        out_path = ctr_match.BUILD / "reconstructed" / rel_path
        if not out_path.is_file():
            rows.append(
                {
                    "name": name,
                    "status": "MISSING",
                    "detail": "not built",
                }
            )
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
    ref_override = getattr(args, "reference_root", None)
    references = reference_root(manifest, ref_override) if ref_override else None
    print(f"target: {manifest['target']}")
    for config in configured_targets(manifest):
        path = result_path(manifest, config)
        try:
            result = load_json(path)
            current = (
                result_is_current(manifest, config, result, references)
                if references is not None
                else result_is_current(manifest, config, result)
            )
        except MatchError:
            current = False
        if not current:
            status = "STALE" if path.is_file() else "MISSING"
            detail = "rebuild required"
        elif config["kind"] == "resident" and not result["complete"]:
            status = "PARTIAL"
            detail = f"{result['exact_function_count']}/{result['function_count']} function ranges proven"
        else:
            status = "MATCH" if result["exact"] else "DIFF"
            detail = result["scope"]
            if config["kind"] == "resident":
                detail += (
                    f" ({result['exact_function_count']}/{result['function_count']})"
                )
        print(f"{status:<7} {config['name']:<32} {detail}")
    reconstructed_rows = reconstructed_output_status(manifest)
    if reconstructed_rows:
        print("reconstructed outputs:")
        for row in reconstructed_rows:
            print(f"{row['status']:<7} {row['name']:<32} {row['detail']}")
    print(
        "Function ranges do not prove a complete EXE; complete artifacts do not prove a reconstructed disc."
    )
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description="CTR byte-matching pipeline; exact bytes are the acceptance oracle."
    )
    parser.add_argument("--manifest", default=str(DEFAULT_MANIFEST))
    subparsers = parser.add_subparsers(dest="command", required=True)

    toolchain = subparsers.add_parser(
        "toolchain", help="verify the vendored matching tools"
    )
    toolchain.set_defaults(func=cmd_toolchain)

    verify = subparsers.add_parser("verify", help="verify the retail oracle")
    verify.add_argument("--reference-root")
    verify.add_argument("--artifact", action="append")
    verify.set_defaults(func=cmd_verify)

    compare = subparsers.add_parser(
        "compare", help="compare reconstructed artifacts with retail"
    )
    compare.add_argument("candidate_root")
    compare.add_argument("--reference-root")
    compare.add_argument("--artifact", action="append")
    compare.add_argument("--report")
    compare.set_defaults(func=cmd_compare)

    check = subparsers.add_parser(
        "check", help="verify the toolchain, retail inputs, and source corpus"
    )
    check.add_argument(
        "targets",
        nargs="*",
        help="optional target names; default: all configured targets",
    )
    check.add_argument("--reference-root")
    check.set_defaults(func=cmd_check)

    probe = subparsers.add_parser(
        "probe", help="compile one source probe and compare its retail bytes"
    )
    probe.add_argument("symbol")
    probe.add_argument("--aspsx-version")
    probe.add_argument("--reference-root")
    probe.add_argument("--optimization", choices=("0", "1", "2", "3"))
    probe.set_defaults(func=cmd_probe)

    build = subparsers.add_parser(
        "build",
        aliases=["artifact", "namespace"],
        help="build and compare a configured target",
    )
    build.add_argument("target")
    build.add_argument("--reference-root")
    build.add_argument("--function", action="append")
    build.add_argument("--inventory-only", action="store_true")
    build.set_defaults(func=cmd_build)

    matrix = subparsers.add_parser(
        "matrix", help="run an ASPSX/optimization matrix with vendored GCC"
    )
    matrix.add_argument("symbol")
    matrix.add_argument("--reference-root")
    matrix.add_argument("--optimization", action="append", choices=("0", "1", "2", "3"))
    matrix.add_argument("--all-optimizations", action="store_true")
    matrix.set_defaults(func=cmd_matrix)

    psx = subparsers.add_parser(
        "build-psx",
        help="compile and link SCUS_944.26 and overlays in parallel with zero retail files",
    )
    psx.add_argument("-j", "--jobs", type=int, help="number of parallel compile workers")
    psx.add_argument(
        "--exe-only",
        action="store_true",
        help="build SCUS_944.26 only (skip overlays 221-233)",
    )
    psx.add_argument(
        "--clean",
        action="store_true",
        help="force recompilation of all PSX object files",
    )
    psx.add_argument(
        "--disc",
        nargs="?",
        const="",
        default=None,
        metavar="PATH",
        help="also pack BIGFILe.bIg and ctr-u.bin using PATH (or default assets/ctr-u.bin)",
    )
    psx.set_defaults(func=cmd_build_psx)

    link_exe = subparsers.add_parser(
        "link-exe",
        help="jointly link all EXE objects into SCUS_944.26 and verify exact SHA-256",
    )
    link_exe.add_argument("--reference-root")
    link_exe.add_argument(
        "--skip-build",
        action="store_true",
        help="reuse already-compiled objects without re-running prerequisite checks",
    )
    link_exe.set_defaults(func=cmd_link_exe)

    pack_bf = subparsers.add_parser(
        "pack-bigfile",
        help="pack BIGFILe.bIg with reconstructed overlays and verify exact SHA-256",
    )
    pack_bf.add_argument("--reference-root")
    pack_bf.add_argument(
        "--skip-build",
        action="store_true",
        help="reuse already-reconstructed overlays (still verifying their SHA-256)",
    )
    pack_bf.set_defaults(func=cmd_pack_bigfile)

    pack_d = subparsers.add_parser(
        "pack-disc",
        help="pack the complete PlayStation CD-ROM XA image (ctr-u.bin) and verify exact SHA-256",
    )
    pack_d.add_argument("--reference-root")
    pack_d.add_argument(
        "--skip-build",
        action="store_true",
        help="reuse already-reconstructed EXE and BIGFILE (still verifying their SHA-256)",
    )
    pack_d.set_defaults(func=cmd_pack_disc)

    status = subparsers.add_parser(
        "status", help="show evidence without upgrading unproven progress"
    )
    status.add_argument("--reference-root")
    status.set_defaults(func=cmd_status)

    return parser


def main() -> int:
    try:
        args = build_parser().parse_args()
        return args.func(args)
    except MatchError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2
    except subprocess.CalledProcessError as exc:
        print(f"ERROR: command failed with exit code {exc.returncode}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())

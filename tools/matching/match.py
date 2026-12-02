#!/usr/bin/env python3
"""Verify and debug byte-matching CTR NTSC-U 926 targets."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path
from typing import Any, Iterable

import disc as ctr_disc
import pipeline as ctr_match
from pipeline import (
    DEFAULT_MANIFEST,
    MatchError,
    Toolchain,
    build_artifact,
    configured_targets,
    load_json,
    reference_root,
    resolve_toolchain,
    result_is_current,
    result_path,
    sha256_file,
    target_by_name,
    verify_references,
)
from resident import build_resident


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
    else:
        result = build_artifact(manifest, toolchain, config, references)
        print_artifact_result(result)
    return result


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
    targets = (
        [target_by_name(manifest, name) for name in args.targets]
        if args.targets
        else configured_targets(manifest)
    )
    all_exact = True
    for config in targets:
        result = build_target(manifest, toolchain, config, references)
        all_exact = all_exact and bool(result["exact"])
    matched = len(targets) if all_exact else None
    if matched is not None:
        print(f"{matched}/{len(targets)} configured targets matched at their declared scope")
    return 0 if all_exact else 1


def cmd_build(args: argparse.Namespace) -> int:
    manifest = load_json(Path(args.manifest))
    toolchain = resolve_toolchain(manifest)
    print_toolchain(toolchain)
    config = target_by_name(manifest, args.target)
    artifact = config["artifact"]
    references = reference_root(manifest, args.reference_root)
    if not print_verification(verify_references(manifest, references, {artifact})):
        return 1
    result = build_target(manifest, toolchain, config, references, args.function)
    if args.function and config["kind"] == "resident":
        return 0 if result["selected_exact"] else 1
    return 0 if result["exact"] else 1


def reconstructed_output_status(manifest: dict[str, Any]) -> list[dict[str, Any]]:
    """Inspect reconstructed whole-image outputs (exe, bigfile, disc) against manifest oracles."""
    artifacts = {a["id"]: a for a in manifest.get("artifacts", [])}
    specs: list[tuple[str, str, int, str]] = []
    if "exe" in artifacts:
        exe = artifacts["exe"]
        specs.append(("exe", exe["path"], int(exe["size"]), exe["sha256"]))
    if manifest.get("target"):
        layout_path = ctr_disc.default_disc_layout_path(manifest)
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
    show_all = bool(getattr(args, "all", False))
    references = reference_root(manifest, ref_override) if ref_override else None
    print(f"target: {manifest['target']}")

    targets = configured_targets(manifest)
    counts: dict[str, int] = {"MATCH": 0, "PARTIAL": 0, "DIFF": 0, "STALE": 0, "MISSING": 0}
    rows: list[tuple[str, str, str]] = []
    for config in targets:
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
        counts[status] += 1
        rows.append((status, config["name"], detail))

    if show_all:
        for status, name, detail in rows:
            print(f"{status:<7} {name:<32} {detail}")
    else:
        for status, name, detail in rows:
            if status in ("DIFF", "PARTIAL"):
                print(f"{status:<7} {name:<32} {detail}")
        summary = f"targets: {counts['MATCH']}/{len(targets)} exact"
        extras = [
            f"{counts[k]} {k}"
            for k in ("PARTIAL", "DIFF", "STALE", "MISSING")
            if counts[k]
        ]
        if extras:
            summary += f" ({', '.join(extras)})"
        print(summary)

    reconstructed_rows = reconstructed_output_status(manifest)
    if reconstructed_rows:
        print("reconstructed outputs:")
        for row in reconstructed_rows:
            print(f"{row['status']:<7} {row['name']:<32} {row['detail']}")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="match.sh",
        description="CTR byte-matching diagnostics; use ./build-psx.sh for normal PS1 builds.",
    )
    parser.add_argument("--manifest", default=str(DEFAULT_MANIFEST))
    subparsers = parser.add_subparsers(dest="command", required=True)

    verify = subparsers.add_parser("verify", help="verify the retail disc/oracle")
    verify.add_argument("--reference-root")
    verify.add_argument("--artifact", action="append")
    verify.set_defaults(func=cmd_verify)

    check = subparsers.add_parser(
        "check", help="build and verify configured targets against retail"
    )
    check.add_argument("targets", nargs="*")
    check.add_argument("--reference-root")
    check.set_defaults(func=cmd_check)

    build = subparsers.add_parser(
        "build", help="build one target (or one resident function) with objdump diff"
    )
    build.add_argument("target")
    build.add_argument("--function", action="append")
    build.add_argument("--reference-root")
    build.set_defaults(func=cmd_build)

    status = subparsers.add_parser(
        "status", help="summarize matching target and reconstructed output status"
    )
    status.add_argument("--all", action="store_true", help="list every configured target")
    status.add_argument("--reference-root")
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

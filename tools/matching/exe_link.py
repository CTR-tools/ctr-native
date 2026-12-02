"""Jointly link all compiled EXE objects into SCUS_944.26 from exe_layout.json."""

from __future__ import annotations

import concurrent.futures
import json
import os
import re
import struct
from pathlib import Path
from typing import Any

import pipeline as ctr_match
from pipeline import MatchError, Toolchain, parse_int

PSX_EXE_MAGIC = b"PS-X EXE"
PSX_EXE_HEADER_SIZE = 0x800
PSX_EXE_REGION_OFFSET = 0x4C
DEFAULT_NORTH_AMERICA_MARKER = (
    "Sony Computer Entertainment Inc. for North America area"
)


def build_psx_exe_header(artifact: dict[str, Any], body_size: int) -> bytes:
    header_meta = artifact["header"]
    load_address = parse_int(artifact["load_address"])
    mapped_offset = parse_int(artifact["mapped_file_offset"])
    mapped_size = parse_int(artifact["mapped_size"])
    if mapped_offset != PSX_EXE_HEADER_SIZE:
        raise MatchError(
            f"unsupported PS-X EXE header size 0x{mapped_offset:x} (expected 0x{PSX_EXE_HEADER_SIZE:x})"
        )
    if body_size != mapped_size:
        raise MatchError(
            f"linked EXE body size 0x{body_size:x} does not match manifest mapped_size 0x{mapped_size:x}"
        )
    entrypoint = parse_int(header_meta["entrypoint"])
    global_pointer = parse_int(header_meta["global_pointer"])
    stack_pointer = parse_int(header_meta["stack_pointer"])
    marker = header_meta.get("region_marker", DEFAULT_NORTH_AMERICA_MARKER).encode(
        "ascii"
    )
    if PSX_EXE_REGION_OFFSET + len(marker) > PSX_EXE_HEADER_SIZE:
        raise MatchError("PS-X EXE region marker exceeds header size")

    header = bytearray(PSX_EXE_HEADER_SIZE)
    header[0 : len(PSX_EXE_MAGIC)] = PSX_EXE_MAGIC
    struct.pack_into(
        "<10I",
        header,
        0x10,
        entrypoint,
        global_pointer,
        load_address,
        body_size,
        0,
        0,
        0,
        0,
        stack_pointer,
        0,
    )
    header[PSX_EXE_REGION_OFFSET : PSX_EXE_REGION_OFFSET + len(marker)] = marker
    return bytes(header)


def unit_output_stem(unit: dict[str, Any]) -> Path:
    """Return the canonical build output stem for an EXE compile unit."""
    rel = Path(unit["source"]).with_suffix("")
    uid = unit["id"]
    if "#" in uid:
        suffix = uid.split("#", 1)[1]
        return ctr_match.BUILD / "exe_objects" / rel.parent / f"{rel.name}__v{suffix}"
    return ctr_match.BUILD / "exe_objects" / rel


def _obj_global_definitions(objdump: Path, obj_path: Path) -> dict[str, str]:
    stdout = ctr_match.command_output([str(objdump), "-t", str(obj_path)])
    defs: dict[str, str] = {}
    for line in stdout.splitlines():
        match = re.match(
            r"^[0-9a-f]{8} (.{7}) (\S+)\s+[0-9a-f]+\s+(?:\.\S+\s+)?(\S+)\s*$",
            line,
        )
        if not match:
            continue
        flags, section, symbol = match.group(1), match.group(2), match.group(3)
        if flags[0] == "g" and flags[1] != "w" and section not in ("*UND*", "*ABS*"):
            defs[symbol] = section
    return defs


def validate_placements(
    placements: list[tuple[int, int, list[tuple[Path, str]], str]],
    load_address: int,
    mapped_size: int,
) -> None:
    """Validate that every placement is non-empty, within the mapped image, and disjoint."""
    image_end = load_address + mapped_size
    for vma, size, _pairs, kind in placements:
        if size <= 0:
            raise MatchError(
                f"invalid non-positive EXE placement size {size} ({kind}) at 0x{vma:08x}"
            )
        if vma < load_address or vma + size > image_end:
            raise MatchError(
                f"EXE placement 0x{vma:08x}..0x{vma + size:08x} ({kind}) "
                f"outside mapped image 0x{load_address:08x}..0x{image_end:08x}"
            )
    ordered = sorted(placements, key=lambda item: item[0])
    for idx in range(len(ordered) - 1):
        v1, s1, _, k1 = ordered[idx]
        v2, s2, _, k2 = ordered[idx + 1]
        if v1 + s1 > v2:
            raise MatchError(
                f"overlapping EXE placements: 0x{v1:08x}..0x{v1 + s1:08x} ({k1}) "
                f"vs 0x{v2:08x}..0x{v2 + s2:08x} ({k2})"
            )


def load_provided_symbols(exe_cfg: dict[str, Any]) -> dict[str, int]:
    """Load symbol-to-address bindings from syms926.txt and exe_extra_syms.txt."""
    base = ctr_match.load_symbol_file(ctr_match.repository_path(exe_cfg["symbol_file"]))
    extra_file = exe_cfg.get("extra_symbols_file")
    if extra_file:
        extra = ctr_match.load_symbol_file(ctr_match.repository_path(extra_file))
        for sym, addr in extra.items():
            if sym in base and base[sym] != addr:
                raise MatchError(
                    f"conflicting address for symbol {sym!r}: "
                    f"0x{base[sym]:08x} vs 0x{addr:08x}"
                )
            base[sym] = addr
    if "sdata_static" in base:
        base.setdefault("_gp", base["sdata_static"])
    return base


def link_full_exe(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    references: Path | None = None,
    *,
    jobs: int | None = None,
) -> dict[str, Any]:
    """Jointly link all compiled EXE objects into SCUS_944.26 and verify header + SHA-256."""
    exe_artifact = ctr_match.artifact_by_id(manifest, "exe")
    exe_cfg = manifest["exe"]
    load_address = parse_int(exe_artifact["load_address"])
    mapped_size = parse_int(exe_artifact["mapped_size"])

    units = ctr_match.resolve_exe_units(manifest)
    unit_objs: dict[str, Path] = {}
    for unit in units:
        obj_path = unit_output_stem(unit).with_suffix(".o")
        if not obj_path.is_file():
            raise MatchError(
                f"missing compiled EXE object {obj_path} for unit {unit['id']!r}; run ./build-psx.sh"
            )
        unit_objs[unit["id"]] = obj_path

    layout = ctr_match.load_json(ctr_match.repository_path(exe_cfg["layout_file"]))
    placements: list[tuple[int, int, list[tuple[Path, str]], str]] = []
    for entry in layout["placements"]:
        vma = parse_int(entry["address"])
        size = parse_int(entry["size"])
        kind = entry["kind"]
        pairs: list[tuple[Path, str]] = []
        for uid, sec in entry["sections"]:
            if uid not in unit_objs:
                raise MatchError(f"exe_layout.json references unknown unit {uid!r}")
            pairs.append((unit_objs[uid], sec))
        placements.append((vma, size, pairs, kind))

    bss_placements: list[tuple[int, int, Path, str]] = []
    for entry in layout.get("bss", []):
        uid = entry["unit"]
        if uid not in unit_objs:
            raise MatchError(f"exe_layout.json bss references unknown unit {uid!r}")
        bss_placements.append(
            (parse_int(entry["address"]), parse_int(entry["size"]), unit_objs[uid], entry["section"])
        )

    placements.sort(key=lambda item: item[0])
    validate_placements(placements, load_address, mapped_size)

    work = ctr_match.BUILD / "exe_link"
    trim_dir = work / "weakened_objects"
    trim_dir.mkdir(parents=True, exist_ok=True)
    for stale in trim_dir.glob("*.o"):
        stale.unlink()

    objdump = toolchain.binutils["objdump"]
    ld_bin = toolchain.binutils["ld"]
    objcopy = toolchain.binutils["objcopy"]

    # Track kept sections per object and weaken symbols in discarded sections
    # of objects that share a multi-variant source file.
    obj_kept_secs: dict[Path, set[str]] = {}
    for _, _, pairs, _ in placements:
        for obj, sec in pairs:
            obj_kept_secs.setdefault(obj, set()).add(sec)
    for _, _, obj, sec in bss_placements:
        obj_kept_secs.setdefault(obj, set()).add(sec)

    workers = jobs if (jobs is not None and jobs > 0) else max(1, os.cpu_count() or 1)
    kept_objs = sorted(obj_kept_secs, key=str)
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        gmaps = list(pool.map(lambda o: _obj_global_definitions(objdump, o), kept_objs))

    raw_defs: dict[str, list[tuple[Path, str]]] = {}
    obj_gmap: dict[Path, dict[str, str]] = {}
    for obj, gmap in zip(kept_objs, gmaps):
        obj_gmap[obj] = gmap
        for sym, sec in gmap.items():
            raw_defs.setdefault(sym, []).append((obj, sec))

    objs_with_dups = {
        obj for lst in raw_defs.values() if len(lst) > 1 for obj, _ in lst
    }
    obj_map: dict[Path, Path] = {}
    for idx, (obj, keep_set) in enumerate(
        sorted(obj_kept_secs.items(), key=lambda kv: str(kv[0]))
    ):
        if obj in objs_with_dups:
            weaken = sorted(
                sym for sym, sec in obj_gmap[obj].items() if sec not in keep_set
            )
            if weaken:
                out_obj = trim_dir / f"u{idx:03d}_{obj.name}"
                cmd = [str(objcopy)]
                for sym in weaken:
                    cmd.extend(["--weaken-symbol", sym])
                cmd.extend([str(obj), str(out_obj)])
                ctr_match.run_checked(cmd)
                obj_map[obj] = out_obj
                continue
        obj_map[obj] = obj

    rewritten = [obj for obj, linked in obj_map.items() if linked != obj]
    rewritten_gmaps: dict[Path, dict[str, str]] = {}
    if rewritten:
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            for obj, gmap in zip(
                rewritten,
                pool.map(lambda o: _obj_global_definitions(objdump, obj_map[o]), rewritten),
            ):
                rewritten_gmaps[obj] = gmap

    strong_defs: dict[str, list[tuple[Path, str]]] = {}
    for obj in kept_objs:
        linked_obj = obj_map[obj]
        gmap = rewritten_gmaps.get(obj, obj_gmap[obj])
        for sym, sec in gmap.items():
            strong_defs.setdefault(sym, []).append((linked_obj, sec))
    dup_strong = {sym: lst for sym, lst in strong_defs.items() if len(lst) > 1}
    if dup_strong:
        sample = ", ".join(sorted(dup_strong)[:5])
        raise MatchError(f"duplicate strong symbols remain in joint EXE link: {sample}")

    provided_syms = load_provided_symbols(exe_cfg)
    bss_placements.sort(key=lambda item: item[0])
    ld_lines = ["OUTPUT_ARCH(mips)", "ENTRY(start)", ""]
    for sym, addr in sorted(provided_syms.items()):
        if sym not in strong_defs:
            ld_lines.append(f"PROVIDE({sym} = 0x{addr:08x});")

    ld_lines.extend(["", "SECTIONS {", f"  .image 0x{load_address:08x} : SUBALIGN(1) {{"])
    for vma, _size, pairs, kind in placements:
        off = vma - load_address
        ld_lines.append(f"    . = 0x{off:x}; /* {kind} */")
        for obj, sec in pairs:
            ld_lines.append(f"    KEEP({obj_map[obj]}({sec}))")
    ld_lines.extend([f"    . = 0x{mapped_size:x};", "  } = 0"])
    for idx, (blo, _bsz, obj, sec) in enumerate(bss_placements):
        ld_lines.append(
            f"  .bss_slot_{idx} 0x{blo:08x} (NOLOAD) : SUBALIGN(1) "
            f"{{ KEEP({obj_map[obj]}({sec})) }}"
        )
    ld_lines.extend(["  /DISCARD/ : { *(*) }", "}"])

    ld_path = work / "scus_944_26.ld"
    ld_path.write_text("\n".join(ld_lines) + "\n")
    elf_path = work / "SCUS_944.26.elf"
    body_path = work / "SCUS_944.26.body.bin"

    ld_cmd = [str(ld_bin), "-EL", "-T", str(ld_path), "-o", str(elf_path)] + [
        str(obj_map[o]) for o in sorted(obj_map, key=str)
    ]
    ctr_match.run_checked(ld_cmd)
    ctr_match.run_checked(
        [str(objcopy), "-O", "binary", "-j", ".image", str(elf_path), str(body_path)]
    )

    body = body_path.read_bytes()
    header = build_psx_exe_header(exe_artifact, len(body))
    reconstructed_path = ctr_match.BUILD / "reconstructed" / exe_artifact["path"]
    reconstructed_path.parent.mkdir(parents=True, exist_ok=True)
    candidate_bytes = header + body
    reconstructed_path.write_bytes(candidate_bytes)
    header_errors = ctr_match.check_psx_exe_header(reconstructed_path, exe_artifact)
    if header_errors:
        raise MatchError("; ".join(header_errors))

    candidate_sha = ctr_match.sha256_bytes(candidate_bytes)
    expected_size = int(exe_artifact["size"])
    expected_sha = exe_artifact["sha256"]
    exact = len(candidate_bytes) == expected_size and candidate_sha == expected_sha
    matching_bytes = len(candidate_bytes) if exact else None
    first_mismatch: list[int] = []

    if references is not None:
        reference_path = ctr_match.resolve_reference_artifact(
            manifest, references, exe_artifact
        )
        if reference_path is None or not reference_path.is_file():
            raise MatchError(
                f"reference EXE artifact is missing: {references / exe_artifact['path']}"
            )
        comparison = ctr_match.binary_comparison(
            reference_path.read_bytes(), candidate_bytes
        )
        matching_bytes = comparison["matching_bytes"]
        first_mismatch = comparison["first_mismatch_offsets"]
        exact = exact and comparison["exact"]

    result = {
        "artifact": "exe",
        "output_path": str(reconstructed_path.relative_to(ctr_match.ROOT)),
        "elf_path": str(elf_path.relative_to(ctr_match.ROOT)),
        "object_count": len(obj_map),
        "placement_count": len(placements),
        "expected_sha256": expected_sha,
        "candidate_sha256": candidate_sha,
        "expected_size": expected_size,
        "candidate_size": len(candidate_bytes),
        "matching_bytes": matching_bytes,
        "exact": exact,
        "first_mismatch_offsets": first_mismatch,
    }
    (work / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    return result

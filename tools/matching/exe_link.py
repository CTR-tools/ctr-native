"""Jointly link all compiled resident, data, and probe objects into SCUS_944.26."""

from __future__ import annotations

import fnmatch
import json
import re
import struct
from pathlib import Path
from typing import Any

import pipeline as ctr_match
import resident as ctr_resident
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


def _list_obj_sections(
    objdump: Path, obj_path: Path, cache: dict[Path, dict[str, int]]
) -> dict[str, int]:
    if obj_path not in cache:
        stdout = ctr_match.command_output([str(objdump), "-h", str(obj_path)])
        secs: dict[str, int] = {}
        for line in stdout.splitlines():
            match = re.match(r"^\s*\d+\s+(\S+)\s+([0-9a-f]+)\s+", line)
            if match:
                secs[match.group(1)] = int(match.group(2), 16)
        cache[obj_path] = secs
    return cache[obj_path]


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
    placements: list[tuple[int, int, list[tuple[Path, str]], str, str]],
    load_address: int,
    mapped_size: int,
) -> None:
    """Validate that every placement is non-empty, within the mapped image, and disjoint."""
    image_end = load_address + mapped_size
    for vma, size, _pairs, target_name, kind in placements:
        if size <= 0:
            raise MatchError(
                f"invalid non-positive EXE placement size {size} for {target_name}/{kind} at 0x{vma:08x}"
            )
        if vma < load_address or vma + size > image_end:
            raise MatchError(
                f"EXE placement 0x{vma:08x}..0x{vma + size:08x} ({target_name}/{kind}) "
                f"outside mapped image 0x{load_address:08x}..0x{image_end:08x}"
            )
    ordered = sorted(placements, key=lambda item: item[0])
    for idx in range(len(ordered) - 1):
        v1, s1, _, t1, k1 = ordered[idx]
        v2, s2, _, t2, k2 = ordered[idx + 1]
        if v1 + s1 > v2:
            raise MatchError(
                f"overlapping EXE placements: 0x{v1:08x}..0x{v1 + s1:08x} ({t1}/{k1}) "
                f"vs 0x{v2:08x}..0x{v2 + s2:08x} ({t2}/{k2})"
            )


def _live_obj_for_source(target_dir: Path, src_path: Path) -> Path:
    rel = src_path.relative_to(ctr_match.ROOT).with_suffix("")
    resident_obj = target_dir / "sources" / rel / f"{src_path.stem}.o"
    if resident_obj.is_file():
        return resident_obj
    artifact_obj = target_dir / "objects" / f"{rel}.o"
    if artifact_obj.is_file():
        return artifact_obj
    raise MatchError(f"missing compiled object for {src_path} in {target_dir}")


def _is_rodata_section(name: str) -> bool:
    return (
        name in (".rodata", ".rdata")
        or name.startswith(".rodata.")
        or name.startswith(".rdata.")
    )


def rodata_pairs_for_target(
    config: dict[str, Any],
    objs: list[Path],
    sec_fn: Any,
) -> list[tuple[Path, str]]:
    """Return (obj, section) pairs for a target's owned rodata in link order."""
    ordered: list[tuple[Path, str]] = []
    seen: set[tuple[Path, str]] = set()
    if "linker_script" in config:
        ltxt = ctr_match.repository_path(config["linker_script"]).read_text()
        match_ro = re.search(r"\.rodata\b[^{]*\{([^}]*)\}", ltxt, re.S)
        if match_ro:
            for match in re.finditer(
                r"([^\s({;]+)\s*\(([^)]+)\)", match_ro.group(1)
            ):
                obj_pat, sec_pats = match.group(1), match.group(2).split()
                for obj in objs:
                    if not (
                        fnmatch.fnmatch(str(obj), obj_pat)
                        or fnmatch.fnmatch(obj.name, obj_pat)
                    ):
                        continue
                    for sec_pat in sec_pats:
                        for sec_name, sec_size in sec_fn(obj).items():
                            if (
                                sec_size > 0
                                and fnmatch.fnmatch(sec_name, sec_pat)
                                and (obj, sec_name) not in seen
                            ):
                                ordered.append((obj, sec_name))
                                seen.add((obj, sec_name))
    for obj in objs:
        for sec_name, sec_size in sec_fn(obj).items():
            if (
                sec_size > 0
                and _is_rodata_section(sec_name)
                and (obj, sec_name) not in seen
            ):
                ordered.append((obj, sec_name))
                seen.add((obj, sec_name))
    return ordered


def collect_provided_symbols(
    targets: list[dict[str, Any]],
    base_symbols: dict[str, int],
) -> dict[str, int]:
    """Merge symbol-to-address bindings and fail on any cross-target conflict."""
    provided: dict[str, int] = dict(base_symbols)
    owners: dict[str, str] = {name: "syms" for name in base_symbols}

    def record(sym: str, addr: int, owner: str) -> None:
        if sym in provided and provided[sym] != addr:
            raise MatchError(
                f"conflicting address for symbol {sym!r}: "
                f"0x{provided[sym]:08x} ({owners[sym]}) vs 0x{addr:08x} ({owner})"
            )
        provided[sym] = addr
        owners[sym] = owner

    for config in targets:
        owner = config["name"]
        for key in ("link_symbols", "address_aliases", "symbol_aliases"):
            for sym, raw_val in (config.get(key) or {}).items():
                if isinstance(raw_val, (int, str)):
                    try:
                        addr = parse_int(raw_val)
                    except ValueError:
                        continue
                    record(sym, addr, owner)
        if config.get("kind") == "probe":
            for sym, raw_val in ((config.get("link") or {}).get("symbols") or {}).items():
                record(sym, parse_int(raw_val), owner)
        if "linker_script" in config:
            ltxt = ctr_match.repository_path(config["linker_script"]).read_text()
            for match in re.finditer(
                r"\b([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(0x[0-9a-fA-F]+)\s*;", ltxt
            ):
                sym = match.group(1)
                if sym not in provided:
                    record(sym, int(match.group(2), 16), owner)

    if "sdata_static" in provided:
        provided.setdefault("_gp", provided["sdata_static"])
    return provided


def _contributing_exe_targets(
    manifest: dict[str, Any],
    symbols: list[Any],
    load_address: int,
    mapped_size: int,
) -> list[dict[str, Any]]:
    data_targets: list[dict[str, Any]] = []
    resident_targets: list[dict[str, Any]] = []
    probe_targets: list[dict[str, Any]] = []
    for config in ctr_match.configured_targets(manifest):
        kind = config["kind"]
        if config.get("artifact") == "exe" and kind == "data":
            data_targets.append(config)
        elif config.get("artifact") == "exe" and kind == "resident":
            resident_targets.append(config)
        elif kind == "probe":
            addr = parse_int(config["address"])
            if load_address <= addr < load_address + mapped_size:
                probe_targets.append(config)

    resident_addrs: set[int] = set()
    for config in resident_targets:
        for fn in ctr_resident.discover_function_ranges(config, symbols):
            resident_addrs.add(fn.address)

    uncovered_probes = [
        config
        for config in probe_targets
        if parse_int(config["address"]) not in resident_addrs
    ]
    return data_targets + uncovered_probes + resident_targets


def _ensure_exe_objects(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    references: Path,
    targets: list[dict[str, Any]],
) -> None:
    for config in targets:
        kind = config["kind"]
        if kind == "resident":
            result = ctr_resident.build_resident(
                manifest, toolchain, config, references
            )
        elif kind == "data":
            result = ctr_match.build_artifact(manifest, toolchain, config, references)
        elif kind == "probe":
            result = ctr_match.build_probe(
                manifest,
                toolchain,
                config,
                config.get("aspsx_version", toolchain.default_aspsx_version),
                references,
            )
        else:
            continue
        if not result.get("exact"):
            raise MatchError(
                f"cannot jointly link EXE: prerequisite target {config['name']!r} is not exact"
            )


def link_full_exe(
    manifest: dict[str, Any],
    toolchain: Toolchain,
    references: Path,
    *,
    skip_build: bool = False,
) -> dict[str, Any]:
    """Compile/verify all EXE contributors, jointly link SCUS_944.26, and compare to retail."""
    exe_artifact = ctr_match.artifact_by_id(manifest, "exe")
    load_address = parse_int(exe_artifact["load_address"])
    mapped_size = parse_int(exe_artifact["mapped_size"])
    resident_with_syms = next(
        (
            t
            for t in ctr_match.configured_targets(manifest)
            if t.get("artifact") == "exe"
            and t["kind"] == "resident"
            and "symbol_file" in t
        ),
        None,
    )
    if resident_with_syms is None:
        raise MatchError("manifest has no resident EXE target with symbol_file")
    symbols = ctr_resident.parse_symbols(
        ctr_match.repository_path(resident_with_syms["symbol_file"])
    )
    sym_addrs = {sym.name: sym.address for sym in symbols}

    contributing = _contributing_exe_targets(
        manifest, symbols, load_address, mapped_size
    )
    if not skip_build:
        _ensure_exe_objects(manifest, toolchain, references, contributing)

    target_root = ctr_match.BUILD
    work = target_root / "exe_link"
    trim_dir = work / "weakened_objects"
    trim_dir.mkdir(parents=True, exist_ok=True)
    for stale in trim_dir.glob("*.o"):
        stale.unlink()

    objdump = toolchain.binutils["objdump"]
    ld_bin = toolchain.binutils["ld"]
    objcopy = toolchain.binutils["objcopy"]

    sec_cache: dict[Path, dict[str, int]] = {}

    def get_secs(obj_path: Path) -> dict[str, int]:
        return _list_obj_sections(objdump, obj_path, sec_cache)

    sha_to_obj: dict[str, Path] = {}

    def canon_obj(obj_path: Path) -> Path:
        digest = ctr_match.sha256_file(obj_path)
        return sha_to_obj.setdefault(digest, obj_path)

    provided_syms = collect_provided_symbols(contributing, sym_addrs)

    placements: list[tuple[int, int, list[tuple[Path, str]], str, str]] = []
    bss_placements: list[tuple[int, int, Path, str, str]] = []

    # 1. Data targets
    for config in contributing:
        if config["kind"] != "data":
            continue
        tdir = target_root / "artifacts" / config["name"]
        obj = canon_obj(
            _live_obj_for_source(tdir, ctr_match.repository_path(config["source"]))
        )
        secs = get_secs(obj)
        drs = list(config.get("data_ranges") or [])
        if "data_range" in config:
            drs.append(config["data_range"])
        for dr in drs:
            sec = dr.get("output_section") or config.get("output_section")
            vma = parse_int(dr["symbol_address"]) + parse_int(dr.get("offset", 0))
            size = parse_int(dr["size"])
            if sec not in secs:
                sym_sec = f".data.{dr['symbol']}"
                if sym_sec in secs:
                    sec = sym_sec
                elif ".data" in secs and secs[".data"] > 0:
                    sec = ".data"
                elif ".sdata" in secs and secs[".sdata"] > 0:
                    sec = ".sdata"
                else:
                    raise MatchError(
                        f"data target {config['name']!r} missing section {sec!r} in {obj}"
                    )
            placements.append((vma, size, [(obj, sec)], config["name"], "data"))

    # 2. Single-function probe targets covering standalone EXE functions
    for config in contributing:
        if config["kind"] != "probe":
            continue
        tdir = target_root / "probes" / config["name"]
        aspsx_ver = config.get("aspsx_version", toolchain.default_aspsx_version)
        objs = sorted(tdir.rglob("*.o"))
        if not objs:
            raise MatchError(f"missing compiled object for probe {config['name']!r}")
        obj = canon_obj(next((o for o in objs if aspsx_ver in o.name), objs[0]))
        vma = parse_int(config["address"])
        size = parse_int(config["size"])
        secs = get_secs(obj)
        sec = f".{config['symbol']}" if f".{config['symbol']}" in secs else ".text"
        placements.append((vma, size, [(obj, sec)], config["name"], "text"))

    # 3. Resident targets (sorted so combined/rodata-owning targets claim first)
    resident_targets = [c for c in contributing if c["kind"] == "resident"]

    def target_weight(config: dict[str, Any]) -> tuple[int, int, str]:
        ivs = config.get("code_intervals") or (
            [
                {
                    "start_symbol": config["start_symbol"],
                    "end_symbol": config["end_symbol"],
                }
            ]
            if "start_symbol" in config
            else []
        )
        total = sum(
            sym_addrs[iv["end_symbol"]] - sym_addrs[iv["start_symbol"]] for iv in ivs
        )
        has_ro = 1 if (config.get("linked_block") or {}).get("rodata_address") else 0
        return (has_ro, total, config["name"])

    resident_targets.sort(key=target_weight, reverse=True)

    claimed_text: dict[int, str] = {}
    claimed_rodata: set[tuple[int, int]] = set()
    claimed_data: set[tuple[int, int]] = set()
    claimed_bss: set[tuple[int, int]] = set()

    for config in resident_targets:
        tname = config["name"]
        tdir = target_root / "namespaces" / tname
        objs = [
            canon_obj(_live_obj_for_source(tdir, src))
            for src in ctr_resident.namespace_sources(config)
        ]
        sec_to_obj: dict[str, list[tuple[Path, int]]] = {}
        for obj in objs:
            for sname, ssz in get_secs(obj).items():
                if ssz > 0:
                    sec_to_obj.setdefault(sname, []).append((obj, ssz))

        for fn in ctr_resident.discover_function_ranges(config, symbols):
            if fn.address in claimed_text:
                continue
            sec = f".{fn.emitted_name}"
            if sec not in sec_to_obj:
                raise MatchError(
                    f"resident target {tname!r} missing code section {sec!r} at 0x{fn.address:08x}"
                )
            placements.append(
                (fn.address, fn.size, [(sec_to_obj[sec][0][0], sec)], tname, "text")
            )
            claimed_text[fn.address] = tname

        lb = config.get("linked_block") or {}
        if "rodata_address" in lb and "rodata_size" in lb:
            rlo = parse_int(lb["rodata_address"])
            rsz = parse_int(lb["rodata_size"])
            if (rlo, rsz) not in claimed_rodata:
                ro_pairs = rodata_pairs_for_target(config, objs, get_secs)
                if not ro_pairs:
                    raise MatchError(
                        f"resident target {tname!r} claims rodata at 0x{rlo:08x} but emits none"
                    )
                placements.append((rlo, rsz, ro_pairs, tname, "rodata"))
                claimed_rodata.add((rlo, rsz))

        for dr in config.get("data_ranges") or []:
            sec = (
                dr["output_section"]
                if dr["output_section"] in sec_to_obj
                else f".data.{dr['symbol']}"
            )
            if sec not in sec_to_obj:
                raise MatchError(
                    f"resident target {tname!r} missing data section {sec!r} for {dr['symbol']!r}"
                )
            dlo = parse_int(dr["symbol_address"]) + parse_int(dr.get("offset", 0))
            dsz = parse_int(dr["size"])
            if (dlo, dsz) not in claimed_data:
                placements.append(
                    (dlo, dsz, [(sec_to_obj[sec][0][0], sec)], tname, "data")
                )
                claimed_data.add((dlo, dsz))

        for br in config.get("bss_ranges") or []:
            sec = (
                br["output_section"]
                if br["output_section"] in sec_to_obj
                else f".bss.{br['symbol']}"
            )
            blo = parse_int(br["symbol_address"]) + parse_int(br.get("offset", 0))
            bsz = parse_int(br["size"])
            if (blo, bsz) not in claimed_bss and sec in sec_to_obj:
                bss_placements.append((blo, bsz, sec_to_obj[sec][0][0], sec, tname))
                claimed_bss.add((blo, bsz))

    # Validate bounds and zero placement overlaps across the entire mapped EXE image.
    placements.sort(key=lambda item: item[0])
    validate_placements(placements, load_address, mapped_size)

    # Track kept sections per unique object and weaken symbols in discarded sections
    # of objects that share a multi-target source file.
    obj_kept_secs: dict[Path, set[str]] = {}
    for _, _, pairs, _, _ in placements:
        for obj, sec in pairs:
            obj_kept_secs.setdefault(obj, set()).add(sec)
    for _, _, obj, sec, _ in bss_placements:
        obj_kept_secs.setdefault(obj, set()).add(sec)

    raw_defs: dict[str, list[tuple[Path, str]]] = {}
    obj_gmap: dict[Path, dict[str, str]] = {}
    for obj in obj_kept_secs:
        gmap = _obj_global_definitions(objdump, obj)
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

    strong_defs: dict[str, list[tuple[Path, str]]] = {}
    for obj, linked_obj in obj_map.items():
        for sym, sec in _obj_global_definitions(objdump, linked_obj).items():
            strong_defs.setdefault(sym, []).append((linked_obj, sec))
    dup_strong = {sym: lst for sym, lst in strong_defs.items() if len(lst) > 1}
    if dup_strong:
        sample = ", ".join(sorted(dup_strong)[:5])
        raise MatchError(f"duplicate strong symbols remain in joint EXE link: {sample}")

    # Emit joint linker script.
    bss_placements.sort(key=lambda item: item[0])
    ld_lines = [
        "OUTPUT_ARCH(mips)",
        "ENTRY(start)",
        "",
    ]
    for sym, addr in sorted(provided_syms.items()):
        if sym not in strong_defs:
            ld_lines.append(f"PROVIDE({sym} = 0x{addr:08x});")

    ld_lines.extend(
        [
            "",
            "SECTIONS {",
            f"  .image 0x{load_address:08x} : SUBALIGN(1) {{",
        ]
    )
    for vma, _size, pairs, tname, kind in placements:
        off = vma - load_address
        ld_lines.append(f"    . = 0x{off:x}; /* {tname} ({kind}) */")
        for obj, sec in pairs:
            ld_lines.append(f"    KEEP({obj_map[obj]}({sec}))")
    ld_lines.extend(
        [
            f"    . = 0x{mapped_size:x};",
            "  } = 0",
        ]
    )
    for idx, (blo, _bsz, obj, sec, _tname) in enumerate(bss_placements):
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
        str(obj_map[o]) for o in sorted(obj_map, key=lambda x: str(x))
    ]
    ctr_match.run_checked(ld_cmd)
    ctr_match.run_checked(
        [str(objcopy), "-O", "binary", "-j", ".image", str(elf_path), str(body_path)]
    )

    body = body_path.read_bytes()
    header = build_psx_exe_header(exe_artifact, len(body))
    reconstructed_path = target_root / "reconstructed" / exe_artifact["path"]
    reconstructed_path.parent.mkdir(parents=True, exist_ok=True)
    reconstructed_path.write_bytes(header + body)
    header_errors = ctr_match.check_psx_exe_header(reconstructed_path, exe_artifact)
    if header_errors:
        raise MatchError("; ".join(header_errors))

    reference_path = ctr_match.resolve_reference_artifact(
        manifest, references, exe_artifact
    )
    if reference_path is None or not reference_path.is_file():
        raise MatchError(
            f"reference EXE artifact is missing: {references / exe_artifact['path']}"
        )
    candidate_bytes = header + body
    comparison = ctr_match.binary_comparison(
        reference_path.read_bytes(), candidate_bytes
    )
    first_mismatch = comparison["first_mismatch_offsets"]
    result = {
        "artifact": "exe",
        "output_path": str(reconstructed_path.relative_to(ctr_match.ROOT)),
        "object_count": len(obj_map),
        "placement_count": len(placements),
        "expected_sha256": exe_artifact["sha256"],
        "candidate_sha256": comparison["candidate_sha256"],
        "expected_size": exe_artifact["size"],
        "candidate_size": comparison["candidate_size"],
        "matching_bytes": comparison["matching_bytes"],
        "exact": comparison["exact"]
        and comparison["candidate_sha256"] == exe_artifact["sha256"],
        "first_mismatch_offsets": first_mismatch,
    }
    (work / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    return result

#!/usr/bin/env python3
"""Core toolchain, compilation, oracle resolution, and diff helpers for CTR PS1 builds."""

from __future__ import annotations

import difflib
import hashlib
import json
import os
import re
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable

ROOT = Path(__file__).resolve().parents[2]
PIPELINE_FILES = tuple(
    Path(__file__).with_name(name)
    for name in ("disc.py", "exe_link.py", "match.py", "pipeline.py", "psx_build.py")
)
METADATA = ROOT / "metadata" / "retail" / "ntsc-u-926"
DEFAULT_MANIFEST = METADATA / "matching.json"
SYMBOL_FILE = METADATA / "symbols" / "syms926.txt"
BUILD = ROOT / "build" / "matching" / "ntsc-u-926"
CHUNK_SIZE = 1024 * 1024
VALID_ASSEMBLERS = ("maspsx", "gnu-as")
GNU_AS_MOVE_PROLOGUE = ".macro move dst, src\n\taddu \\dst, \\src, $0\n.endm\n"


class MatchError(RuntimeError):
    """A concise, user-facing pipeline error."""


@dataclass(frozen=True)
class Toolchain:
    compiler_version: str
    compiler_banner: str
    compiler_directory: Path
    compiler: Path
    compiler_hashes: dict[str, str]
    maspsx: Path
    maspsx_commit: str
    maspsx_hashes: dict[str, str]
    default_aspsx_version: str
    assembler_banner: str
    binutils: dict[str, Path]
    binutils_hashes: dict[str, str]
    config_hash: str


def parse_int(value: int | str) -> int:
    if isinstance(value, bool):
        raise MatchError(f"expected integer, got bool {value!r}")
    if isinstance(value, int):
        return value
    try:
        return int(value, 0)
    except ValueError as exc:
        raise MatchError(f"invalid integer literal {value!r}") from exc


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(CHUNK_SIZE):
            digest.update(chunk)
    return digest.hexdigest()


def sha256_json(value: Any) -> str:
    return sha256_bytes(json.dumps(value, sort_keys=True, separators=(",", ":")).encode())


def load_json(path: Path) -> dict[str, Any]:
    try:
        return json.loads(path.read_text())
    except FileNotFoundError as exc:
        raise MatchError(f"missing JSON file: {path}") from exc
    except json.JSONDecodeError as exc:
        raise MatchError(f"invalid JSON in {path}: {exc}") from exc


def repository_path(value: str) -> Path:
    path = (ROOT / value).resolve()
    try:
        path.relative_to(ROOT)
    except ValueError as exc:
        raise MatchError(f"path escapes the repository: {value}") from exc
    return path


def pipeline_hash() -> str:
    return sha256_json({path.name: sha256_file(path) for path in PIPELINE_FILES})


def artifact_by_id(manifest: dict[str, Any], artifact_id: str) -> dict[str, Any]:
    for artifact in manifest["artifacts"]:
        if artifact["id"] == artifact_id:
            return artifact
    raise MatchError(f"unknown artifact id {artifact_id!r}")


def overlay_targets(manifest: dict[str, Any]) -> list[dict[str, Any]]:
    overlays = manifest.get("overlays")
    if not isinstance(overlays, list):
        raise MatchError("manifest requires an overlays list")
    return overlays


def overlay_by_id(manifest: dict[str, Any], overlay_id: str) -> dict[str, Any]:
    for cfg in overlay_targets(manifest):
        if cfg["name"] == overlay_id or cfg.get("artifact") == overlay_id:
            return cfg
    raise MatchError(f"unknown overlay {overlay_id!r}")


def resolve_exe_units(manifest: dict[str, Any]) -> list[dict[str, Any]]:
    """Expand manifest['exe']['units'] with exe defaults and profiles into normalized compile-unit specs."""
    exe = manifest.get("exe")
    if not isinstance(exe, dict) or not isinstance(exe.get("units"), list):
        raise MatchError("manifest requires an exe.units list")
    defaults = exe.get("defaults", {})
    profiles = exe.get("profiles", {})
    if not isinstance(profiles, dict):
        raise MatchError("manifest exe.profiles must be an object")
    units: list[dict[str, Any]] = []
    seen_ids: set[str] = set()
    for raw in exe["units"]:
        if isinstance(raw, str):
            entry: dict[str, Any] = {"source": raw}
        elif isinstance(raw, dict):
            entry = dict(raw)
        else:
            raise MatchError(f"invalid exe unit entry: {raw!r}")
        if not isinstance(entry.get("source"), str) or not entry["source"]:
            raise MatchError(f"invalid exe unit entry: {raw!r}")
        uid = entry.get("id", entry["source"])
        if uid in seen_ids:
            raise MatchError(f"duplicate exe unit id {uid!r}")
        seen_ids.add(uid)
        base = dict(defaults)
        if "profile" in entry:
            profile_name = entry["profile"]
            if not isinstance(profile_name, str) or profile_name not in profiles:
                raise MatchError(f"unknown exe profile {profile_name!r} for unit {uid!r}")
            profile = profiles[profile_name]
            if not isinstance(profile, dict):
                raise MatchError(f"invalid exe profile {profile_name!r}")
            base.update(profile)
        if "compiler_flags" in entry and "extra_compiler_flags" in entry:
            raise MatchError(f"unit {uid!r} cannot specify both compiler_flags and extra_compiler_flags")
        is_c = entry["source"].lower().endswith(".c")
        assembler = entry.get("assembler", base.get("assembler", "maspsx")) if is_c else "gas"
        if is_c and assembler not in VALID_ASSEMBLERS:
            raise MatchError(f"unsupported assembler {assembler!r} for unit {uid!r}")
        if is_c:
            if "compiler_flags" in entry:
                compiler_flags = list(entry["compiler_flags"])
            else:
                compiler_flags = list(base.get("compiler_flags", [])) + list(entry.get("extra_compiler_flags", []))
        else:
            compiler_flags = []
        units.append(
            {
                "id": uid,
                "source": entry["source"],
                "include_directories": list(
                    entry.get("include_directories", base.get("include_directories", ["include"]))
                ),
                "forced_includes": list(entry.get("forced_includes", base.get("forced_includes", []))) if is_c else [],
                "compiler_flags": compiler_flags,
                "small_data_limit": int(
                    entry.get("small_data_limit", base.get("small_data_limit", 8))
                ),
                "assembler": assembler,
                "aspsx_version": entry.get(
                    "aspsx_version", base.get("aspsx_version", "2.77")
                )
                if is_c
                else "",
                "normalize_directives": bool(
                    entry.get(
                        "normalize_directives",
                        base.get("normalize_directives", True),
                    )
                )
                if is_c
                else False,
                "maspsx_force_g0": bool(
                    entry.get(
                        "maspsx_force_g0",
                        base.get("maspsx_force_g0", False),
                    )
                )
                if is_c
                else False,
            }
        )
    return units


def overlay_source_paths(config: dict[str, Any]) -> list[str]:
    sources = config.get("sources")
    if isinstance(sources, dict):
        directory = repository_path(sources["directory"])
        paths = sorted(directory.glob(sources["glob"]))
        sources = [str(path.relative_to(ROOT)) for path in paths]
    if not sources:
        sources = [config["source"]] if "source" in config else []
    if not sources:
        raise MatchError(f"overlay {config['name']!r} has no sources")
    return list(sources)


def reference_root(manifest: dict[str, Any], override: str | None) -> Path:
    if override:
        return Path(override).expanduser().resolve()
    return ROOT / manifest["reference_root"]


def _is_disc_artifact(artifact: dict[str, Any]) -> bool:
    return artifact.get("id") == "disc" or artifact.get("kind") in (
        "raw-disc",
        "disc-image",
    )


def locate_disc_image(manifest: dict[str, Any], root: Path) -> Path | None:
    """Locate the raw Mode 2 disc image given either a directory or a direct file path."""
    if root.is_file():
        return root
    if root.is_dir():
        disc_artifact = next(
            (a for a in manifest.get("artifacts", []) if _is_disc_artifact(a)),
            None,
        )
        if disc_artifact is not None:
            candidate = root / disc_artifact["path"]
            if candidate.is_file():
                return candidate
    return None


def _overlay_bigfile_index(manifest: dict[str, Any], artifact: dict[str, Any]) -> int:
    layout_path = ROOT / "metadata" / "retail" / manifest["target"] / "disc_layout.json"
    if layout_path.is_file():
        layout = load_json(layout_path)
        for idx, entry in enumerate(layout.get("bigfile", {}).get("entries", [])):
            if str(entry.get("overlay", "")) == str(artifact["id"]):
                return idx
    if str(artifact["id"]).isdigit():
        return int(artifact["id"])
    raise MatchError(f"cannot map overlay {artifact['id']!r} to a BIGFILE index")


def _disc_cache_key(disc_path: Path) -> str:
    st = disc_path.stat()
    if st.st_size <= 16 * 1024 * 1024:
        return sha256_file(disc_path)[:16]
    return f"{st.st_size}_{st.st_mtime_ns}_{st.st_ino}"


def resolve_reference_artifact(
    manifest: dict[str, Any], root: Path, artifact: dict[str, Any]
) -> Path | None:
    """Resolve a reference artifact from extracted files or directly from ctr-u.bin."""
    if root.is_dir():
        direct = root / artifact["path"]
        if direct.is_file():
            return direct
    disc_path = locate_disc_image(manifest, root)
    if disc_path is None:
        return None
    kind = artifact.get("kind")
    if _is_disc_artifact(artifact):
        return disc_path
    if kind not in ("ps-x-exe", "overlay"):
        return None

    cached = BUILD / "disc_cache" / _disc_cache_key(disc_path) / artifact["path"]
    if cached.is_file():
        return cached

    from disc import DiscImageReader, DiscReadError

    try:
        reader = DiscImageReader(disc_path)
        if kind == "ps-x-exe":
            data = reader.read_iso_file_bytes(artifact["path"])
        else:
            idx = _overlay_bigfile_index(manifest, artifact)
            data = reader.read_bigfile_entry_bytes(idx)
    except DiscReadError as exc:
        raise MatchError(str(exc)) from exc

    cached.parent.mkdir(parents=True, exist_ok=True)
    tmp_name: str | None = None
    try:
        with tempfile.NamedTemporaryFile(
            dir=cached.parent, prefix=f".{cached.name}.", suffix=".tmp", delete=False
        ) as handle:
            tmp_name = handle.name
            handle.write(data)
        os.replace(tmp_name, cached)
    except Exception:
        if tmp_name is not None:
            Path(tmp_name).unlink(missing_ok=True)
        raise
    return cached


def check_psx_exe_header(path: Path, artifact: dict[str, Any]) -> list[str]:
    header = path.read_bytes()[:0x800]
    errors: list[str] = []
    if len(header) != 0x800:
        return [f"{artifact['id']}: PS-X EXE header is shorter than 0x800 bytes"]
    if header[:8] != b"PS-X EXE":
        errors.append(f"{artifact['id']}: missing PS-X EXE magic")

    fields = {
        "entrypoint": struct.unpack_from("<I", header, 0x10)[0],
        "global_pointer": struct.unpack_from("<I", header, 0x14)[0],
        "load_address": struct.unpack_from("<I", header, 0x18)[0],
        "mapped_size": struct.unpack_from("<I", header, 0x1C)[0],
        "stack_pointer": struct.unpack_from("<I", header, 0x30)[0],
    }
    expected = {
        "entrypoint": parse_int(artifact["header"]["entrypoint"]),
        "global_pointer": parse_int(artifact["header"]["global_pointer"]),
        "load_address": parse_int(artifact["load_address"]),
        "mapped_size": parse_int(artifact["mapped_size"]),
        "stack_pointer": parse_int(artifact["header"]["stack_pointer"]),
    }
    for name, actual in fields.items():
        if actual != expected[name]:
            errors.append(
                f"{artifact['id']}: {name} is 0x{actual:08x}, "
                f"expected 0x{expected[name]:08x}"
            )
    return errors


def verify_references(
    manifest: dict[str, Any], root: Path, selected: set[str] | None = None
) -> list[dict[str, Any]]:
    results: list[dict[str, Any]] = []
    for artifact in manifest["artifacts"]:
        if selected is not None and artifact["id"] not in selected:
            continue
        default_path = (
            root if (root.is_file() and _is_disc_artifact(artifact)) else root / artifact["path"]
        )
        result: dict[str, Any] = {
            "id": artifact["id"],
            "path": str(default_path),
            "expected_size": artifact["size"],
            "expected_sha256": artifact["sha256"],
            "errors": [],
        }
        try:
            path = resolve_reference_artifact(manifest, root, artifact)
        except MatchError as exc:
            result["errors"].append(str(exc))
            results.append(result)
            continue
        if path is None or not path.is_file():
            result["errors"].append("missing")
            results.append(result)
            continue
        result["path"] = str(path)

        actual_size = path.stat().st_size
        actual_hash = sha256_file(path)
        result["actual_size"] = actual_size
        result["actual_sha256"] = actual_hash
        if actual_size != artifact["size"]:
            result["errors"].append(
                f"size is {actual_size}, expected {artifact['size']}"
            )
        if actual_hash != artifact["sha256"]:
            result["errors"].append(
                f"sha256 is {actual_hash}, expected {artifact['sha256']}"
            )
        if artifact["kind"] == "ps-x-exe":
            result["errors"].extend(check_psx_exe_header(path, artifact))
        results.append(result)
    return results


def command_output(command: list[str]) -> str:
    try:
        result = subprocess.run(
            command, check=True, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT
        )
    except subprocess.CalledProcessError as exc:
        rendered = " ".join(command)
        details = (exc.stdout or "").strip()
        suffix = f"\n{details}" if details else ""
        raise MatchError(f"command failed ({exc.returncode}): {rendered}{suffix}") from exc
    return result.stdout.strip()


def run_checked(command: list[str], stdin_path: Path | None = None) -> None:
    if stdin_path is None:
        result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    else:
        with stdin_path.open("rb") as stream:
            result = subprocess.run(
                command, stdin=stream, stdout=subprocess.PIPE, stderr=subprocess.PIPE
            )
    if result.returncode != 0:
        rendered = " ".join(command)
        details = result.stderr.decode(errors="replace").strip()
        suffix = f"\n{details}" if details else ""
        raise MatchError(f"command failed ({result.returncode}): {rendered}{suffix}")


def require_tool(path: Path, description: str, expected_hash: str) -> Path:
    if not path.is_file():
        raise MatchError(f"vendored {description} is missing: {path}")
    actual_hash = sha256_file(path)
    if actual_hash != expected_hash:
        raise MatchError(
            f"vendored {description} has sha256 {actual_hash}, expected {expected_hash}"
        )
    return path


def resolve_toolchain(manifest: dict[str, Any]) -> Toolchain:
    config = manifest["toolchain"]
    compiler = config["compiler"]
    gcc_dir = repository_path(compiler["directory"])
    compiler_tools = {
        name: require_tool(gcc_dir / name, f"GCC {compiler['version']} {name}", expected)
        for name, expected in compiler["sha256"].items()
    }
    gcc = compiler_tools[compiler["executable"]]

    maspsx_config = config["maspsx"]
    maspsx_dir = repository_path(maspsx_config["directory"])
    maspsx_files = {
        name: require_tool(maspsx_dir / name, f"maspsx {name}", expected)
        for name, expected in maspsx_config["sha256"].items()
    }
    maspsx = maspsx_files[maspsx_config["entrypoint"]]

    binutils = config["binutils"]
    prefix = repository_path(binutils["prefix"])
    tools = {
        name: require_tool(Path(f"{prefix}{name}"), f"GNU binutils {name}", expected)
        for name, expected in binutils["sha256"].items()
    }

    compiler_banner = command_output([str(gcc), "--version"]).splitlines()[0]
    if compiler_banner != compiler["version"]:
        raise MatchError(
            f"vendored GCC reports {compiler_banner}, expected {compiler['version']}"
        )
    assembler_banner = command_output([str(tools["as"]), "--version"]).splitlines()[0]
    if binutils["version"] not in assembler_banner:
        raise MatchError(
            f"vendored assembler reports {assembler_banner}, expected binutils {binutils['version']}"
        )

    return Toolchain(
        compiler_version=compiler["version"],
        compiler_banner=compiler_banner,
        compiler_directory=gcc_dir,
        compiler=gcc,
        compiler_hashes=compiler["sha256"],
        maspsx=maspsx,
        maspsx_commit=maspsx_config["commit"],
        maspsx_hashes=maspsx_config["sha256"],
        default_aspsx_version=maspsx_config["aspsx_version"],
        assembler_banner=assembler_banner,
        binutils=tools,
        binutils_hashes=binutils["sha256"],
        config_hash=sha256_json(config),
    )


def compile_c(
    toolchain: Toolchain,
    source: Path,
    assembly: Path,
    flags: Iterable[str],
    include_directories: Iterable[Path] = (),
    forced_includes: Iterable[Path] = (),
    dependency_file: Path | None = None,
) -> None:
    command = [
        str(toolchain.compiler),
        f"-B{toolchain.compiler_directory}/",
        "-x",
        "c",
        "-S",
        "-o",
        str(assembly),
        *flags,
    ]
    if dependency_file is not None:
        command.append(f"-Wp,-MD,{dependency_file}")
    command.extend(f"-I{path}" for path in include_directories)
    for path in forced_includes:
        command.extend(["-include", str(path)])
    command.append(str(source))
    run_checked(command)


def _small_data_datum_size(directive: str) -> int:
    """Return byte width of a GCC 2.8.1 data directive inside a small-data section."""
    if directive.startswith(".word"):
        return 4 * len(directive[5:].split(","))
    if directive.startswith(".half"):
        return 2 * len(directive[5:].split(","))
    if directive.startswith(".byte"):
        return len(directive[5:].split(","))
    if directive.startswith(".space"):
        return int(directive.split()[1])
    if directive.startswith(".asciiz"):
        m = re.match(r'\.asciiz\s+"((?:\\.|[^"\\])*)"', directive)
        if m:
            return len(bytes(m.group(1), "utf-8").decode("unicode_escape")) + 1
    if directive.startswith(".ascii"):
        m = re.match(r'\.ascii\s+"((?:\\.|[^"\\])*)"', directive)
        if m:
            return len(bytes(m.group(1), "utf-8").decode("unicode_escape"))
    return 0


def normalize_compiler_directives(assembly: Path) -> None:
    """Normalize GCC directives that maspsx cannot pass to GNU as."""
    lines: list[str] = []
    in_small_data = False
    in_named_small_data = False
    named_symbol: str | None = None
    named_small_sizes: dict[str, int] = {}
    for line in assembly.read_text().splitlines(keepends=True):
        directive = line.strip()
        if re.fullmatch(r"\.extern\s+[^,]+[+-]\d+\s*,\s*\d+", directive) or re.fullmatch(
            r"\.extern\s+[+-]?\d+\(\$(?:28|gp)\)\s*,\s*\d+", directive
        ):
            continue
        if directive in (".sdata", '.section .sdata,"aw",@progbits'):
            if not in_small_data:
                lines.append("\t.sdata\n")
            in_small_data = True
            in_named_small_data = False
            named_symbol = None
            continue
        if re.match(r"\.section\s+\.(?:sdata|sbss)\.[^,\s]+", directive):
            if in_small_data:
                lines.append("\t.text\n")
                in_small_data = False
            in_named_small_data = True
            named_symbol = None
            lines.append(line)
            continue
        if in_small_data and directive.startswith(".section "):
            lines.append("\t.text\n")
            in_small_data = False
        elif directive in (".text", ".data", ".rdata", ".rodata", ".bss", ".sbss") or directive.startswith(
            ".section "
        ):
            in_small_data = False
            in_named_small_data = False
            named_symbol = None
        elif in_named_small_data:
            if directive.endswith(":") and not directive.startswith("."):
                named_symbol = directive[:-1]
                named_small_sizes.setdefault(named_symbol, 0)
            elif named_symbol is not None:
                named_small_sizes[named_symbol] += _small_data_datum_size(directive)
        lines.append(line)
    if named_small_sizes:
        # NOTE(aalhendi): Register named .sdata.*/.sbss.* symbols with maspsx
        # via .size directives so GP lowering works alongside explicit sections.
        lines.append("\t.sdata\n")
        for sym, size in named_small_sizes.items():
            if size > 0:
                lines.append(f"\t.size\t{sym},{size}\n")
        lines.append("\t.text\n")
    assembly.write_text("".join(lines))


def assemble_compiler_output(
    toolchain: Toolchain,
    assembly: Path,
    object_file: Path,
    aspsx_version: str,
    small_data_limit: int,
    force_g0: bool = False,
) -> None:
    command = [
        sys.executable,
        str(toolchain.maspsx),
        f"--aspsx-version={aspsx_version}",
        "--expand-div",
        "--run-assembler",
        f"--gnu-as-path={toolchain.binutils['as']}",
    ]
    if not force_g0:
        command.append("--dont-force-G0")
    command.extend(
        [
            f"-G{small_data_limit}",
            "-o",
            str(object_file),
        ]
    )
    run_checked(command, stdin_path=assembly)


def assemble_compiler_output_gnu_as(
    toolchain: Toolchain,
    assembly: Path,
    object_file: Path,
    small_data_limit: int,
) -> None:
    gas_assembly = assembly.with_suffix(".gas.s")
    gas_assembly.write_text(GNU_AS_MOVE_PROLOGUE + assembly.read_text())
    run_checked(
        [
            str(toolchain.binutils["as"]),
            "-EL",
            "-march=r3000",
            "-mtune=r3000",
            f"-G{small_data_limit}",
            "-no-pad-sections",
            "-o",
            str(object_file),
            str(gas_assembly),
        ]
    )


def assemble_mips_source(
    toolchain: Toolchain,
    source: Path,
    object_file: Path,
    small_data_limit: int,
    include_directories: Iterable[Path] = (),
    dependency_file: Path | None = None,
) -> None:
    command = [str(toolchain.binutils["as"]), f"-G{small_data_limit}"]
    command.extend(f"-I{path}" for path in include_directories)
    if dependency_file is not None:
        command.extend(["--MD", str(dependency_file)])
    command.extend(["-o", str(object_file), str(source)])
    run_checked(command)


def dependency_inputs(path: Path) -> list[str]:
    text = path.read_text().replace("\\\n", " ")
    try:
        _, values = text.split(":", 1)
    except ValueError as exc:
        raise MatchError(f"invalid dependency file: {path}") from exc
    return [str(repository_path(v).relative_to(ROOT)) for v in values.split()]


def build_object(
    toolchain: Toolchain,
    unit: dict[str, Any],
    source: Path,
    output: Path,
) -> tuple[Path, list[str]]:
    output.parent.mkdir(parents=True, exist_ok=True)
    object_file = output.with_suffix(".o")
    dependency_file = output.with_suffix(".d")
    includes = [repository_path(path) for path in unit.get("include_directories", [])]
    if source.suffix.lower() == ".c":
        assembly = output.with_suffix(".s")
        flags = list(unit.get("compiler_flags", []))
        rel = str(source.relative_to(ROOT))
        if "source_flags" in unit:
            flags.extend(unit["source_flags"].get(rel, []))
        compile_c(
            toolchain,
            source,
            assembly,
            flags,
            includes,
            [repository_path(path) for path in unit.get("forced_includes", [])],
            dependency_file,
        )
        if unit.get("normalize_directives", False):
            normalize_compiler_directives(assembly)
        assembler = unit.get("assembler", "maspsx")
        if "source_assemblers" in unit:
            assembler = unit["source_assemblers"].get(rel, assembler)
        if assembler == "gnu-as":
            assemble_compiler_output_gnu_as(
                toolchain, assembly, object_file, int(unit["small_data_limit"])
            )
        elif assembler == "maspsx":
            assemble_compiler_output(
                toolchain,
                assembly,
                object_file,
                unit.get("aspsx_version", toolchain.default_aspsx_version),
                int(unit["small_data_limit"]),
                force_g0=bool(unit.get("maspsx_force_g0", False)),
            )
        else:
            raise MatchError(f"unsupported assembler {assembler!r}")
    elif source.suffix.lower() == ".s":
        assemble_mips_source(
            toolchain,
            source,
            object_file,
            int(unit["small_data_limit"]),
            includes,
            dependency_file,
        )
    else:
        raise MatchError(f"unsupported source: {source}")
    return object_file, dependency_inputs(dependency_file)


def extract_binary_section(
    toolchain: Toolchain,
    source: Path,
    section: str,
    output: Path,
) -> None:
    run_checked(
        [
            str(toolchain.binutils["objcopy"]),
            "-O",
            "binary",
            "-j",
            section,
            str(source),
            str(output),
        ]
    )


def load_symbol_file(path: Path) -> dict[str, int]:
    symbols: dict[str, int] = {}
    for line_number, line in enumerate(path.read_text().splitlines(), 1):
        value = line.split("//", 1)[0].strip()
        if not value:
            continue
        fields = value.split()
        if len(fields) > 2 and fields[1] == "------":
            continue
        if len(fields) != 2 or not re.fullmatch(r"[0-9a-fA-F]{8}", fields[0]):
            raise MatchError(f"invalid symbol at {path}:{line_number}: {line}")
        name = fields[1]
        if name in symbols:
            raise MatchError(f"duplicate symbol {name!r} in {path}")
        symbols[name] = int(fields[0], 16)
    return symbols


def extract_elf_global_symbols(objdump: Path, elf_path: Path) -> dict[str, int]:
    """Return all strong defined global symbol addresses from a linked ELF."""
    stdout = command_output([str(objdump), "-t", str(elf_path)])
    symbols: dict[str, int] = {}
    for line in stdout.splitlines():
        match = re.match(
            r"^([0-9a-f]{8}) (.{7}) (\S+)\s+[0-9a-f]+\s+(?:\.\S+\s+)?(\S+)\s*$",
            line,
        )
        if not match:
            continue
        addr_hex, flags, section, name = (
            match.group(1),
            match.group(2),
            match.group(3),
            match.group(4),
        )
        if flags[0] == "g" and flags[1] != "w" and section not in ("*UND*", "*ABS*"):
            symbols[name] = int(addr_hex, 16)
    return symbols


def write_symbol_script(
    source: Path,
    destination: Path,
    extra_symbols: dict[str, int] | None = None,
) -> None:
    """Expose retail addresses only for names the artifact does not define."""
    symbols = load_symbol_file(source)
    if extra_symbols:
        for name, address in extra_symbols.items():
            if name in symbols and symbols[name] != address:
                raise MatchError(
                    f"conflicting address for overlay symbol {name!r}: "
                    f"0x{symbols[name]:08x} vs 0x{address:08x}"
                )
            symbols[name] = address
    destination.write_text(
        "".join(
            f"PROVIDE({name} = 0x{address:08x});\n"
            for name, address in sorted(symbols.items())
        )
    )


def mismatch_offsets(expected: bytes, actual: bytes, limit: int = 16) -> list[int]:
    offsets = [
        index
        for index, (left, right) in enumerate(zip(expected, actual))
        if left != right
    ]
    if len(actual) != len(expected):
        offsets.extend(
            range(min(len(actual), len(expected)), max(len(actual), len(expected)))
        )
    return offsets[:limit]


def binary_comparison(expected: bytes, actual: bytes) -> dict[str, Any]:
    matching_bytes = sum(left == right for left, right in zip(expected, actual))
    compared_size = max(len(expected), len(actual))
    matching_words = sum(
        actual[index : index + 4] == expected[index : index + 4]
        for index in range(0, len(expected), 4)
        if len(actual[index : index + 4]) == 4
    )
    return {
        "expected_size": len(expected),
        "candidate_size": len(actual),
        "matching_bytes": matching_bytes,
        "matching_words": matching_words,
        "total_words": len(expected) // 4,
        "matching_byte_percent": matching_bytes * 100 / compared_size
        if compared_size
        else 100.0,
        "expected_sha256": sha256_bytes(expected),
        "candidate_sha256": sha256_bytes(actual),
        "first_mismatch_offsets": mismatch_offsets(expected, actual),
        "exact": actual == expected,
    }


def normalized_objdump(command: list[str]) -> str:
    output = command_output(command)
    instruction = re.compile(r"^[0-9a-f]+:\s")
    lines = [line.rstrip() for line in output.splitlines() if instruction.match(line)]
    return "\n".join(lines) + "\n"


def diff_disassembly(
    toolchain: Toolchain,
    expected_bytes: bytes,
    candidate_bytes: bytes,
    load_address: int,
    expected_label: str,
    candidate_label: str,
) -> str:
    """Return a unified MIPS3000 disassembly diff between expected and candidate bytes."""
    with tempfile.TemporaryDirectory() as tmpdir:
        tmp = Path(tmpdir)
        exp_path = tmp / "expected.bin"
        cand_path = tmp / "candidate.bin"
        exp_path.write_bytes(expected_bytes)
        cand_path.write_bytes(candidate_bytes)
        base_cmd = [
            str(toolchain.binutils["objdump"]),
            "-D",
            "-b",
            "binary",
            "-m",
            "mips:3000",
            "-EL",
            f"--adjust-vma=0x{load_address:08x}",
        ]
        exp_asm = normalized_objdump([*base_cmd, str(exp_path)])
        cand_asm = normalized_objdump([*base_cmd, str(cand_path)])
        return "".join(
            difflib.unified_diff(
                exp_asm.splitlines(keepends=True),
                cand_asm.splitlines(keepends=True),
                fromfile=expected_label,
                tofile=candidate_label,
            )
        )

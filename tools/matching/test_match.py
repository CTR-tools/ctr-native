from __future__ import annotations

import copy
import ctypes
import hashlib
import io
import json
import struct
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import disc as ctr_disc
import exe_link as ctr_exe_link
import match as cli
import pipeline as ctr_match
import psx_build as ctr_psx_build


class PipelineTests(unittest.TestCase):
    def test_psx_exe_header_contract(self) -> None:
        artifact = {
            "id": "exe",
            "load_address": "0x80010000",
            "mapped_file_offset": "0x800",
            "mapped_size": "0x7d800",
            "header": {
                "entrypoint": "0x8007793c",
                "global_pointer": "0x00000000",
                "stack_pointer": "0x801ffff0",
                "region_marker": "Sony Computer Entertainment Inc. for North America area",
            },
        }
        header = ctr_exe_link.build_psx_exe_header(artifact, 0x7D800)
        self.assertEqual(len(header), 0x800)
        self.assertTrue(
            header[0x4C:].startswith(
                b"Sony Computer Entertainment Inc. for North America area\x00"
            )
        )
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "SCUS_944.26"
            path.write_bytes(header)
            self.assertEqual(ctr_match.check_psx_exe_header(path, artifact), [])

        with self.assertRaises(ctr_match.MatchError):
            ctr_exe_link.build_psx_exe_header(artifact, 0x7D804)
        with self.assertRaises(ctr_match.MatchError):
            ctr_exe_link.build_psx_exe_header(
                {**artifact, "mapped_file_offset": "0x400"}, 0x7D800
            )
        with self.assertRaises(ctr_match.MatchError):
            ctr_exe_link.build_psx_exe_header(
                {
                    **artifact,
                    "header": {**artifact["header"], "region_marker": "A" * 0x800},
                },
                0x7D800,
            )

    def test_resolve_exe_units_applies_defaults_and_rejects_duplicates(self) -> None:
        manifest = {
            "exe": {
                "defaults": {
                    "include_directories": ["include"],
                    "compiler_flags": ["-O2", "-G8", "-msoft-float"],
                    "small_data_limit": 8,
                    "assembler": "maspsx",
                    "aspsx_version": "2.77",
                    "normalize_directives": True,
                },
                "units": [
                    "game/a.c",
                    {"id": "game/a.c#2", "source": "game/a.c", "assembler": "gnu-as", "small_data_limit": 0},
                    "game/b.s",
                ],
            }
        }
        units = ctr_match.resolve_exe_units(manifest)
        self.assertEqual([u["id"] for u in units], ["game/a.c", "game/a.c#2", "game/b.s"])
        self.assertEqual(units[0]["assembler"], "maspsx")
        self.assertEqual(units[1]["assembler"], "gnu-as")
        self.assertEqual(units[1]["small_data_limit"], 0)
        self.assertEqual(units[2]["assembler"], "gas")
        self.assertFalse(units[2]["normalize_directives"])

        dup = copy.deepcopy(manifest)
        dup["exe"]["units"].append("game/a.c")
        with self.assertRaisesRegex(ctr_match.MatchError, "duplicate"):
            ctr_match.resolve_exe_units(dup)

        bad_asm = copy.deepcopy(manifest)
        bad_asm["exe"]["units"] = [{"source": "game/a.c", "assembler": "bogus"}]
        with self.assertRaisesRegex(ctr_match.MatchError, "unsupported assembler"):
            ctr_match.resolve_exe_units(bad_asm)

        for bad_unit in (123, ["game/a.c"], {}):
            bad_m = copy.deepcopy(manifest)
            bad_m["exe"]["units"] = [bad_unit]
            with self.subTest(bad_unit=bad_unit), self.assertRaises(ctr_match.MatchError):
                ctr_match.resolve_exe_units(bad_m)

    def test_resolve_exe_units_applies_profiles_and_extra_compiler_flags(self) -> None:
        manifest = {
            "exe": {
                "defaults": {
                    "include_directories": ["include"],
                    "compiler_flags": ["-O2", "-G8", "-msoft-float"],
                    "small_data_limit": 8,
                    "assembler": "maspsx",
                    "aspsx_version": "2.77",
                    "normalize_directives": True,
                },
                "profiles": {
                    "psx_sdk_gas": {
                        "compiler_flags": ["-O2", "-G0", "-msoft-float", "-mno-split-addresses"],
                        "small_data_limit": 0,
                        "assembler": "gnu-as",
                    }
                },
                "units": [
                    {"source": "game/a.c", "extra_compiler_flags": ["-fno-crossjumping"]},
                    {"source": "game/sdk.c", "profile": "psx_sdk_gas", "extra_compiler_flags": ["-fno-builtin"]},
                ],
            }
        }
        units = ctr_match.resolve_exe_units(manifest)
        self.assertEqual(units[0]["compiler_flags"], ["-O2", "-G8", "-msoft-float", "-fno-crossjumping"])
        self.assertEqual(units[0]["small_data_limit"], 8)
        self.assertEqual(units[1]["compiler_flags"], ["-O2", "-G0", "-msoft-float", "-mno-split-addresses", "-fno-builtin"])
        self.assertEqual(units[1]["small_data_limit"], 0)
        self.assertEqual(units[1]["assembler"], "gnu-as")

        bad_prof = copy.deepcopy(manifest)
        bad_prof["exe"]["units"] = [{"source": "game/a.c", "profile": "missing"}]
        with self.assertRaisesRegex(ctr_match.MatchError, "unknown exe profile"):
            ctr_match.resolve_exe_units(bad_prof)

        conflict = copy.deepcopy(manifest)
        conflict["exe"]["units"] = [
            {"source": "game/a.c", "compiler_flags": ["-O2"], "extra_compiler_flags": ["-G0"]}
        ]
        with self.assertRaisesRegex(ctr_match.MatchError, "cannot specify both"):
            ctr_match.resolve_exe_units(conflict)

    def test_normalize_compiler_directives_closes_sdata_and_drops_expr_extern(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            asm = Path(directory) / "unit.s"
            asm.write_text(
                "\t.extern\tsdata_static+16,4\n"
                "\t.extern\t20($gp),4\n"
                "\t.section .sdata,\"aw\",@progbits\n"
                "\t.word\t0\n"
                "\t.section .sdata,\"aw\",@progbits\n"
                "\t.word\t1\n"
                "\t.section .foo,\"ax\"\n"
                "\tjr $ra\n"
            )
            ctr_match.normalize_compiler_directives(asm)
            self.assertEqual(
                asm.read_text(),
                "\t.sdata\n\t.word\t0\n\t.word\t1\n\t.text\n\t.section .foo,\"ax\"\n\tjr $ra\n",
            )

    def test_normalize_compiler_directives_registers_named_sdata_sizes(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            asm = Path(directory) / "named.s"
            asm.write_text(
                "\t.section .sdata.foo,\"aw\",@progbits\n"
                "foo:\n"
                "\t.word\t42\n"
                "\t.section .sbss.bar,\"aw\",@progbits\n"
                "bar:\n"
                "\t.byte\t0\n"
                "\t.space\t7\n"
                "\t.section .fn,\"ax\"\n"
                "\tjr $ra\n"
            )
            ctr_match.normalize_compiler_directives(asm)
            text = asm.read_text()
            self.assertIn("\t.sdata\n\t.size\tfoo,4\n\t.size\tbar,8\n\t.text\n", text)

    def test_assemble_compiler_output_toggles_dont_force_g0(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            tc = SimpleNamespace(maspsx=root / "maspsx.py", binutils={"as": root / "as"})
            calls: list[list[str]] = []

            def fake_run(cmd, **_kwargs):
                calls.append(list(cmd))

            with mock.patch.object(ctr_match, "run_checked", side_effect=fake_run):
                ctr_match.assemble_compiler_output(tc, root / "a.s", root / "a.o", "2.77", 8)
                ctr_match.assemble_compiler_output(
                    tc, root / "b.s", root / "b.o", "2.77", 8, force_g0=True
                )

            self.assertIn("--dont-force-G0", calls[0])
            self.assertNotIn("--dont-force-G0", calls[1])

    def test_load_symbol_file_parses_and_rejects_duplicates_or_malformed(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            syms = Path(directory) / "syms.txt"
            syms.write_text("// comment\n80010000 start\n80010010 ------ skip\n80010020 foo\n")
            self.assertEqual(
                ctr_match.load_symbol_file(syms),
                {"start": 0x80010000, "foo": 0x80010020},
            )
            syms.write_text("80010000 dup\n80010004 dup\n")
            with self.assertRaisesRegex(ctr_match.MatchError, "duplicate"):
                ctr_match.load_symbol_file(syms)
            syms.write_text("nothex bad\n")
            with self.assertRaisesRegex(ctr_match.MatchError, "invalid symbol"):
                ctr_match.load_symbol_file(syms)

    def test_build_object_routes_maspsx_gnu_as_and_mips_asm(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "core.c").write_text("int a(void) { return 0; }\n")
            (root / "gas.c").write_text("int b(void) { return 1; }\n")
            (root / "raw.s").write_text(".text\n")
            tools = SimpleNamespace(default_aspsx_version="2.77")

            def fake_compile(_tc, _src, asm, _flags, _inc, _fi, dep):
                asm.write_text("\t.text\n")
                dep.write_text("x.o: core.c\n")

            def fake_asm(_tc, _src, _obj, _g, _inc, dep):
                dep.write_text("x.o: raw.s\n")

            with (
                mock.patch.object(ctr_match, "ROOT", root),
                mock.patch.object(ctr_match, "compile_c", side_effect=fake_compile),
                mock.patch.object(ctr_match, "assemble_compiler_output") as mock_maspsx,
                mock.patch.object(ctr_match, "assemble_compiler_output_gnu_as") as mock_gas,
                mock.patch.object(ctr_match, "assemble_mips_source", side_effect=fake_asm) as mock_mips,
            ):
                ctr_match.build_object(
                    tools,
                    {"compiler_flags": ["-O2"], "small_data_limit": 8, "assembler": "maspsx"},
                    root / "core.c",
                    root / "out_core",
                )
                ctr_match.build_object(
                    tools,
                    {"compiler_flags": ["-O2"], "small_data_limit": 0, "assembler": "gnu-as"},
                    root / "gas.c",
                    root / "out_gas",
                )
                ctr_match.build_object(
                    tools,
                    {"small_data_limit": 0},
                    root / "raw.s",
                    root / "out_raw",
                )
                self.assertEqual(mock_maspsx.call_count, 1)
                self.assertEqual(mock_gas.call_count, 1)
                self.assertEqual(mock_mips.call_count, 1)

    def test_manifest_schema_v3_loads_and_references_existing_inputs(self) -> None:
        manifest = ctr_match.load_json(ctr_match.DEFAULT_MANIFEST)
        self.assertEqual(manifest["schema_version"], 3)
        units = ctr_match.resolve_exe_units(manifest)
        self.assertGreater(len(units), 300)
        for u in units:
            self.assertTrue(ctr_match.repository_path(u["source"]).is_file(), u["source"])
            for fi in u["forced_includes"]:
                self.assertTrue(ctr_match.repository_path(fi).is_file(), fi)
        overlays = ctr_match.overlay_targets(manifest)
        self.assertEqual(len(overlays), 13)
        for ov in overlays:
            self.assertTrue(ctr_match.repository_path(ov["linker_script"]).is_file())


class ExeLinkTests(unittest.TestCase):
    def test_obj_global_definitions_captures_typed_and_untyped_strong_globals(self) -> None:
        sample = "\n".join(
            [
                "SYMBOL TABLE:",
                "00000000 l    d  .text\t00000000 .text",
                "00000000 l     F .text\t00000010 local_fn",
                "00000000 g     F .foo\t00000020 typed_fn",
                "00000000 g     O .data\t00000004 typed_obj",
                "00000000 g       .data.untyped\t00000000 untyped_data",
                "00000000 g       .text\t00000000 .hidden hidden_sym",
                "00000000  w    F .bar\t00000010 weak_fn",
                "00000000 g       *ABS*\t00000000 abs_sym",
                "00000000         *UND*\t00000000 ext_sym",
            ]
        )
        with mock.patch.object(ctr_match, "command_output", return_value=sample):
            defs = ctr_exe_link._obj_global_definitions(Path("objdump"), Path("a.o"))
        self.assertEqual(
            defs,
            {
                "typed_fn": ".foo",
                "typed_obj": ".data",
                "untyped_data": ".data.untyped",
                "hidden_sym": ".text",
            },
        )

    def test_validate_placements_checks_bounds_size_and_overlaps(self) -> None:
        base = 0x80010000
        size = 0x100
        ctr_exe_link.validate_placements(
            [(base, 0x40, [], "text"), (base + 0x40, 0xC0, [], "data")],
            base,
            size,
        )
        for bad in (
            [(base - 4, 8, [], "text")],
            [(base + size - 4, 8, [], "text")],
            [(base, 0, [], "text")],
            [(base, 0x20, [], "text"), (base + 0x10, 0x20, [], "text")],
        ):
            with self.subTest(bad=bad), self.assertRaises(ctr_match.MatchError):
                ctr_exe_link.validate_placements(bad, base, size)

    def test_load_provided_symbols_merges_and_rejects_conflicts(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "base.txt").write_text("8008cf6c sdata_static\n80010000 foo\n")
            (root / "extra.txt").write_text("80010000 foo\n80010010 bar\n")
            with mock.patch.object(ctr_match, "ROOT", root):
                syms = ctr_exe_link.load_provided_symbols(
                    {"symbol_file": "base.txt", "extra_symbols_file": "extra.txt"}
                )
                self.assertEqual(syms["_gp"], 0x8008CF6C)
                self.assertEqual(syms["bar"], 0x80010010)

                (root / "extra.txt").write_text("80010004 foo\n")
                with self.assertRaisesRegex(ctr_match.MatchError, "conflicting"):
                    ctr_exe_link.load_provided_symbols(
                        {"symbol_file": "base.txt", "extra_symbols_file": "extra.txt"}
                    )


class DiscTests(unittest.TestCase):
    def test_msf_bcd_header_encodes_pregap_and_bounds(self) -> None:
        self.assertEqual(
            ctr_disc.msf_bcd_header(0)[12:16], bytes([0x00, 0x02, 0x00, 0x02])
        )
        self.assertEqual(
            ctr_disc.msf_bcd_header(75)[12:16], bytes([0x00, 0x03, 0x00, 0x02])
        )
        self.assertEqual(
            ctr_disc.msf_bcd_header(4350)[12:16], bytes([0x01, 0x00, 0x00, 0x02])
        )
        with self.assertRaises(ctr_match.MatchError):
            ctr_disc.msf_bcd_header(-1)
        with self.assertRaises(ctr_match.MatchError):
            ctr_disc.msf_bcd_header(100 * 60 * 75)

    def test_c_accelerator_matches_python_reference_sector_encoding(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            lib = ctr_disc.load_cdxa_accelerator(Path(directory))
            if lib is None:
                self.skipTest("no host C compiler available")
            subs = ctr_disc.SUB_DATA + ctr_disc.SUB_EOF_EOR
            user0 = bytes((i * 37 + 13) & 0xFF for i in range(2048))
            user1 = bytes((i * 91 + 7) & 0xFF for i in range(2048))
            out_buf = (ctypes.c_ubyte * (2 * 2352))()
            lib.cdxa_encode_m2f1_batch(24, 2, subs, user0 + user1, out_buf)
            c_out = memoryview(out_buf).tobytes()
            py_out = ctr_disc.encode_m2f1_sector(
                24, ctr_disc.SUB_DATA, user0
            ) + ctr_disc.encode_m2f1_sector(25, ctr_disc.SUB_EOF_EOR, user1)
            self.assertEqual(c_out, py_out)

            raw2336 = bytes((i * 19 + 3) & 0xFF for i in range(2336))
            wrap_buf = (ctypes.c_ubyte * 2352)()
            lib.cdxa_wrap_2336_batch(138441, 1, raw2336, wrap_buf)
            self.assertEqual(
                memoryview(wrap_buf).tobytes(),
                ctr_disc.wrap_2336_sector(138441, raw2336),
            )

    def test_iso9660_records_pvd_vdst_cue_and_input_validation(self) -> None:
        rec = ctr_disc.build_iso_dir_record(
            22, 2048, [99, 9, 27, 1, 0, 0, 0], 2, b"\x00", ctr_disc.XA_ATTR_DIR
        )
        self.assertEqual(len(rec), 0x30)
        self.assertEqual(rec[-14:], bytes.fromhex("000000008d555841000000000000"))

        l_sec, m_sec, pt_size = ctr_disc.build_path_tables([("", 22, 1), ("XA", 100, 1)])
        self.assertEqual((len(l_sec), len(m_sec), pt_size), (2048, 2048, 20))
        self.assertEqual(struct.unpack_from("<I", l_sec, 12)[0], 100)
        self.assertEqual(struct.unpack_from(">I", m_sec, 12)[0], 100)

        iso_meta = {
            "system_id": "PLAYSTATION",
            "volume_id": "SCUS-94426",
            "publisher_id": "SCEA",
            "application_id": "PLAYSTATION",
            "copyright_file_id": "SCEAI/NDI/UIS",
            "creation_date": "1999092701000000",
            "creation_tz": -16,
            "root_date": [99, 9, 27, 1, 0, 0, 0],
        }
        pvd = ctr_disc.build_iso_pvd(iso_meta, 100, 20, 22, 2048)
        self.assertEqual((len(pvd), pvd[0:6], pvd[829], pvd[1024:1032]), (2048, b"\x01CD001", 0xF0, b"CD-XA001"))
        self.assertEqual(ctr_disc.build_iso_vdst()[:7], b"\xffCD001\x01")

        zsec = ctr_disc.encode_zero_mode2_sector(12, ctr_disc.SUB_EMPTY_M2F2)
        self.assertEqual((len(zsec), zsec[16:24], zsec[24:]), (2352, ctr_disc.SUB_EMPTY_M2F2 * 2, b"\x00" * (2352 - 24)))

        self.assertEqual(
            ctr_disc.build_cue_sheet("ctr-u.bin"),
            'FILE "ctr-u.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n',
        )
        for bad_name in ("", 'bad"name.bin', "bad\nname.bin"):
            with self.assertRaises(ctr_match.MatchError):
                ctr_disc.build_cue_sheet(bad_name)

        for bad_meta in (
            {**iso_meta, "root_date": [99, 9, 27]},
            {**iso_meta, "creation_tz": 300},
            {**iso_meta, "creation_tz": True},
            {**iso_meta, "volume_id": "NON\u00e9ASCII"},
            {**iso_meta, "creation_date": "1999"},
        ):
            with self.assertRaises(ctr_match.MatchError):
                ctr_disc.build_iso_pvd(bad_meta, 100, 20, 22, 2048)

    def test_single_file_disc_round_trip_and_checksum_guards(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            refs = root / "assets"
            build = root / "build"
            (refs / "bigfile" / "levels").mkdir(parents=True)
            (refs / "XA").mkdir(parents=True)
            (build / "reconstructed" / "bigfile" / "overlays").mkdir(parents=True)

            lic_bytes = bytes((i * 17 + 1) & 0xFF for i in range(12 * 2336))
            (refs / "license_data.dat").write_bytes(lic_bytes)
            (refs / "SYSTEM.CNF").write_bytes(b"BOOT = cdrom:\\SCUS_944.26;1\r\n")
            xa_bytes = bytes((i * 29 + 5) & 0xFF for i in range(2 * 2336))
            (refs / "XA" / "S00.XA").write_bytes(xa_bytes)
            lvl_bytes = b"LVL!" + bytes((i * 11) & 0xFF for i in range(300))
            (refs / "bigfile" / "levels" / "a.lev").write_bytes(lvl_bytes)

            ovl_bytes = b"OVL!" + bytes((i * 7) & 0xFF for i in range(2100))
            ovl_path = build / "reconstructed" / "bigfile" / "overlays" / "221.bin"
            ovl_path.write_bytes(ovl_bytes)
            ovl_sha = hashlib.sha256(ovl_bytes).hexdigest()

            exe_hdr = bytearray(0x800)
            exe_hdr[:8] = b"PS-X EXE"
            struct.pack_into(
                "<10I", exe_hdr, 0x10, 0x80010000, 0, 0x80010000, 0x800, 0, 0, 0, 0, 0x801FFFF0, 0
            )
            exe_bytes = bytes(exe_hdr) + b"CODE" + bytes((i * 3) & 0xFF for i in range(0x800 - 4))
            exe_path = build / "reconstructed" / "SCUS_944.26"
            exe_path.write_bytes(exe_bytes)
            exe_sha = hashlib.sha256(exe_bytes).hexdigest()

            bf_hdr = bytearray(2048)
            struct.pack_into("<II", bf_hdr, 0, 0, 3)
            struct.pack_into("<II", bf_hdr, 8, 1, len(lvl_bytes))
            struct.pack_into("<II", bf_hdr, 16, 2, 0)
            struct.pack_into("<II", bf_hdr, 24, 2, len(ovl_bytes))
            bf_bytes = (
                bytes(bf_hdr)
                + lvl_bytes
                + b"\x00" * (2048 - len(lvl_bytes))
                + ovl_bytes
                + b"\x00" * (4096 - len(ovl_bytes))
            )
            bf_sha = hashlib.sha256(bf_bytes).hexdigest()
            bf_path = build / "reconstructed" / "BIGFILe.bIg"
            bf_path.write_bytes(bf_bytes)

            disc_size = 35 * 2352
            layout_data = {
                "bigfile": {
                    "path": "BIGFILe.bIg",
                    "size": len(bf_bytes),
                    "sha256": bf_sha,
                    "header_sectors": 1,
                    "entries": [
                        {"path": "levels/a.lev"},
                        {"path": "empty.bin", "empty": True},
                        {"path": "overlays/221.bin", "overlay": "221"},
                    ],
                },
                "iso9660": {
                    "system_id": "PLAYSTATION",
                    "volume_id": "SINGLE-TEST",
                    "publisher_id": "TEST",
                    "application_id": "PLAYSTATION",
                    "copyright_file_id": "TEST",
                    "creation_date": "1999092701000000",
                    "creation_tz": 0,
                    "root_date": [99, 9, 27, 1, 0, 0, 0],
                    "license_path": "license_data.dat",
                    "empty_system_sectors": 4,
                    "postgap_sectors": 2,
                    "layout": [
                        {"path": "SYSTEM.CNF", "type": "m2f1", "date": [99, 2, 23, 17, 26, 4, 36], "source": "asset:SYSTEM.CNF"},
                        {"path": "SCUS_944.26", "type": "m2f1", "date": [99, 9, 7, 18, 39, 48, 36], "source": "reconstructed:exe"},
                        {"path": "BIGFILE.BIG", "type": "m2f1", "date": [99, 8, 17, 21, 25, 44, 36], "source": "reconstructed:bigfile"},
                        {"path": "XA", "type": "dir", "date": [99, 9, 2, 16, 56, 8, 36]},
                        {"path": "XA/S00.XA", "type": "xa", "date": [99, 9, 2, 16, 45, 26, 36], "source": "asset:XA/S00.XA"},
                    ],
                },
            }
            layout_path = root / "metadata" / "retail" / "test" / "disc_layout.json"
            layout_path.parent.mkdir(parents=True)
            layout_path.write_text(json.dumps(layout_data))

            manifest = {
                "target": "test",
                "artifacts": [
                    {"id": "disc", "kind": "raw-disc", "path": "ctr-u.bin", "size": disc_size, "sha256": ""},
                    {
                        "id": "exe",
                        "kind": "ps-x-exe",
                        "path": "SCUS_944.26",
                        "size": len(exe_bytes),
                        "sha256": exe_sha,
                        "load_address": "0x80010000",
                        "mapped_file_offset": "0x800",
                        "mapped_size": "0x800",
                        "header": {
                            "entrypoint": "0x80010000",
                            "global_pointer": "0x0",
                            "stack_pointer": "0x801ffff0",
                        },
                    },
                    {
                        "id": "221",
                        "kind": "overlay",
                        "path": "bigfile/overlays/221.bin",
                        "size": len(ovl_bytes),
                        "sha256": ovl_sha,
                        "load_address": "0x80020000",
                        "mapped_file_offset": "0x0",
                        "mapped_size": hex(len(ovl_bytes)),
                    },
                ],
            }

            with (
                mock.patch.object(ctr_match, "ROOT", root),
                mock.patch.object(ctr_match, "BUILD", build),
            ):
                # Python fallback vs C accelerator parity.
                with mock.patch.object(ctr_disc, "load_cdxa_accelerator", return_value=None):
                    py_res = ctr_disc.pack_disc(
                        manifest, None, refs, layout_path=layout_path, skip_build=True
                    )
                py_bytes = (build / "reconstructed" / "ctr-u.bin").read_bytes()
                manifest["artifacts"][0]["sha256"] = py_res["candidate_sha256"]

                c_res = ctr_disc.pack_disc(
                    manifest, None, refs, layout_path=layout_path, skip_build=True
                )
                self.assertTrue(c_res["exact"])
                self.assertEqual((build / "reconstructed" / "ctr-u.bin").read_bytes(), py_bytes)
                self.assertTrue((build / "reconstructed" / "ctr-u.cue").is_file())

                # Single-file ctr-u.bin round-trip (directory & direct file path).
                single_dir = root / "single_only"
                single_dir.mkdir()
                single_disc = single_dir / "ctr-u.bin"
                single_disc.write_bytes(py_bytes)

                for ref_arg in (single_dir, single_disc):
                    ver = ctr_match.verify_references(manifest, ref_arg)
                    self.assertEqual([item["errors"] for item in ver], [[], [], []])
                    bf_path.unlink()
                    bf_res = ctr_disc.pack_bigfile(
                        manifest, None, ref_arg, layout_path=layout_path, skip_build=True
                    )
                    self.assertTrue(bf_res["exact"])
                    self.assertEqual(bf_path.read_bytes(), bf_bytes)

                    rebuilt = build / "reconstructed" / "ctr-u.bin"
                    rebuilt.unlink()
                    disc_res = ctr_disc.pack_disc(
                        manifest, None, ref_arg, layout_path=layout_path, skip_build=True
                    )
                    self.assertTrue(disc_res["exact"])
                    self.assertEqual(rebuilt.read_bytes(), py_bytes)

                # Tampering with reconstructed overlay/EXE/BIGFILE raises MatchError.
                ovl_path.write_bytes(b"X" * len(ovl_bytes))
                with self.assertRaisesRegex(ctr_match.MatchError, "checksum"):
                    ctr_disc.pack_bigfile(
                        manifest, None, single_disc, layout_path=layout_path, skip_build=True
                    )
                ovl_path.write_bytes(ovl_bytes)

                exe_path.write_bytes(b"Y" * len(exe_bytes))
                with self.assertRaisesRegex(ctr_match.MatchError, "SCUS_944.26"):
                    ctr_disc.pack_disc(
                        manifest, None, single_disc, layout_path=layout_path, skip_build=True
                    )
                exe_path.write_bytes(exe_bytes)

                # Self-overwrite guard.
                with self.assertRaisesRegex(ctr_match.MatchError, "identical"):
                    ctr_disc.pack_disc(
                        manifest,
                        None,
                        build / "reconstructed" / "ctr-u.bin",
                        layout_path=layout_path,
                        skip_build=True,
                    )

    def test_disc_reader_and_stream_writers_reject_corrupt_inputs(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            bad_pvd = root / "bad_pvd.bin"
            bad_pvd.write_bytes(b"\x00" * (23 * 2352))
            with self.assertRaisesRegex(ctr_disc.DiscReadError, "PVD"):
                ctr_disc.DiscImageReader(bad_pvd)

            def write_minimal_disc(
                path: Path, root_dir: bytes, extra_secs: dict[int, bytes] | None = None
            ) -> None:
                buf = bytearray(24 * 2352)
                pvd = bytearray(2048)
                pvd[0] = 1
                pvd[1:6] = b"CD001"
                pvd[6] = 1
                struct.pack_into("<I", pvd, 156 + 2, 22)
                struct.pack_into("<I", pvd, 156 + 10, 2048)
                buf[16 * 2352 + 24 : 16 * 2352 + 24 + 2048] = pvd
                buf[22 * 2352 + 24 : 22 * 2352 + 24 + len(root_dir)] = root_dir
                for lba, data in (extra_secs or {}).items():
                    buf[lba * 2352 + 24 : lba * 2352 + 24 + len(data)] = data
                path.write_bytes(bytes(buf))

            bad_nlen_rec = bytearray(36)
            bad_nlen_rec[0] = 36
            bad_nlen_rec[32] = 10
            write_minimal_disc(root / "bad_nlen.bin", bytes(bad_nlen_rec))
            with self.assertRaisesRegex(ctr_disc.DiscReadError, "name length"):
                ctr_disc.DiscImageReader(root / "bad_nlen.bin")

            cyc_rec = ctr_disc.build_iso_dir_record(
                22, 2048, [99, 9, 27, 1, 0, 0, 0], 2, b"LOOP", ctr_disc.XA_ATTR_DIR
            )
            write_minimal_disc(root / "cyclic.bin", cyc_rec)
            with self.assertRaisesRegex(ctr_disc.DiscReadError, "cyclic"):
                ctr_disc.DiscImageReader(root / "cyclic.bin")

            bf_rec = ctr_disc.build_iso_dir_record(
                23, 2048, [99, 9, 27, 1, 0, 0, 0], 0, b"BIGFILE.BIG;1", ctr_disc.XA_ATTR_M2F1
            )
            write_minimal_disc(root / "bad_bf.bin", bf_rec, {23: struct.pack("<II", 0, 1000)})
            reader = ctr_disc.DiscImageReader(root / "bad_bf.bin")
            with self.assertRaisesRegex(ctr_disc.DiscReadError, "BIGFILE"):
                reader.bigfile_entries()
            with self.assertRaisesRegex(ctr_disc.DiscReadError, "bounds"):
                list(reader.iter_m2f1_user_chunks(23, 4096))
            with self.assertRaisesRegex(ctr_disc.DiscReadError, "bounds"):
                list(reader.iter_2336_chunks(23, 2))
            with self.assertRaisesRegex(ctr_match.MatchError, "sector-aligned"):
                ctr_disc._write_m2f1_chunks(
                    io.BytesIO(), hashlib.sha256(), 23, iter([b"abc", b"x" * 2048]), 4096, None
                )
            with self.assertRaisesRegex(ctr_match.MatchError, "non-multiple"):
                ctr_disc._write_2336_chunks(
                    io.BytesIO(), hashlib.sha256(), 23, iter([b"short"]), 1, None
                )


class PsxBuildAndCliTests(unittest.TestCase):
    def test_compile_deduplication_cache_invalidation_and_collision_detection(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root / "build"
            (root / "game").mkdir()
            (root / "include").mkdir()
            hdr = root / "include" / "shared.h"
            src = root / "game" / "unit.c"
            hdr.write_text("#define VAL 1\n")
            src.write_text('#include "shared.h"\nint f(void) { return VAL; }\n')

            manifest = {
                "target": "test",
                "toolchain": {"compiler": {"version": "2.8.1"}},
                "artifacts": [
                    {
                        "id": "exe",
                        "kind": "ps-x-exe",
                        "path": "SCUS_944.26",
                        "size": 4,
                        "sha256": "a" * 64,
                        "load_address": "0x80010000",
                        "mapped_file_offset": "0x800",
                        "mapped_size": "0x800",
                    }
                ],
                "exe": {
                    "defaults": {
                        "include_directories": ["include"],
                        "compiler_flags": ["-O2", "-G8", "-msoft-float"],
                        "small_data_limit": 8,
                        "assembler": "maspsx",
                        "aspsx_version": "2.77",
                        "normalize_directives": True,
                    },
                    "units": [
                        "game/unit.c",
                        {"id": "game/unit.c#2", "source": "game/unit.c"},
                    ],
                },
                "overlays": [],
            }
            tc = SimpleNamespace(default_aspsx_version="2.77")
            compile_calls: list[Path] = []

            def fake_build_object(_tc, _unit, _source_path: Path, out_stem: Path):
                compile_calls.append(out_stem)
                obj = out_stem.with_suffix(".o")
                obj.parent.mkdir(parents=True, exist_ok=True)
                obj.write_bytes(b"OBJ:" + hdr.read_bytes())
                return obj, ["game/unit.c", "include/shared.h"]

            fake_exe = {
                "artifact": "exe",
                "output_path": "build/reconstructed/SCUS_944.26",
                "expected_size": 4,
                "candidate_size": 4,
                "expected_sha256": "a" * 64,
                "candidate_sha256": "a" * 64,
                "exact": True,
            }

            with (
                mock.patch.object(ctr_match, "ROOT", root),
                mock.patch.object(ctr_match, "BUILD", build),
                mock.patch.object(ctr_match, "build_object", side_effect=fake_build_object),
                mock.patch.object(
                    ctr_match,
                    "reference_root",
                    side_effect=AssertionError("build_psx must not touch retail references"),
                ),
                mock.patch.object(
                    ctr_exe_link, "link_full_exe", return_value=fake_exe
                ) as link_mock,
            ):
                r1 = ctr_psx_build.build_psx(manifest, tc, jobs=2, exe_only=True)
                self.assertTrue(r1["exact"])
                self.assertEqual((r1["unique_units"], r1["compiled_units"], len(compile_calls)), (1, 1, 1))
                self.assertEqual(link_mock.call_args.kwargs["references"], None)
                self.assertEqual(link_mock.call_args.kwargs["jobs"], 2)

                obj_a = build / "exe_objects/game/unit.o"
                obj_b = build / "exe_objects/game/unit__v2.o"
                self.assertEqual(obj_a.read_bytes(), obj_b.read_bytes())

                r2 = ctr_psx_build.build_psx(manifest, tc, jobs=2, exe_only=True)
                self.assertEqual((r2["compiled_units"], r2["cached_units"]), (0, 1))

                hdr.write_text("#define VAL 2\n")
                r3 = ctr_psx_build.build_psx(manifest, tc, jobs=2, exe_only=True)
                self.assertEqual(r3["compiled_units"], 1)
                self.assertIn(b"VAL 2", obj_b.read_bytes())

                with mock.patch.object(ctr_match, "pipeline_hash", return_value="changed-pipe"):
                    r4 = ctr_psx_build.build_psx(manifest, tc, jobs=2, exe_only=True)
                self.assertEqual(r4["compiled_units"], 1)

                (root / "game" / "unit.s").write_text(".text\n")
                clash = copy.deepcopy(manifest)
                clash["exe"]["units"] = ["game/unit.c", "game/unit.s"]
                with self.assertRaisesRegex(ctr_match.MatchError, "conflicting output object"):
                    ctr_psx_build.build_psx(clash, tc, jobs=2, exe_only=True)

                with self.assertRaises(ctr_match.MatchError):
                    ctr_psx_build.build_psx(manifest, tc, jobs=0, exe_only=True)

    def test_psx_build_and_match_cli_dispatch(self) -> None:
        tc_stub = SimpleNamespace(
            compiler_banner="2.8.1",
            compiler_hashes={"gcc": "0" * 64},
            maspsx_commit="1" * 40,
            maspsx_hashes={"maspsx.py": "2" * 64},
            assembler_banner="2.40",
            binutils_hashes={"as": "3" * 64},
        )
        bad_args = ctr_psx_build.build_parser().parse_args(["--exe-only", "--disc"])
        with (
            mock.patch.object(ctr_match, "load_json", return_value={"target": "test"}),
            mock.patch.object(ctr_match, "resolve_toolchain", return_value=tc_stub),
            redirect_stdout(io.StringIO()),
            self.assertRaisesRegex(ctr_match.MatchError, "--exe-only"),
        ):
            ctr_psx_build.run_cli(bad_args)

        ok_payload = {
            "workers": 4,
            "unique_units": 10,
            "compiled_units": 2,
            "cached_units": 8,
            "exe": {
                "output_path": "build/matching/ntsc-u-926/reconstructed/SCUS_944.26",
                "candidate_size": 516096,
                "expected_size": 516096,
                "candidate_sha256": "7b4aac0bf2f6" + "0" * 52,
                "exact": True,
            },
            "overlays": [],
            "exact": True,
        }
        disc_args = ctr_psx_build.build_parser().parse_args(["--disc", "/tmp/backup.bin"])
        bf_res = {
            "output_path": "build/matching/ntsc-u-926/reconstructed/BIGFILe.bIg",
            "candidate_size": 100,
            "expected_size": 100,
            "candidate_sha256": "a" * 64,
            "exact": True,
        }
        disc_res = {
            "output_path": "build/matching/ntsc-u-926/reconstructed/ctr-u.bin",
            "cue_path": "build/matching/ntsc-u-926/reconstructed/ctr-u.cue",
            "candidate_size": 200,
            "expected_size": 200,
            "candidate_sha256": "b" * 64,
            "sector_count": 257525,
            "accelerator": "cdxa_sector.c",
            "exact": True,
        }
        out = io.StringIO()
        with (
            mock.patch.object(ctr_match, "load_json", return_value={"target": "test"}),
            mock.patch.object(ctr_match, "resolve_toolchain", return_value=tc_stub),
            mock.patch.object(ctr_match, "reference_root", return_value=Path("/tmp/backup.bin")),
            mock.patch.object(ctr_psx_build, "build_psx", return_value=ok_payload),
            mock.patch.object(ctr_disc, "pack_bigfile", return_value=bf_res),
            mock.patch.object(ctr_disc, "pack_disc", return_value=disc_res),
            redirect_stdout(out),
        ):
            self.assertEqual(ctr_psx_build.run_cli(disc_args), 0)
        self.assertIn("ctr-u.cue", out.getvalue())

        # match.sh parser & parse_selected
        self.assertEqual(cli.build_parser().parse_args(["status"]).command, "status")
        self.assertEqual(cli.build_parser().parse_args(["diff", "232"]).target, "232")
        with self.assertRaises(ctr_match.MatchError):
            cli.parse_selected({"artifacts": [{"id": "exe"}]}, ["typo"])

        # cmd_status reports MATCH / DIFF / MISSING cleanly
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root / "build"
            recon = build / "reconstructed"
            recon.mkdir(parents=True)
            exe_bytes = b"EXE!"
            (recon / "SCUS_944.26").write_bytes(exe_bytes)
            manifest = {
                "target": "test",
                "artifacts": [
                    {
                        "id": "exe",
                        "kind": "ps-x-exe",
                        "path": "SCUS_944.26",
                        "size": len(exe_bytes),
                        "sha256": hashlib.sha256(exe_bytes).hexdigest(),
                    },
                    {
                        "id": "disc",
                        "kind": "raw-disc",
                        "path": "ctr-u.bin",
                        "size": 2352,
                        "sha256": "0" * 64,
                    },
                ],
            }
            status_out = io.StringIO()
            with (
                mock.patch.object(ctr_match, "ROOT", root),
                mock.patch.object(ctr_match, "BUILD", build),
                mock.patch.object(cli, "load_json", return_value=manifest),
                redirect_stdout(status_out),
            ):
                self.assertEqual(cli.cmd_status(cli.build_parser().parse_args(["status"])), 0)
            self.assertIn("MATCH   exe", status_out.getvalue())
            self.assertIn("MISSING disc", status_out.getvalue())

    def test_exe_symbol_range_bounds_and_clamping(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "layout.json").write_text(
                json.dumps(
                    {
                        "placements": [
                            {"address": "0x80010000", "size": 32, "kind": "text", "sections": [["u", ".fn_a"]]}
                        ]
                    }
                )
            )
            (root / "syms.txt").write_text(
                "80010000 fn_a\n800100f0 near_end\n80020000 bss_sym\n"
            )
            manifest = {
                "artifacts": [
                    {
                        "id": "exe",
                        "kind": "ps-x-exe",
                        "load_address": "0x80010000",
                        "mapped_size": "0x100",
                    }
                ],
                "exe": {
                    "layout_file": "layout.json",
                    "symbol_file": "syms.txt",
                },
            }
            with mock.patch.object(ctr_match, "ROOT", root):
                self.assertEqual(cli._exe_symbol_range(manifest, "fn_a"), (0x80010000, 32))
                # near_end is clamped to image_end (0x80010100), not bss_sym (0x80020000).
                self.assertEqual(cli._exe_symbol_range(manifest, "near_end"), (0x800100F0, 0x10))
                with self.assertRaisesRegex(ctr_match.MatchError, "outside mapped EXE"):
                    cli._exe_symbol_range(manifest, "bss_sym")
                with self.assertRaisesRegex(ctr_match.MatchError, "unknown EXE symbol"):
                    cli._exe_symbol_range(manifest, "no_such_sym")

    def test_write_symbol_script_merges_and_rejects_conflicts(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            syms = root / "syms.txt"
            dest = root / "out.ld"
            syms.write_text("80010000 fn_a\n8008d740 boolGhostsDrawing\n")
            ctr_match.write_symbol_script(
                syms,
                dest,
                {"boolGhostsDrawing": 0x8008D740, "GhostRecording": 0x8008FBF4},
            )
            text = dest.read_text()
            self.assertIn("PROVIDE(GhostRecording = 0x8008fbf4);\n", text)
            self.assertIn("PROVIDE(boolGhostsDrawing = 0x8008d740);\n", text)
            self.assertIn("PROVIDE(fn_a = 0x80010000);\n", text)
            with self.assertRaisesRegex(ctr_match.MatchError, "conflicting address"):
                ctr_match.write_symbol_script(
                    syms, dest, {"boolGhostsDrawing": 0x8008D744}
                )

    def test_extract_elf_global_symbols_filters_strong_defined_sections(self) -> None:
        fake_objdump = "\n".join(
            [
                "8008d740 g     O .image\t00000002 boolGhostsDrawing",
                "8008fbf4 g     O .bss_slot_1\t00000038 GhostRecording",
                "8008a480 g       *ABS*\t00000000 abs_alias",
                "00000000         *UND*\t00000000 extern_undef",
                "80010000 l     F .image\t00000010 local_helper",
                "80010010  w    F .image\t00000010 weak_helper",
            ]
        )
        with mock.patch.object(ctr_match, "command_output", return_value=fake_objdump):
            got = ctr_match.extract_elf_global_symbols(Path("objdump"), Path("exe.elf"))
        self.assertEqual(
            got,
            {
                "boolGhostsDrawing": 0x8008D740,
                "GhostRecording": 0x8008FBF4,
            },
        )


if __name__ == "__main__":
    unittest.main()

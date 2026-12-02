"""PlayStation CD-ROM XA Mode 2 ISO-9660 and BIGFILE reader and packager."""

from __future__ import annotations

import ctypes
import hashlib
import json
import shutil
import struct
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterator

import exe_link as ctr_exe_link
import pipeline as ctr_match
from pipeline import MatchError, Toolchain

SECTOR_USER_SIZE = 2048
SECTOR_2336_SIZE = 2336
SECTOR_RAW_SIZE = 2352
BATCH_SECTORS = 1024

USER_DATA_OFFSET = 24
PAYLOAD_2336_OFFSET = 16
PVD_LBA = 16


class DiscReadError(RuntimeError):
    """Error raised when reading or parsing a PlayStation CD-ROM disc image."""


@dataclass(frozen=True)
class IsoFileEntry:
    path: str
    lba: int
    size: int
    is_dir: bool
    is_xa: bool

    @property
    def sectors(self) -> int:
        return (self.size + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE


class DiscImageReader:
    """Lightweight read-only reader over a raw 2352-byte Mode 2 PlayStation disc image."""

    def __init__(self, disc_path: Path) -> None:
        self.path = disc_path
        if not disc_path.is_file():
            raise DiscReadError(f"disc image does not exist: {disc_path}")
        size = disc_path.stat().st_size
        if size < (PVD_LBA + 1) * SECTOR_RAW_SIZE or size % SECTOR_RAW_SIZE != 0:
            raise DiscReadError(
                f"invalid raw Mode 2 disc image size {size} for {disc_path}"
            )
        self.total_sectors = size // SECTOR_RAW_SIZE
        self._files: dict[str, IsoFileEntry] = {}
        self._bigfile_entries: list[tuple[int, int]] | None = None
        self._parse_iso9660()

    def _read_user_sector(self, stream: Any, lba: int) -> bytes:
        if lba < 0 or lba >= self.total_sectors:
            raise DiscReadError(f"sector LBA {lba} out of range (0..{self.total_sectors - 1})")
        stream.seek(lba * SECTOR_RAW_SIZE)
        raw = stream.read(SECTOR_RAW_SIZE)
        if len(raw) != SECTOR_RAW_SIZE:
            raise DiscReadError(f"short read at LBA {lba} in {self.path}")
        return raw[USER_DATA_OFFSET : USER_DATA_OFFSET + SECTOR_USER_SIZE]

    def _parse_iso9660(self) -> None:
        with self.path.open("rb") as stream:
            pvd = self._read_user_sector(stream, PVD_LBA)
            if pvd[0] != 1 or pvd[1:6] != b"CD001":
                raise DiscReadError(f"missing ISO-9660 PVD at LBA {PVD_LBA} in {self.path}")
            root_lba = struct.unpack_from("<I", pvd, 156 + 2)[0]
            root_size = struct.unpack_from("<I", pvd, 156 + 10)[0]
            self._walk_directory(stream, root_lba, root_size, "", set())

    def _walk_directory(
        self,
        stream: Any,
        lba: int,
        size: int,
        prefix: str,
        visited_lbas: set[int],
    ) -> None:
        if lba in visited_lbas:
            raise DiscReadError(f"cyclic ISO-9660 directory reference at LBA {lba}")
        nsecs = (size + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
        if nsecs <= 0 or lba < 0 or lba + nsecs > self.total_sectors:
            raise DiscReadError(
                f"ISO-9660 directory at LBA {lba} ({nsecs} sectors) out of disc bounds"
            )
        visited_lbas.add(lba)
        buf = b"".join(self._read_user_sector(stream, lba + i) for i in range(nsecs))
        pos = 0
        while pos < size:
            rec_len = buf[pos]
            if rec_len == 0:
                next_sec = ((pos // SECTOR_USER_SIZE) + 1) * SECTOR_USER_SIZE
                if next_sec >= size:
                    break
                pos = next_sec
                continue
            if pos + rec_len > len(buf) or rec_len < 34:
                raise DiscReadError(f"corrupt ISO-9660 directory record at LBA {lba}+{pos}")
            elba = struct.unpack_from("<I", buf, pos + 2)[0]
            esize = struct.unpack_from("<I", buf, pos + 10)[0]
            flags = buf[pos + 25]
            nlen = buf[pos + 32]
            if 33 + nlen > rec_len:
                raise DiscReadError(
                    f"ISO-9660 directory record name length {nlen} exceeds record length {rec_len} at LBA {lba}+{pos}"
                )
            raw_name = buf[pos + 33 : pos + 33 + nlen]
            if raw_name not in (b"\x00", b"\x01"):
                name = raw_name.decode("ascii", errors="replace").split(";")[0]
                full = f"{prefix}/{name}" if prefix else name
                is_dir = bool(flags & 2)
                su_off = pos + 33 + nlen + (0 if nlen % 2 else 1)
                is_xa = False
                if su_off + 14 <= pos + rec_len and buf[su_off + 6 : su_off + 8] == b"XA":
                    xa_attr = struct.unpack_from(">H", buf, su_off + 4)[0]
                    is_xa = bool(xa_attr & 0x3000)
                entry = IsoFileEntry(
                    path=full, lba=elba, size=esize, is_dir=is_dir, is_xa=is_xa
                )
                self._files[full.upper()] = entry
                if is_dir:
                    self._walk_directory(stream, elba, esize, full, visited_lbas)
            pos += rec_len

    def find_file(self, iso_path: str) -> IsoFileEntry:
        normalized = iso_path.replace("\\", "/").lstrip("/").upper()
        entry = self._files.get(normalized)
        if entry is None or entry.is_dir:
            raise DiscReadError(f"file {iso_path!r} not found in ISO-9660 image {self.path}")
        return entry

    def bigfile_entries(self) -> list[tuple[int, int]]:
        """Return [(abs_lba, byte_size), ...] for every entry inside BIGFILE.BIG."""
        if self._bigfile_entries is None:
            bf = self.find_file("BIGFILE.BIG")
            with self.path.open("rb") as stream:
                first = self._read_user_sector(stream, bf.lba)
                _unk0, count = struct.unpack_from("<II", first, 0)
                hdr_bytes = 8 + count * 8
                hdr_secs = (hdr_bytes + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
                if (
                    count == 0
                    or hdr_secs > bf.sectors
                    or bf.lba + hdr_secs > self.total_sectors
                ):
                    raise DiscReadError(f"invalid BIGFILE entry count {count} in {self.path}")
                header = first + b"".join(
                    self._read_user_sector(stream, bf.lba + i) for i in range(1, hdr_secs)
                )
            entries: list[tuple[int, int]] = []
            for idx in range(count):
                rel_sec, byte_size = struct.unpack_from("<II", header, 8 + idx * 8)
                entries.append((bf.lba + rel_sec, byte_size))
            self._bigfile_entries = entries
        return self._bigfile_entries

    def iter_m2f1_user_chunks(
        self, start_lba: int, byte_size: int, batch_sectors: int = BATCH_SECTORS
    ) -> Iterator[bytes]:
        """Yield Mode 2 Form 1 user-data chunks totaling byte_size bytes."""
        if byte_size < 0:
            raise DiscReadError(f"negative read size {byte_size}")
        if byte_size == 0:
            return
        total_secs = (byte_size + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
        if start_lba < 0 or start_lba + total_secs > self.total_sectors:
            raise DiscReadError(
                f"M2F1 read LBA {start_lba}..{start_lba + total_secs - 1} out of disc bounds"
            )
        remaining = byte_size
        cur_lba = start_lba
        with self.path.open("rb") as stream:
            stream.seek(cur_lba * SECTOR_RAW_SIZE)
            while remaining > 0:
                secs_left = (remaining + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
                batch = min(batch_sectors, secs_left)
                raw = stream.read(batch * SECTOR_RAW_SIZE)
                if len(raw) != batch * SECTOR_RAW_SIZE:
                    raise DiscReadError(f"short read at LBA {cur_lba} in {self.path}")
                out = bytearray(batch * SECTOR_USER_SIZE)
                for i in range(batch):
                    src_off = i * SECTOR_RAW_SIZE + USER_DATA_OFFSET
                    dst_off = i * SECTOR_USER_SIZE
                    out[dst_off : dst_off + SECTOR_USER_SIZE] = raw[
                        src_off : src_off + SECTOR_USER_SIZE
                    ]
                take = min(remaining, len(out))
                yield bytes(out[:take])
                remaining -= take
                cur_lba += batch

    def iter_2336_chunks(
        self, start_lba: int, sector_count: int, batch_sectors: int = BATCH_SECTORS
    ) -> Iterator[bytes]:
        """Yield raw 2336-byte Mode 2 sector payloads ([16:2352]) for sector_count sectors."""
        if sector_count < 0:
            raise DiscReadError(f"negative sector count {sector_count}")
        if sector_count == 0:
            return
        if start_lba < 0 or start_lba + sector_count > self.total_sectors:
            raise DiscReadError(
                f"2336 read LBA {start_lba}..{start_lba + sector_count - 1} out of disc bounds"
            )
        remaining = sector_count
        cur_lba = start_lba
        with self.path.open("rb") as stream:
            stream.seek(cur_lba * SECTOR_RAW_SIZE)
            while remaining > 0:
                batch = min(batch_sectors, remaining)
                raw = stream.read(batch * SECTOR_RAW_SIZE)
                if len(raw) != batch * SECTOR_RAW_SIZE:
                    raise DiscReadError(f"short read at LBA {cur_lba} in {self.path}")
                out = bytearray(batch * SECTOR_2336_SIZE)
                for i in range(batch):
                    src_off = i * SECTOR_RAW_SIZE + PAYLOAD_2336_OFFSET
                    dst_off = i * SECTOR_2336_SIZE
                    out[dst_off : dst_off + SECTOR_2336_SIZE] = raw[
                        src_off : src_off + SECTOR_2336_SIZE
                    ]
                yield bytes(out)
                remaining -= batch
                cur_lba += batch

    def read_m2f1_bytes(self, start_lba: int, byte_size: int) -> bytes:
        return b"".join(self.iter_m2f1_user_chunks(start_lba, byte_size))

    def read_iso_file_bytes(self, iso_path: str) -> bytes:
        entry = self.find_file(iso_path)
        return self.read_m2f1_bytes(entry.lba, entry.size)

    def read_bigfile_entry_bytes(self, index: int) -> bytes:
        entries = self.bigfile_entries()
        if index < 0 or index >= len(entries):
            raise DiscReadError(f"BIGFILE entry index {index} out of range (0..{len(entries) - 1})")
        abs_lba, byte_size = entries[index]
        return self.read_m2f1_bytes(abs_lba, byte_size)

CD_SYNC = b"\x00" + b"\xff" * 10 + b"\x00"
SUB_DATA = b"\x00\x00\x08\x00"
SUB_EOR = b"\x00\x00\x09\x00"
SUB_EOF_EOR = b"\x00\x00\x89\x00"
SUB_EMPTY_M2F2 = b"\x00\x00\x20\x00"
SUB_POSTGAP = b"\x00\x00\x00\x00"
XA_ATTR_DIR = 0x8D55
XA_ATTR_M2F1 = 0x0D55
XA_ATTR_XA = 0x3555

_EDC_LUT: list[int] | None = None
_ECC_F_LUT: list[int] | None = None
_ECC_B_LUT: list[int] | None = None


def _init_ecc_tables() -> tuple[list[int], list[int], list[int]]:
    global _EDC_LUT, _ECC_F_LUT, _ECC_B_LUT
    if _EDC_LUT is None or _ECC_F_LUT is None or _ECC_B_LUT is None:
        edc_lut = [0] * 256
        ecc_f_lut = [0] * 256
        ecc_b_lut = [0] * 256
        for i in range(256):
            edc = i
            for _ in range(8):
                edc = (edc >> 1) ^ (0xD8018001 if (edc & 1) else 0)
            edc_lut[i] = edc
            f = (i << 1) ^ (0x11D if (i & 0x80) else 0)
            ecc_f_lut[i] = f
            ecc_b_lut[i ^ f] = i
        _EDC_LUT = edc_lut
        _ECC_F_LUT = ecc_f_lut
        _ECC_B_LUT = ecc_b_lut
    return _EDC_LUT, _ECC_F_LUT, _ECC_B_LUT


MAX_BCD_FRAMES = 100 * 60 * 75


def _validate_lba_range(start_lba: int, count: int) -> None:
    if (
        isinstance(start_lba, bool)
        or not isinstance(start_lba, int)
        or isinstance(count, bool)
        or not isinstance(count, int)
    ):
        raise MatchError(f"invalid LBA range ({start_lba!r}, {count!r})")
    if start_lba < 0 or count < 0:
        raise MatchError(f"negative LBA range ({start_lba}, {count})")
    if count > 0 and (start_lba + count - 1) + 150 >= MAX_BCD_FRAMES:
        raise MatchError(
            f"LBA range {start_lba}..{start_lba + count - 1} exceeds BCD minute range"
        )


def _encode_ascii(text: Any, label: str) -> bytes:
    if not isinstance(text, str):
        raise MatchError(f"ISO-9660 {label} must be a string")
    try:
        return text.encode("ascii")
    except UnicodeEncodeError as exc:
        raise MatchError(f"ISO-9660 {label} must be ASCII: {text!r}") from exc


def _validate_date7(date7: Any, label: str) -> bytes:
    if (
        not isinstance(date7, (list, tuple))
        or len(date7) != 7
        or not all(
            isinstance(v, int) and not isinstance(v, bool) and 0 <= v <= 255
            for v in date7
        )
    ):
        raise MatchError(f"ISO-9660 {label} must be 7 byte values, got {date7!r}")
    return bytes(date7)


def msf_bcd_header(lba: int) -> bytes:
    """Encode 16-byte Mode 2 sync + BCD MSF + mode header for a logical sector."""
    _validate_lba_range(lba, 1)
    frames = lba + 150
    minutes = frames // (75 * 60)
    seconds = (frames // 75) % 60
    sector = frames % 75

    def bcd(val: int) -> int:
        return ((val // 10) << 4) | (val % 10)

    return CD_SYNC + bytes([bcd(minutes), bcd(seconds), bcd(sector), 2])


def _compute_ecc_block(
    src: bytearray,
    major_count: int,
    minor_count: int,
    major_mult: int,
    minor_inc: int,
    ecc_f_lut: list[int],
    ecc_b_lut: list[int],
) -> bytes:
    size = major_count * minor_count
    out = bytearray(major_count * 2)
    for major in range(major_count):
        index = (major >> 1) * major_mult + (major & 1)
        ecc_a = 0
        ecc_b = 0
        for _ in range(minor_count):
            temp = src[index]
            index += minor_inc
            if index >= size:
                index -= size
            ecc_a ^= temp
            ecc_b ^= temp
            ecc_a = ecc_f_lut[ecc_a]
        ecc_a = ecc_b_lut[ecc_f_lut[ecc_a] ^ ecc_b]
        out[major] = ecc_a
        out[major + major_count] = ecc_a ^ ecc_b
    return bytes(out)


def encode_m2f1_sector(lba: int, subheader4: bytes, user2048: bytes) -> bytes:
    """Pure-Python reference ECMA-130 / CD-ROM XA Mode 2 Form 1 sector encoder."""
    if len(subheader4) != 4:
        raise MatchError(f"subheader must be 4 bytes, got {len(subheader4)}")
    if len(user2048) != SECTOR_USER_SIZE:
        raise MatchError(f"user sector must be 2048 bytes, got {len(user2048)}")
    edc_lut, ecc_f_lut, ecc_b_lut = _init_ecc_tables()

    sec = bytearray(SECTOR_RAW_SIZE)
    sec[0:16] = msf_bcd_header(lba)
    sec[16:20] = subheader4
    sec[20:24] = subheader4
    sec[24:2072] = user2048

    edc = 0
    for byte in sec[16:2072]:
        edc = (edc >> 8) ^ edc_lut[(edc ^ byte) & 0xFF]
    struct.pack_into("<I", sec, 2072, edc)

    ecc_in = bytearray(2236)
    ecc_in[4:2064] = sec[16:2076]
    p_parity = _compute_ecc_block(ecc_in, 86, 24, 2, 86, ecc_f_lut, ecc_b_lut)
    sec[2076:2248] = p_parity
    ecc_in[2064:2236] = p_parity
    q_parity = _compute_ecc_block(ecc_in, 52, 43, 86, 88, ecc_f_lut, ecc_b_lut)
    sec[2248:2352] = q_parity
    return bytes(sec)


def wrap_2336_sector(lba: int, payload2336: bytes) -> bytes:
    """Wrap a 2336-byte Mode 2 XA/STR/license sector with sync + MSF + mode header."""
    if len(payload2336) != SECTOR_2336_SIZE:
        raise MatchError(f"2336-byte sector expected, got {len(payload2336)}")
    return msf_bcd_header(lba) + payload2336


def encode_zero_mode2_sector(lba: int, subheader4: bytes) -> bytes:
    """Encode an all-zero Mode 2 sector (empty system area or postgap)."""
    if len(subheader4) != 4:
        raise MatchError(f"subheader must be 4 bytes, got {len(subheader4)}")
    sec = bytearray(SECTOR_RAW_SIZE)
    sec[0:16] = msf_bcd_header(lba)
    sec[16:20] = subheader4
    sec[20:24] = subheader4
    return bytes(sec)


def load_cdxa_accelerator(build_dir: Path | None = None) -> ctypes.CDLL | None:
    """Compile and load tools/matching/cdxa_sector.c for fast batch sector encoding."""
    src_path = Path(__file__).with_name("cdxa_sector.c")
    compiler = shutil.which("cc") or shutil.which("gcc")
    if not src_path.is_file() or not compiler:
        return None
    cache_dir = (build_dir or (ctr_match.BUILD / "disc_pack"))
    cache_dir.mkdir(parents=True, exist_ok=True)
    src_hash = ctr_match.sha256_file(src_path)[:16]
    so_path = cache_dir / f"libcdxa_sector_{src_hash}.so"
    if not so_path.is_file():
        tmp_path = cache_dir / f".libcdxa_sector_{src_hash}.tmp.so"
        ctr_match.run_checked(
            [
                compiler,
                "-O2",
                "-shared",
                "-fPIC",
                "-Wall",
                "-Wextra",
                "-Werror",
                str(src_path),
                "-o",
                str(tmp_path),
            ]
        )
        tmp_path.replace(so_path)
    lib = ctypes.CDLL(str(so_path))
    lib.cdxa_encode_m2f1_batch.argtypes = [
        ctypes.c_uint,
        ctypes.c_uint,
        ctypes.c_char_p,
        ctypes.c_char_p,
        ctypes.c_void_p,
    ]
    lib.cdxa_encode_m2f1_batch.restype = None
    lib.cdxa_wrap_2336_batch.argtypes = [
        ctypes.c_uint,
        ctypes.c_uint,
        ctypes.c_char_p,
        ctypes.c_void_p,
    ]
    lib.cdxa_wrap_2336_batch.restype = None
    return lib


def build_cue_sheet(bin_filename: str) -> str:
    """Build a standard single-track PlayStation MODE2/2352 CUE sheet."""
    if not bin_filename or any(ch in bin_filename for ch in ('"', "\n", "\r")):
        raise MatchError(f"invalid CUE target filename {bin_filename!r}")
    return (
        f'FILE "{bin_filename}" BINARY\n'
        "  TRACK 01 MODE2/2352\n"
        "    INDEX 01 00:00:00\n"
    )


def default_disc_layout_path(manifest: dict[str, Any]) -> Path:
    return ctr_match.ROOT / "metadata" / "retail" / manifest["target"] / "disc_layout.json"


def _both_u16(value: int) -> bytes:
    return struct.pack("<HH", value, ((value & 0xFF) << 8) | ((value >> 8) & 0xFF))


def _both_u32(value: int) -> bytes:
    return struct.pack("<I", value) + struct.pack(">I", value)


def _pad_ascii(text: str, length: int) -> bytes:
    encoded = _encode_ascii(text, "field")
    if len(encoded) > length:
        raise MatchError(f"ISO-9660 field {text!r} exceeds {length} bytes")
    return encoded + b" " * (length - len(encoded))


def build_iso_dir_record(
    lba: int,
    size: int,
    date7: list[int],
    flags: int,
    name: bytes,
    xa_attr: int,
    xa_file_num: int = 0,
) -> bytes:
    """Build a single ISO-9660 + CD-XA directory record."""
    encoded_date = _validate_date7(date7, "date")
    pad = b"\x00" if (len(name) % 2 == 0) else b""
    xa_su = struct.pack(
        ">HHH2sBB4s", 0, 0, xa_attr, b"XA", xa_file_num, 0, b"\x00\x00\x00\x00"
    )
    rec_len = 33 + len(name) + len(pad) + len(xa_su)
    if rec_len > 255:
        raise MatchError(f"ISO-9660 directory record exceeds 255 bytes for {name!r}")
    return (
        bytes([rec_len, 0])
        + _both_u32(lba)
        + _both_u32(size)
        + encoded_date
        + bytes([flags, 0, 0])
        + _both_u16(1)
        + bytes([len(name)])
        + name
        + pad
        + xa_su
    )


def build_iso_pvd(
    iso_meta: dict[str, Any],
    volume_space_sectors: int,
    path_table_size: int,
    root_lba: int,
    root_size: int,
) -> bytes:
    """Build the 2048-byte ISO-9660 Primary Volume Descriptor (LBA 16)."""
    pvd = bytearray(SECTOR_USER_SIZE)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = _pad_ascii(iso_meta["system_id"], 32)
    pvd[40:72] = _pad_ascii(iso_meta["volume_id"], 32)
    pvd[80:88] = _both_u32(volume_space_sectors)
    pvd[120:124] = _both_u16(1)
    pvd[124:128] = _both_u16(1)
    pvd[128:132] = _both_u16(SECTOR_USER_SIZE)
    pvd[132:140] = _both_u32(path_table_size)
    struct.pack_into("<II", pvd, 140, 18, 19)
    struct.pack_into(">II", pvd, 148, 20, 21)

    root_date = _validate_date7(iso_meta["root_date"], "root_date")
    root_rec = (
        bytes([34, 0])
        + _both_u32(root_lba)
        + _both_u32(root_size)
        + root_date
        + bytes([2, 0, 0])
        + _both_u16(1)
        + bytes([1, 0])
    )
    pvd[156:190] = root_rec
    pvd[190:318] = _pad_ascii("", 128)
    pvd[318:446] = _pad_ascii(iso_meta["publisher_id"], 128)
    pvd[446:574] = _pad_ascii("", 128)
    pvd[574:702] = _pad_ascii(iso_meta["application_id"], 128)
    pvd[702:739] = _pad_ascii(iso_meta["copyright_file_id"], 37)
    pvd[739:776] = _pad_ascii("", 37)
    pvd[776:813] = _pad_ascii("", 37)

    creation = _encode_ascii(iso_meta["creation_date"], "creation_date")
    if len(creation) != 16:
        raise MatchError("creation_date must be 16 ASCII characters")
    raw_tz = iso_meta["creation_tz"]
    if isinstance(raw_tz, bool) or not isinstance(raw_tz, int) or not (-128 <= raw_tz <= 255):
        raise MatchError(f"invalid ISO-9660 creation_tz {raw_tz!r}")
    pvd[813:829] = creation
    pvd[829] = raw_tz & 0xFF
    zero_date = b"0" * 16 + b"\x00"
    pvd[830:847] = zero_date
    pvd[847:864] = zero_date
    pvd[864:881] = zero_date
    pvd[881] = 1
    pvd[1024:1032] = b"CD-XA001"
    return bytes(pvd)


def build_iso_vdst() -> bytes:
    """Build the 2048-byte ISO-9660 Volume Descriptor Set Terminator (LBA 17)."""
    vdst = bytearray(SECTOR_USER_SIZE)
    vdst[0] = 255
    vdst[1:6] = b"CD001"
    vdst[6] = 1
    return bytes(vdst)


def build_path_tables(
    dir_entries: list[tuple[str, int, int]],
) -> tuple[bytes, bytes, int]:
    """Build padded 2048-byte L-Path and M-Path tables and return (l_sec, m_sec, size)."""
    l_buf = bytearray()
    m_buf = bytearray()
    for name, lba, parent_idx in dir_entries:
        raw_name = b"\x00" if name == "" else _encode_ascii(name, "directory name")
        pad = b"\x00" if (len(raw_name) % 2 == 1) else b""
        l_buf.extend(struct.pack("<BBIH", len(raw_name), 0, lba, parent_idx))
        l_buf.extend(raw_name + pad)
        m_buf.extend(struct.pack(">BBIH", len(raw_name), 0, lba, parent_idx))
        m_buf.extend(raw_name + pad)
    pt_size = len(l_buf)
    if pt_size > SECTOR_USER_SIZE:
        raise MatchError(f"ISO-9660 path table exceeds one sector ({pt_size} bytes)")
    l_sec = bytes(l_buf) + b"\x00" * (SECTOR_USER_SIZE - pt_size)
    m_sec = bytes(m_buf) + b"\x00" * (SECTOR_USER_SIZE - pt_size)
    return l_sec, m_sec, pt_size


def _ensure_overlays_reconstructed(
    manifest: dict[str, Any],
    toolchain: Toolchain | None,
    references: Path,
    *,
    skip_build: bool,
) -> dict[str, Path]:
    overlay_targets = [
        t for t in ctr_match.configured_targets(manifest) if t["kind"] == "artifact"
    ]
    if not skip_build:
        if toolchain is None:
            raise MatchError("toolchain is required when skip_build is False")
        for config in overlay_targets:
            result = ctr_match.build_artifact(manifest, toolchain, config, references)
            if not result.get("exact"):
                raise MatchError(
                    f"cannot pack BIGFILE: overlay target {config['name']!r} is not exact"
                )

    paths: dict[str, Path] = {}
    for artifact in manifest["artifacts"]:
        if artifact["kind"] != "overlay":
            continue
        reconstructed = ctr_match.BUILD / "reconstructed" / artifact["path"]
        if not reconstructed.is_file():
            raise MatchError(
                f"missing reconstructed overlay {artifact['id']} at {reconstructed}; "
                "run without --skip-build first"
            )
        actual_size = reconstructed.stat().st_size
        actual_sha = ctr_match.sha256_file(reconstructed)
        if actual_size != artifact["size"] or actual_sha != artifact["sha256"]:
            raise MatchError(
                f"reconstructed overlay {artifact['id']} failed checksum verification "
                f"(size {actual_size}/{artifact['size']}, sha256 {actual_sha[:12]})"
            )
        paths[artifact["id"]] = reconstructed
    return paths


def _open_disc_reader(manifest: dict[str, Any], references: Path) -> DiscImageReader:
    disc_path = ctr_match.locate_disc_image(manifest, references)
    if disc_path is None:
        raise MatchError(
            f"missing extracted asset and no disc image found at {references}"
        )
    try:
        return DiscImageReader(disc_path)
    except DiscReadError as exc:
        raise MatchError(str(exc)) from exc


def pack_bigfile(
    manifest: dict[str, Any],
    toolchain: Toolchain | None,
    references: Path,
    *,
    layout_path: Path | None = None,
    skip_build: bool = False,
) -> dict[str, Any]:
    """Pack BIGFILe.bIg using reconstructed overlays 221-233 and game data assets."""
    layout_file = layout_path or default_disc_layout_path(manifest)
    layout = ctr_match.load_json(layout_file)
    bf_meta = layout["bigfile"]
    entries = bf_meta["entries"]
    raw_header_sectors = bf_meta["header_sectors"]
    if (
        isinstance(raw_header_sectors, bool)
        or not isinstance(raw_header_sectors, int)
        or raw_header_sectors <= 0
    ):
        raise MatchError(f"invalid BIGFILE header_sectors {raw_header_sectors!r}")
    header_sectors = raw_header_sectors

    overlay_paths = _ensure_overlays_reconstructed(
        manifest, toolchain, references, skip_build=skip_build
    )

    reader: DiscImageReader | None = None
    disc_bf_entries: list[tuple[int, int]] | None = None

    def get_disc_bf_entries() -> tuple[DiscImageReader, list[tuple[int, int]]]:
        nonlocal reader, disc_bf_entries
        if reader is None or disc_bf_entries is None:
            reader = _open_disc_reader(manifest, references)
            try:
                disc_bf_entries = reader.bigfile_entries()
            except DiscReadError as exc:
                raise MatchError(str(exc)) from exc
            if len(disc_bf_entries) != len(entries):
                raise MatchError(
                    f"disc BIGFILE entry count {len(disc_bf_entries)} does not match "
                    f"layout count {len(entries)}"
                )
        return reader, disc_bf_entries

    resolved: list[tuple[str, Any, int, int]] = []
    cur_sector = header_sectors
    overlay_count = 0
    for idx, entry in enumerate(entries):
        if entry.get("empty"):
            resolved.append(("empty", None, cur_sector, 0))
            continue
        if "overlay" in entry:
            oid = str(entry["overlay"])
            if oid not in overlay_paths:
                raise MatchError(f"BIGFILE references unknown overlay {oid!r}")
            src_path = overlay_paths[oid]
            size = src_path.stat().st_size
            resolved.append(("file", src_path, cur_sector, size))
            overlay_count += 1
        else:
            direct = references / "bigfile" / entry["path"] if references.is_dir() else None
            if direct is not None and direct.is_file():
                size = direct.stat().st_size
                resolved.append(("file", direct, cur_sector, size))
            else:
                _, bf_table = get_disc_bf_entries()
                abs_lba, size = bf_table[idx]
                resolved.append(("disc", abs_lba, cur_sector, size))
        cur_sector += (size + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE

    header_bytes = bytearray(header_sectors * SECTOR_USER_SIZE)
    if 8 + len(entries) * 8 > len(header_bytes):
        raise MatchError("BIGFILE entry table exceeds header_sectors")
    struct.pack_into("<II", header_bytes, 0, 0, len(entries))
    for idx, (_kind, _src, sec, size) in enumerate(resolved):
        struct.pack_into("<II", header_bytes, 8 + idx * 8, sec, size)

    out_path = ctr_match.BUILD / "reconstructed" / bf_meta["path"]
    out_path.parent.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha256()
    total_written = 0
    with out_path.open("wb") as out_f:
        out_f.write(header_bytes)
        digest.update(header_bytes)
        total_written += len(header_bytes)

        for kind, src, _sec, size in resolved:
            if kind == "empty" or size == 0:
                continue
            if kind == "file":
                with src.open("rb") as in_f:
                    remaining = size
                    while remaining > 0:
                        chunk = in_f.read(min(ctr_match.CHUNK_SIZE, remaining))
                        if not chunk:
                            raise MatchError(f"unexpected EOF reading {src}")
                        out_f.write(chunk)
                        digest.update(chunk)
                        total_written += len(chunk)
                        remaining -= len(chunk)
            else:
                disc_reader, _ = get_disc_bf_entries()
                try:
                    for chunk in disc_reader.iter_m2f1_user_chunks(src, size):
                        out_f.write(chunk)
                        digest.update(chunk)
                        total_written += len(chunk)
                except DiscReadError as exc:
                    raise MatchError(str(exc)) from exc
            rem = size % SECTOR_USER_SIZE
            if rem:
                pad = b"\x00" * (SECTOR_USER_SIZE - rem)
                out_f.write(pad)
                digest.update(pad)
                total_written += len(pad)

    cand_sha = digest.hexdigest()
    expected_sha = bf_meta["sha256"]
    expected_size = int(bf_meta["size"])
    exact = total_written == expected_size and cand_sha == expected_sha

    work = ctr_match.BUILD / "disc_pack"
    work.mkdir(parents=True, exist_ok=True)
    result = {
        "artifact": "bigfile",
        "output_path": str(out_path.relative_to(ctr_match.ROOT)),
        "entry_count": len(entries),
        "reconstructed_overlays": overlay_count,
        "expected_size": expected_size,
        "candidate_size": total_written,
        "expected_sha256": expected_sha,
        "candidate_sha256": cand_sha,
        "exact": exact,
    }
    (work / "bigfile_result.json").write_text(json.dumps(result, indent=2) + "\n")
    return result


def _iter_file_chunks(src_path: Path, total_bytes: int, chunk_bytes: int) -> Iterator[bytes]:
    remaining = total_bytes
    with src_path.open("rb") as in_f:
        while remaining > 0:
            want = min(chunk_bytes, remaining)
            chunk = in_f.read(want)
            if len(chunk) != want:
                raise MatchError(f"unexpected EOF reading {src_path}")
            yield chunk
            remaining -= want


def _write_m2f1_chunks(
    out_f: Any,
    digest: Any,
    start_lba: int,
    chunks: Iterator[bytes],
    file_size: int,
    lib: ctypes.CDLL | None,
) -> int:
    total_secs = (file_size + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
    _validate_lba_range(start_lba, total_secs)
    if total_secs == 0:
        return 0
    written_secs = 0
    try:
        for raw_chunk in chunks:
            if not raw_chunk:
                continue
            batch = (len(raw_chunk) + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
            if written_secs + batch > total_secs:
                raise MatchError("M2F1 input stream exceeded expected sector count")
            if (
                len(raw_chunk) % SECTOR_USER_SIZE != 0
                and written_secs + batch != total_secs
            ):
                raise MatchError(
                    f"non-final M2F1 chunk length {len(raw_chunk)} is not sector-aligned"
                )
            padded_len = batch * SECTOR_USER_SIZE
            if len(raw_chunk) < padded_len:
                raw_chunk = raw_chunk + b"\x00" * (padded_len - len(raw_chunk))

            subs = bytearray(batch * 4)
            for i in range(batch):
                is_last = (written_secs + i) == (total_secs - 1)
                subs[i * 4 : (i + 1) * 4] = SUB_EOF_EOR if is_last else SUB_DATA

            if lib is not None:
                out_buf = (ctypes.c_ubyte * (batch * SECTOR_RAW_SIZE))()
                lib.cdxa_encode_m2f1_batch(
                    start_lba + written_secs,
                    batch,
                    bytes(subs),
                    raw_chunk,
                    out_buf,
                )
                out_bytes = memoryview(out_buf).tobytes()
            else:
                parts = [
                    encode_m2f1_sector(
                        start_lba + written_secs + i,
                        bytes(subs[i * 4 : (i + 1) * 4]),
                        raw_chunk[i * SECTOR_USER_SIZE : (i + 1) * SECTOR_USER_SIZE],
                    )
                    for i in range(batch)
                ]
                out_bytes = b"".join(parts)

            out_f.write(out_bytes)
            digest.update(out_bytes)
            written_secs += batch
    except DiscReadError as exc:
        raise MatchError(str(exc)) from exc
    if written_secs != total_secs:
        raise MatchError(
            f"M2F1 stream wrote {written_secs} sectors, expected {total_secs}"
        )
    return total_secs


def _write_m2f1_stream(
    out_f: Any,
    digest: Any,
    start_lba: int,
    src_path: Path,
    file_size: int,
    lib: ctypes.CDLL | None,
) -> int:
    return _write_m2f1_chunks(
        out_f,
        digest,
        start_lba,
        _iter_file_chunks(src_path, file_size, BATCH_SECTORS * SECTOR_USER_SIZE),
        file_size,
        lib,
    )


def _write_2336_chunks(
    out_f: Any,
    digest: Any,
    start_lba: int,
    chunks: Iterator[bytes],
    total_secs: int,
    lib: ctypes.CDLL | None,
) -> int:
    _validate_lba_range(start_lba, total_secs)
    written_secs = 0
    try:
        for chunk in chunks:
            if not chunk:
                continue
            if len(chunk) % SECTOR_2336_SIZE != 0:
                raise MatchError(
                    f"2336-byte sector chunk has non-multiple size {len(chunk)}"
                )
            batch = len(chunk) // SECTOR_2336_SIZE
            if written_secs + batch > total_secs:
                raise MatchError("2336-byte sector stream exceeded expected sector count")
            if lib is not None:
                out_buf = (ctypes.c_ubyte * (batch * SECTOR_RAW_SIZE))()
                lib.cdxa_wrap_2336_batch(
                    start_lba + written_secs,
                    batch,
                    chunk,
                    out_buf,
                )
                out_bytes = memoryview(out_buf).tobytes()
            else:
                parts = [
                    wrap_2336_sector(
                        start_lba + written_secs + i,
                        chunk[i * SECTOR_2336_SIZE : (i + 1) * SECTOR_2336_SIZE],
                    )
                    for i in range(batch)
                ]
                out_bytes = b"".join(parts)
            out_f.write(out_bytes)
            digest.update(out_bytes)
            written_secs += batch
    except DiscReadError as exc:
        raise MatchError(str(exc)) from exc
    if written_secs != total_secs:
        raise MatchError(
            f"2336-byte sector stream wrote {written_secs} sectors, expected {total_secs}"
        )
    return total_secs


def _write_2336_stream(
    out_f: Any,
    digest: Any,
    start_lba: int,
    src_path: Path,
    lib: ctypes.CDLL | None,
) -> int:
    file_size = src_path.stat().st_size
    if file_size % SECTOR_2336_SIZE != 0:
        raise MatchError(
            f"2336-byte sector file {src_path} has non-multiple size {file_size}"
        )
    total_secs = file_size // SECTOR_2336_SIZE
    return _write_2336_chunks(
        out_f,
        digest,
        start_lba,
        _iter_file_chunks(src_path, file_size, BATCH_SECTORS * SECTOR_2336_SIZE),
        total_secs,
        lib,
    )


def _ensure_reconstructed_exe_and_bigfile(
    manifest: dict[str, Any],
    toolchain: Toolchain | None,
    references: Path,
    layout: dict[str, Any],
    layout_file: Path,
    *,
    skip_build: bool,
) -> tuple[Path, Path]:
    exe_artifact = ctr_match.artifact_by_id(manifest, "exe")
    bf_meta = layout["bigfile"]
    exe_path = ctr_match.BUILD / "reconstructed" / exe_artifact["path"]
    bf_path = ctr_match.BUILD / "reconstructed" / bf_meta["path"]

    if not skip_build:
        if toolchain is None:
            raise MatchError("toolchain is required when skip_build is False")
        exe_res = ctr_exe_link.link_full_exe(manifest, toolchain, references)
        if not exe_res.get("exact"):
            raise MatchError("cannot pack disc: reconstructed SCUS_944.26 is not exact")
        bf_res = pack_bigfile(
            manifest, toolchain, references, layout_path=layout_file, skip_build=False
        )
        if not bf_res.get("exact"):
            raise MatchError("cannot pack disc: reconstructed BIGFILe.bIg is not exact")
    else:
        if not exe_path.is_file():
            raise MatchError(
                f"missing reconstructed EXE at {exe_path}; run link-exe or omit --skip-build"
            )
        if (
            exe_path.stat().st_size != exe_artifact["size"]
            or ctr_match.sha256_file(exe_path) != exe_artifact["sha256"]
        ):
            raise MatchError("reconstructed SCUS_944.26 failed checksum verification")
        if not bf_path.is_file():
            raise MatchError(
                f"missing reconstructed BIGFILE at {bf_path}; run pack-bigfile or omit --skip-build"
            )
        if (
            bf_path.stat().st_size != bf_meta["size"]
            or ctr_match.sha256_file(bf_path) != bf_meta["sha256"]
        ):
            raise MatchError("reconstructed BIGFILe.bIg failed checksum verification")
    return exe_path, bf_path


def pack_disc(
    manifest: dict[str, Any],
    toolchain: Toolchain | None,
    references: Path,
    *,
    layout_path: Path | None = None,
    skip_build: bool = False,
) -> dict[str, Any]:
    """Pack a byte-identical PlayStation CD-ROM XA Mode 2 disc image (ctr-u.bin)."""
    disc_artifact = ctr_match.artifact_by_id(manifest, "disc")
    layout_file = layout_path or default_disc_layout_path(manifest)
    layout = ctr_match.load_json(layout_file)
    iso_meta = layout["iso9660"]

    exe_path, bf_path = _ensure_reconstructed_exe_and_bigfile(
        manifest, toolchain, references, layout, layout_file, skip_build=skip_build
    )

    out_path = ctr_match.BUILD / "reconstructed" / disc_artifact["path"]
    disc_input_path = ctr_match.locate_disc_image(manifest, references)
    if (
        disc_input_path is not None
        and disc_input_path.resolve() == out_path.resolve()
    ):
        raise MatchError(
            f"reference disc image and output path are identical: {out_path}"
        )

    reader: DiscImageReader | None = None

    def get_reader() -> DiscImageReader:
        nonlocal reader
        if reader is None:
            reader = _open_disc_reader(manifest, references)
        return reader

    empty_sys_secs = int(iso_meta["empty_system_sectors"])
    license_direct = (
        references / iso_meta["license_path"] if references.is_dir() else None
    )
    license_path: Path | None = None
    if license_direct is not None and license_direct.is_file():
        license_path = license_direct
        license_size = license_path.stat().st_size
        if license_size % SECTOR_2336_SIZE != 0:
            raise MatchError(f"invalid license_data.dat size {license_size}")
        license_secs = license_size // SECTOR_2336_SIZE
    else:
        get_reader()
        license_secs = 16 - empty_sys_secs
    if empty_sys_secs < 0 or license_secs <= 0 or license_secs + empty_sys_secs != 16:
        raise MatchError(
            f"system area must be 16 sectors, got {license_secs} + {empty_sys_secs}"
        )

    # Resolve physical LBA and byte/sector sizes for every directory and file.
    root_lba = 22
    cur_lba = root_lba + 1
    placed: list[dict[str, Any]] = []
    by_path: dict[str, dict[str, Any]] = {
        "": {
            "path": "",
            "type": "dir",
            "date": iso_meta["root_date"],
            "lba": root_lba,
            "iso_size": SECTOR_USER_SIZE,
            "sectors": 1,
        }
    }

    for entry in iso_meta["layout"]:
        etype = entry["type"]
        epath = entry["path"]
        if not isinstance(epath, str) or not epath or epath.startswith("/") or epath.endswith("/"):
            raise MatchError(f"invalid ISO-9660 layout path {epath!r}")
        if epath in by_path:
            raise MatchError(f"duplicate ISO-9660 layout path {epath!r}")
        rec: dict[str, Any] = {
            "path": epath,
            "type": etype,
            "date": entry["date"],
            "lba": cur_lba,
        }
        if etype == "dir":
            rec["iso_size"] = SECTOR_USER_SIZE
            rec["sectors"] = 1
        else:
            source = entry["source"]
            src_path: Path | None = None
            src_disc_lba: int | None = None
            if source == "reconstructed:exe":
                src_path = exe_path
            elif source == "reconstructed:bigfile":
                src_path = bf_path
            elif source.startswith("asset:"):
                rel_asset = source[len("asset:") :]
                direct = references / rel_asset if references.is_dir() else None
                if direct is not None and direct.is_file():
                    src_path = direct
                else:
                    try:
                        iso_entry = get_reader().find_file(rel_asset)
                    except DiscReadError as exc:
                        raise MatchError(str(exc)) from exc
                    src_disc_lba = iso_entry.lba
                    if etype == "xa":
                        rec["src_disc_lba"] = src_disc_lba
                        rec["sectors"] = iso_entry.sectors
                        rec["iso_size"] = iso_entry.sectors * SECTOR_USER_SIZE
                    elif etype == "m2f1":
                        rec["src_disc_lba"] = src_disc_lba
                        rec["sectors"] = iso_entry.sectors
                        rec["iso_size"] = iso_entry.size
                    else:
                        raise MatchError(f"unsupported disc layout entry type {etype!r}")
            else:
                raise MatchError(f"unsupported disc source {source!r}")

            if src_path is not None:
                rec["src_path"] = src_path
                fsize = src_path.stat().st_size
                if etype == "xa":
                    if fsize % SECTOR_2336_SIZE != 0:
                        raise MatchError(
                            f"XA/STR file {src_path} size {fsize} is not a multiple of 2336"
                        )
                    nsecs = fsize // SECTOR_2336_SIZE
                    rec["sectors"] = nsecs
                    rec["iso_size"] = nsecs * SECTOR_USER_SIZE
                elif etype == "m2f1":
                    nsecs = (fsize + SECTOR_USER_SIZE - 1) // SECTOR_USER_SIZE
                    rec["sectors"] = nsecs
                    rec["iso_size"] = fsize
                else:
                    raise MatchError(f"unsupported disc layout entry type {etype!r}")
        cur_lba += rec["sectors"]
        placed.append(rec)
        by_path[epath] = rec

    postgap_secs = int(iso_meta["postgap_sectors"])
    if postgap_secs < 0:
        raise MatchError(f"negative postgap_sectors {postgap_secs}")
    total_sectors = cur_lba + postgap_secs
    _validate_lba_range(0, total_sectors)

    # Group children per directory in ISO-9660 ASCII sort order.
    children: dict[str, list[dict[str, Any]]] = {"": []}
    for rec in placed:
        if rec["type"] == "dir":
            children.setdefault(rec["path"], [])
    for rec in placed:
        parent = rec["path"].rsplit("/", 1)[0] if "/" in rec["path"] else ""
        if parent not in by_path or by_path[parent]["type"] != "dir":
            raise MatchError(
                f"ISO-9660 entry {rec['path']!r} references missing parent directory {parent!r}"
            )
        children[parent].append(rec)
    for plist in children.values():
        plist.sort(key=lambda item: item["path"].rsplit("/", 1)[-1])

    # Breadth-first directory list for ISO-9660 L/M Path Tables.
    bfs_dirs: list[tuple[str, int, int]] = []
    queue: list[tuple[str, int]] = [("", 1)]
    while queue:
        dpath, parent_idx = queue.pop(0)
        my_idx = len(bfs_dirs) + 1
        dname = dpath.rsplit("/", 1)[-1] if dpath else ""
        bfs_dirs.append((dname, by_path[dpath]["lba"], parent_idx))
        for child in children[dpath]:
            if child["type"] == "dir":
                queue.append((child["path"], my_idx))

    l_path_sec, m_path_sec, pt_size = build_path_tables(bfs_dirs)
    pvd_sec = build_iso_pvd(
        iso_meta, total_sectors, pt_size, root_lba, SECTOR_USER_SIZE
    )
    vdst_sec = build_iso_vdst()

    # Build 2048-byte sector contents for every directory.
    dir_sectors: dict[str, bytes] = {}
    for dpath, clist in children.items():
        drec = by_path[dpath]
        parent_path = dpath.rsplit("/", 1)[0] if "/" in dpath else ""
        prec = by_path[parent_path] if dpath else drec
        buf = bytearray()
        buf.extend(
            build_iso_dir_record(
                drec["lba"], drec["iso_size"], drec["date"], 2, b"\x00", XA_ATTR_DIR
            )
        )
        buf.extend(
            build_iso_dir_record(
                prec["lba"], prec["iso_size"], prec["date"], 2, b"\x01", XA_ATTR_DIR
            )
        )
        for child in clist:
            cname = child["path"].rsplit("/", 1)[-1]
            if child["type"] == "dir":
                buf.extend(
                    build_iso_dir_record(
                        child["lba"],
                        child["iso_size"],
                        child["date"],
                        2,
                        _encode_ascii(cname, "directory name"),
                        XA_ATTR_DIR,
                    )
                )
            elif child["type"] == "xa":
                buf.extend(
                    build_iso_dir_record(
                        child["lba"],
                        child["iso_size"],
                        child["date"],
                        0,
                        _encode_ascii(f"{cname};1", "file name"),
                        XA_ATTR_XA,
                        xa_file_num=1,
                    )
                )
            else:
                buf.extend(
                    build_iso_dir_record(
                        child["lba"],
                        child["iso_size"],
                        child["date"],
                        0,
                        _encode_ascii(f"{cname};1", "file name"),
                        XA_ATTR_M2F1,
                    )
                )
        if len(buf) > SECTOR_USER_SIZE:
            raise MatchError(f"directory {dpath!r} exceeds one sector ({len(buf)} bytes)")
        dir_sectors[dpath] = bytes(buf) + b"\x00" * (SECTOR_USER_SIZE - len(buf))

    work = ctr_match.BUILD / "disc_pack"
    work.mkdir(parents=True, exist_ok=True)
    lib = load_cdxa_accelerator(work)

    out_path.parent.mkdir(parents=True, exist_ok=True)
    digest = hashlib.sha256()

    def write_raw(raw: bytes) -> None:
        out_f.write(raw)
        digest.update(raw)

    with out_path.open("wb") as out_f:
        # LBA 0..11: License sectors
        if license_path is not None:
            written = _write_2336_stream(out_f, digest, 0, license_path, lib)
        else:
            written = _write_2336_chunks(
                out_f,
                digest,
                0,
                get_reader().iter_2336_chunks(0, license_secs, BATCH_SECTORS),
                license_secs,
                lib,
            )
        # LBA 12..15: Empty Mode 2 Form 2 system sectors
        for i in range(empty_sys_secs):
            write_raw(encode_zero_mode2_sector(written + i, SUB_EMPTY_M2F2))
        written += empty_sys_secs

        # LBA 16..22: PVD, VDST, L-Path x2, M-Path x2, Root Directory
        system_m2f1 = [
            (16, SUB_EOR, pvd_sec),
            (17, SUB_EOF_EOR, vdst_sec),
            (18, SUB_EOF_EOR, l_path_sec),
            (19, SUB_EOF_EOR, l_path_sec),
            (20, SUB_EOF_EOR, m_path_sec),
            (21, SUB_EOF_EOR, m_path_sec),
            (22, SUB_EOF_EOR, dir_sectors[""]),
        ]
        for lba, sub, user in system_m2f1:
            if lba != written:
                raise MatchError(f"system sector LBA drift: expected {lba}, at {written}")
            write_raw(encode_m2f1_sector(lba, sub, user))
            written += 1

        # LBA 23..cur_lba-1: Directories and files in physical layout order
        for rec in placed:
            if rec["lba"] != written:
                raise MatchError(
                    f"disc layout LBA drift at {rec['path']!r}: expected {rec['lba']}, at {written}"
                )
            if rec["type"] == "dir":
                write_raw(encode_m2f1_sector(written, SUB_EOF_EOR, dir_sectors[rec["path"]]))
                written += 1
            elif rec["type"] == "xa":
                if "src_path" in rec:
                    written += _write_2336_stream(
                        out_f, digest, written, rec["src_path"], lib
                    )
                else:
                    written += _write_2336_chunks(
                        out_f,
                        digest,
                        written,
                        get_reader().iter_2336_chunks(
                            rec["src_disc_lba"], rec["sectors"], BATCH_SECTORS
                        ),
                        rec["sectors"],
                        lib,
                    )
            else:
                if "src_path" in rec:
                    written += _write_m2f1_stream(
                        out_f, digest, written, rec["src_path"], rec["iso_size"], lib
                    )
                else:
                    written += _write_m2f1_chunks(
                        out_f,
                        digest,
                        written,
                        get_reader().iter_m2f1_user_chunks(
                            rec["src_disc_lba"], rec["iso_size"], BATCH_SECTORS
                        ),
                        rec["iso_size"],
                        lib,
                    )

        # Postgap sectors
        for i in range(postgap_secs):
            write_raw(encode_zero_mode2_sector(written + i, SUB_POSTGAP))
        written += postgap_secs

    if written != total_sectors:
        raise MatchError(
            f"disc sector count drift: wrote {written}, expected {total_sectors}"
        )
    cue_path = out_path.with_suffix(".cue")
    cue_path.write_text(build_cue_sheet(out_path.name))

    cand_size = written * SECTOR_RAW_SIZE
    cand_sha = digest.hexdigest()
    expected_size = int(disc_artifact["size"])
    expected_sha = disc_artifact["sha256"]
    exact = cand_size == expected_size and cand_sha == expected_sha

    result = {
        "artifact": "disc",
        "output_path": str(out_path.relative_to(ctr_match.ROOT)),
        "cue_path": str(cue_path.relative_to(ctr_match.ROOT)),
        "sector_count": total_sectors,
        "expected_size": expected_size,
        "candidate_size": cand_size,
        "expected_sha256": expected_sha,
        "candidate_sha256": cand_sha,
        "accelerator": "cdxa_sector.c" if lib is not None else "python",
        "exact": exact,
    }
    (work / "disc_result.json").write_text(json.dumps(result, indent=2) + "\n")
    return result

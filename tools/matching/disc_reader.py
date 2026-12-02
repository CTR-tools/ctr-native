"""Read-only ISO-9660 and BIGFILE reader for raw 2352-byte Mode 2 PS1 disc images."""

from __future__ import annotations

import struct
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterator

SECTOR_USER_SIZE = 2048
SECTOR_2336_SIZE = 2336
SECTOR_RAW_SIZE = 2352
USER_DATA_OFFSET = 24
PAYLOAD_2336_OFFSET = 16
PVD_LBA = 16
READ_BATCH_SECTORS = 1024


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
        self, start_lba: int, byte_size: int, batch_sectors: int = READ_BATCH_SECTORS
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
        self, start_lba: int, sector_count: int, batch_sectors: int = READ_BATCH_SECTORS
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

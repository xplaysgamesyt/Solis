#!/usr/bin/env python3
"""Package the Solis ARM ELF as an ordinary SD application CIA.
Uses installed, upstream makerom and bannertool; never downloads tools,
converts another title, patches firmware, or reads an SD card.
"""
import argparse
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

ROOT = Path(__file__).resolve().parents[1]
TITLE_ID = 0x000400000F5A7100


def regular(path):
    if not path.is_file() or path.is_symlink():
        raise ValueError(f"Missing regular file: {path}")


def version(root):
    parts = root.joinpath("VERSION").read_text().strip().split(".")
    if len(parts) != 3 or any(not item.isascii() or not item.isdigit() for item in parts):
        raise ValueError("VERSION must be major.minor.patch")
    v = tuple(map(int, parts))
    if v[0] > 63 or v[1] > 63 or v[2] > 15:
        raise ValueError("Version exceeds the CIA title-version field")
    return v


def validate_identity(root):
    rsf = root / "packaging/solis.rsf"
    header = root / "include/launcher_identity.hpp"
    regular(rsf)
    regular(header)
    text = rsf.read_text()
    unique = re.findall(r"^\s*UniqueId:\s*(0x[0-9a-fA-F]+)\s*$", text, re.M)
    native = re.search(r"SolisTitleId\s*=\s*(0x[0-9a-fA-F]+)ULL", header.read_text())
    if len(unique) != 1 or not native or (0x0004000000000000 | (int(unique[0], 16) << 8)) != TITLE_ID or int(native[1], 16) != TITLE_ID:
        raise ValueError("Solis title ID mismatch; refuse packaging")
    if not re.search(r"^\s*Category:\s*Application\s*$", text, re.M) or not re.search(r"^\s*UseOnSD:\s*true\s*$", text, re.M):
        raise ValueError("Only ordinary SD application packages are supported")
    return rsf


def validate_inputs(root):
    elf, icon = root / "Solis.elf", root / "Solis.smdh"
    regular(elf)
    regular(icon)
    with elf.open("rb") as f:
        h = f.read(52)
    if len(h) != 52 or h[:7] != b"\x7fELF\x01\x01\x01" or struct.unpack_from("<HH", h, 16) != (2, 40):
        raise ValueError("Solis.elf must be a linked ARM ELF32 executable from devkitARM")
    with icon.open("rb") as f:
        if f.read(4) != b"SMDH" or icon.stat().st_size != 0x36C0:
            raise ValueError("Solis.smdh is not standard SMDH metadata")
    banner = root / "packaging/banner.png"
    regular(banner)
    with banner.open("rb") as f:
        h = f.read(24)
    if len(h) != 24 or h[:8] != b"\x89PNG\r\n\x1a\n" or h[12:16] != b"IHDR" or struct.unpack_from(">II", h, 16) != (256, 128):
        raise ValueError("Banner must be the project's 256x128 PNG")
    return elf, icon, banner, validate_identity(root), version(root)


def aligned(value):
    return (value + 63) & ~63


def verify_cia(path, expected_version):
    """Structural check, not a signature check or an emulator."""
    regular(path)
    size = path.stat().st_size
    with path.open("rb") as f:
        h = f.read(32)
        if len(h) != 32:
            raise ValueError("CIA header truncated")
        hs, kind, fmt, cert, ticket, tmd, meta, content = struct.unpack("<IHHIIIIQ", h)
        if hs != 0x2020 or not cert or not ticket or not tmd or not content:
            raise ValueError("Invalid CIA sections")
        ticket_off = aligned(aligned(hs) + cert)
        tmd_off = aligned(ticket_off + ticket)
        content_off = aligned(tmd_off + tmd)
        end = content_off + content
        if end > size or (meta and aligned(end) + meta > size):
            raise ValueError("CIA section is truncated")
        f.seek(tmd_off)
        sig = f.read(4)
        offsets = {0x10000: 0x240, 0x10001: 0x140, 0x10002: 0x80,
                   0x10003: 0x240, 0x10004: 0x140, 0x10005: 0x80}
        siglen = offsets.get(int.from_bytes(sig, "big"))
        if siglen is None or tmd < siglen + 0x9C4 + 0x30:
            raise ValueError("Invalid TMD signature block or missing content")
        f.seek(tmd_off + siglen + 0x4C)
        actual_id = int.from_bytes(f.read(8), "big")
        f.seek(tmd_off + siglen + 0x9C)
        actual_version, count = struct.unpack(">HH", f.read(4))
        major, minor, patch = expected_version
        expected = major << 10 | minor << 4 | patch
        if actual_id != TITLE_ID:
            raise ValueError(f"Unexpected CIA title ID: 0x{actual_id:016X}; expected 0x{TITLE_ID:016X}")
        if actual_version != expected:
            found = f"{actual_version >> 10}.{(actual_version >> 4) & 63}.{actual_version & 15}"
            wanted = ".".join(map(str, expected_version))
            hint = ""
            if minor and actual_version == (major << 10 | patch):
                hint = " MakeROM 0.19.0 has a known minor-version bug; use 0.18.4."
            raise ValueError(f"CIA version mismatch: found {found} ({actual_version}), expected {wanted} ({expected}).{hint}")
        if count != 1:
            raise ValueError(f"Unexpected CIA content count: {count}; expected 1")
        f.seek(tmd_off + siglen + 0x9C4)
        record = f.read(0x30)
        idx = struct.unpack_from(">H", record, 4)[0]
        record_size = struct.unpack_from(">Q", record, 8)[0]
        if idx != 0 or not record_size or record_size > content:
            raise ValueError("Missing or invalid primary application content")
    return size


def find_tools(makerom, bannertool):
    paths = []
    for name in (makerom, bannertool):
        path = shutil.which(name)
        if path is None:
            raise ValueError(f"Missing {name}. Install the official makerom and bannertool tools; see CIA-BUILD.md.")
        paths.append(str(Path(path).resolve()))
    return paths


def build(root, makerom, bannertool):
    makerom, bannertool = find_tools(makerom, bannertool)
    elf, icon, image, rsf, v = validate_inputs(root)
    final = root / "Solis.cia"
    if final.is_symlink() or (final.exists() and not final.is_file()):
        raise ValueError("Refusing to overwrite a non-regular output path")
    with tempfile.TemporaryDirectory(prefix=".solis-cia-", dir=root) as td:
        tmp = Path(td)
        banner = tmp / "banner.bnr"
        # The banner tool expects a WAV input. Provide digital silence only,
        # no composition, recording, voice or startup jingle.
        silence = tmp / "silent.wav"
        with wave.open(str(silence), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(32728)
            w.writeframes(bytes(32728 * 2))
        subprocess.run([bannertool, "makebanner", "-i", str(image), "-a", str(silence), "-o", str(banner)], check=True)
        regular(banner)
        with banner.open("rb") as f:
            if f.read(4) != b"CBMD" or banner.stat().st_size < 128:
                raise ValueError("bannertool did not produce a valid-looking banner")
        out = tmp / "Solis.cia"
        subprocess.run([makerom, "-f", "cia", "-target", "t", "-rsf", str(rsf),
                        "-elf", str(elf), "-icon", str(icon), "-banner", str(banner),
                        "-major", str(v[0]), "-minor", str(v[1]), "-micro", str(v[2]),
                        "-o", str(out)], check=True)
        length = verify_cia(out, v)
        os.replace(out, final)
    print(f"Built {final.name}: {length:,} bytes, title {TITLE_ID:016X}, version {'.'.join(map(str, v))}")
    print("CIA structure checked. Physical console validation still required.")
    return final


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--makerom", default=os.environ.get("MAKEROM", "makerom"))
    parser.add_argument("--bannertool", default=os.environ.get("BANNERTOOL", "bannertool"))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check-tools", action="store_true")
    mode.add_argument("--check-inputs", action="store_true")
    mode.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    try:
        if args.check_tools:
            makers = find_tools(args.makerom, args.bannertool)
            print("Packaging tools available:", *makers, sep="\n  ")
        elif args.check_inputs:
            validate_inputs(ROOT)
            print("ARM ELF, SMDH, original banner and application identity checked.")
        elif args.verify:
            validate_identity(ROOT)
            length = verify_cia(ROOT / "Solis.cia", version(ROOT))
            print(f"CIA structure OK: {length:,} bytes; title {TITLE_ID:016X}")
        else:
            build(ROOT, args.makerom, args.bannertool)
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"Build stopped: {exc}", file=sys.stderr)
        print("No new CIA was published. Do not install an earlier file by mistake.", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

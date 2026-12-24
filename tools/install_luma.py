#!/usr/bin/env python3
"""Install the optional Solis 3DSX fallback beside Luma3DS."""
import argparse
import hashlib
import os
from pathlib import Path
import shutil
import tempfile
from datetime import datetime

PROJECT = Path(__file__).resolve().parents[1]

def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def validate_3dsx(path):
    if not path.is_file() or path.is_symlink():
        raise ValueError(f"Missing regular 3DSX file: {path}")
    with path.open("rb") as f:
        header = f.read(32)
    if len(header) < 32 or header[:4] != b"3DSX":
        raise ValueError(f"Not a 3DSX executable: {path}")
    if path.stat().st_size <= 32:
        raise ValueError(f"Truncated executable: {path}")

def validate_root(root):
    root = root.resolve(strict=True)
    if not root.is_dir():
        raise ValueError("Select the root folder of your SD card.")
    for name in ("boot.firm", "boot.3dsx"):
        p = root / name
        if not p.is_file() or p.is_symlink() or p.stat().st_size == 0:
            raise ValueError(f"Expected existing {name} in the SD root. No changes made.")
    validate_3dsx(root / "boot.3dsx")
    return root

def app_path(root):
    p = root
    for name in ("3ds", "Solis", "Solis.3dsx"):
        p = p / name
        if p.is_symlink():
            raise ValueError(f"Refusing a symbolic link: {p}")
    return p

def checked_copy(source, dest):
    """Stage in destination directory, verify bytes, then publish."""
    if dest.exists() and not dest.is_file():
        raise ValueError(f"Not a file: {dest}")
    if dest.is_symlink():
        raise ValueError(f"Refusing a symbolic link: {dest}")
    dest.parent.mkdir(parents=True, exist_ok=True)
    fd, tempname = tempfile.mkstemp(prefix=".solis-", suffix=".partial", dir=dest.parent)
    temp = Path(tempname)
    try:
        with os.fdopen(fd, "wb") as out, source.open("rb") as inp:
            shutil.copyfileobj(inp, out)
            out.flush()
            os.fsync(out.fileno())
        if digest(source) != digest(temp):
            raise OSError("Copy verification failed")
        os.replace(temp, dest)
    finally:
        if temp.exists():
            temp.unlink()

def install(root, binary, backup_dir):
    root = validate_root(root)
    validate_3dsx(binary)
    dest = app_path(root)
    backup = None
    if dest.exists():
        if not dest.is_file():
            raise ValueError(f"Not a file: {dest}")
        backup_dir = backup_dir.resolve()
        if root == backup_dir or root in backup_dir.parents:
            raise ValueError("Choose a backup directory on your computer, not the SD card.")
        backup_dir.mkdir(parents=True, exist_ok=True)
        backup = backup_dir / ("Solis-" + datetime.now().strftime("%Y%m%d-%H%M%S-%f") + ".3dsx")
        checked_copy(dest, backup)
    checked_copy(binary, dest)
    print(f"Installed and verified: {dest}")
    if backup:
        print(f"Previous version backed up: {backup}")
    print("Existing Luma firmware, Homebrew Launcher, config, and media are unchanged.")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("check", "install"))
    parser.add_argument("sd", nargs="?", type=Path, help="SD root, e.g. /Volumes/2DS")
    parser.add_argument("--binary", type=Path, default=PROJECT / "Solis.3dsx")
    parser.add_argument("--backup-dir", type=Path, default=PROJECT / "local-backups")
    args = parser.parse_args()
    try:
        if args.sd is None:
            raise ValueError("Specify the SD root, e.g. /Volumes/2DS.")
        root = validate_root(args.sd)
        if args.action == "check":
            dest = app_path(root)
            print(f"Found existing boot files at {root} (not a firmware version check).")
            print(f"Solis target: {dest}")
            print(f"Existing Solis: {'yes' if dest.exists() else 'no'}")
            print("Check only: no files changed.")
        else:
            install(root, args.binary, args.backup_dir)
    except (ValueError, OSError) as exc:
        parser.exit(1, f"Stopped: {exc}\n")

if __name__ == "__main__":
    main()

"""Test on synthetic SD trees, not a physical 2DS or actual firmware."""
import contextlib
import importlib.util
import io
from pathlib import Path
import tempfile

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("install_luma", ROOT / "tools/install_luma.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

def mock_3dsx(label):
    return b"3DSX" + b"\0"*28 + label

def rejects(fn):
    try:
        fn()
    except (OSError, ValueError):
        return
    raise AssertionError("Expected refusal")

with tempfile.TemporaryDirectory() as td:
    tmp = Path(td)
    sd = tmp / "SD"
    sd.mkdir()
    new = tmp / "Solis.3dsx"
    new.write_bytes(mock_3dsx(b"1.0"))
    backups = tmp / "backups"
    rejects(lambda: mod.install(sd, new, backups))
    assert not (sd/"3ds").exists()
    (sd/"boot.firm").write_bytes(b"untouched mock firmware")
    (sd/"boot.3dsx").write_bytes(mock_3dsx(b"hbmenu"))
    (sd/"luma").mkdir()
    (sd/"luma/config.ini").write_bytes(b"untouched config")
    firmware_before = {p: p.read_bytes() for p in (sd/"boot.firm",sd/"boot.3dsx",sd/"luma/config.ini")}
    old = mock_3dsx(b"RC2")
    dest = sd/"3ds/Solis/Solis.3dsx"
    dest.parent.mkdir(parents=True)
    dest.write_bytes(old)
    with contextlib.redirect_stdout(io.StringIO()):
        mod.install(sd, new, backups)
    assert dest.read_bytes() == new.read_bytes()
    assert [p.read_bytes() for p in backups.iterdir()] == [old]
    for p, contents in firmware_before.items():
        assert p.read_bytes() == contents
    bad = tmp/"bad.3dsx"
    bad.write_bytes(b"bad")
    rejects(lambda: mod.install(sd,bad,backups))
    rejects(lambda: mod.install(sd,new,sd/"backups"))
    assert dest.read_bytes() == new.read_bytes()
    dest.unlink()
    dest.symlink_to(sd/"boot.3dsx")
    rejects(lambda: mod.install(sd,new,backups))
    assert (sd/"boot.3dsx").read_bytes() == firmware_before[sd/"boot.3dsx"]
print("Luma installer tests passed")

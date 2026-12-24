"""Offline regression checks for the GitHub Actions packaging helper."""
import importlib.util
import io
import hashlib
from pathlib import Path
import struct
import tarfile
import zipfile

root = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("fetch_ci_tools", root / "tools/fetch_ci_tools.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)
# The 0.19.0 release silently loses nonzero CIA minor versions.
assert mod.RELEASES[0] == ("makerom", "3DSGuy/Project_CTR", "makerom-v0.18.4",
                           "makerom-v0.18.4-ubuntu_x86_64.zip")


def rejects(f):
    try:
        f()
    except ValueError:
        return
    raise AssertionError("Expected a validation refusal")


binary = bytearray(64)
binary[:7] = b"\x7fELF\x02\x01\x01"
struct.pack_into("<H", binary, 18, 62)
binary = bytes(binary)


def make_zip(*names, payload=binary):
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w") as archive:
        for name in names:
            archive.writestr(name, payload)
    return output.getvalue()


data = make_zip("some/folder/makerom", "../../ignored-file")
assert mod.executable_from(data, "asset.zip", "makerom") == binary
rejects(lambda: mod.executable_from(make_zip("other"), "asset.zip", "makerom"))
rejects(lambda: mod.executable_from(make_zip("a/makerom", "b/makerom"), "asset.zip", "makerom"))
rejects(lambda: mod.executable_from(make_zip("makerom", payload=b"wrong"), "asset.zip", "makerom"))
output = io.BytesIO()
with tarfile.open(fileobj=output, mode="w:gz") as archive:
    member = tarfile.TarInfo("bannertool-1.2.3/bannertool")
    member.size = len(binary)
    archive.addfile(member, io.BytesIO(binary))
assert mod.executable_from(output.getvalue(), "asset.tar.gz", "bannertool") == binary
asset = {"name": "a.zip", "size": len(data), "digest": "sha256:" + hashlib.sha256(data).hexdigest()}
assert mod.asset_for({"assets": [asset]}, "a.zip") == asset
mod.verify_download(data, asset)
rejects(lambda: mod.verify_download(data, {**asset, "size": 0}))
rejects(lambda: mod.verify_download(data, {**asset, "digest": "sha256:" + "0" * 64}))
rejects(lambda: mod.asset_for({"assets": [asset, asset]}, "a.zip"))
workflow = (root / ".github/workflows/build-cia.yml").read_text()
assert "workflow_dispatch:" in workflow and "name: Build Solis CIA" in workflow
assert "make -j2 package-inputs" in workflow
assert "needs: compile" in workflow
assert "name: Solis-1.1-CIA" in workflow and "python3 tools/build_cia.py --verify" in workflow
assert "Solis.3dsx" not in workflow
print("PASS: fixed upstream assets, ZIP/tar executable extraction, digest and size checks, workflow contract")

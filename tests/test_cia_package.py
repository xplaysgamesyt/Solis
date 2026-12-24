"""Host tests for the build contract and structural checks.
Fake tool outputs are intentionally not installable titles.
"""
import importlib.util
import shutil
import struct
from pathlib import Path
import tempfile
import os
import sys

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("build_cia", ROOT/"tools/build_cia.py")
mod = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mod)

v = mod.version(ROOT)
encoded_version = v[0] << 10 | v[1] << 4 | v[2]

def mock_cia(title=mod.TITLE_ID, version=encoded_version, count=1):
    hs, cert, ticket, tmd, meta, content = 0x2020, 0x40, 0x40, 0x140+0x9C4+0x30, 0, 0x400
    tmd_off = mod.aligned(mod.aligned(mod.aligned(hs) + cert) + ticket)
    content_off = mod.aligned(tmd_off+tmd)
    data = bytearray(content_off+content)
    struct.pack_into("<IHHIIIIQ",data,0,hs,0,0,cert,ticket,tmd,meta,content)
    struct.pack_into(">I",data,tmd_off,0x10004)
    struct.pack_into(">Q",data,tmd_off+0x140+0x4C,title)
    struct.pack_into(">HH",data,tmd_off+0x140+0x9C,version,count)
    struct.pack_into(">Q",data,tmd_off+0x140+0x9C4+8,content)
    return bytes(data)

def rejects(call):
    try:
        call()
    except (OSError,ValueError):
        return
    raise AssertionError("Expected validation refusal")

assert v[0] == 1
mod.validate_identity(ROOT)
with tempfile.TemporaryDirectory() as td:
    r=Path(td)
    (r/"packaging").mkdir()
    (r/"include").mkdir()
    for name in ("VERSION","packaging/solis.rsf","packaging/banner.png","include/launcher_identity.hpp"):
        shutil.copyfile(ROOT/name,r/name)
    h=bytearray(52);h[:7]=b"\x7fELF\x01\x01\x01";struct.pack_into("<HH",h,16,2,40)
    (r/"Solis.elf").write_bytes(h)
    (r/"Solis.smdh").write_bytes(b"SMDH"+bytes(0x36C0-4))
    mod.validate_inputs(r)
    fake=r/"candidate.cia"
    fake.write_bytes(mock_cia());assert mod.verify_cia(fake,v)==len(mock_cia())
    for bad in (mock_cia(0x0004001000020000),mock_cia(version=0),mock_cia(count=2),mock_cia()[:-1],b"bad"):
        fake.write_bytes(bad);rejects(lambda:mod.verify_cia(fake,v))
    # Regression: 0.19.0 may discard a nonzero minor version. Refuse it.
    if v[1]:
        fake.write_bytes(mock_cia(version=v[0] << 10 | v[2]))
        try:
            mod.verify_cia(fake, v)
        except ValueError as exc:
            assert "CIA version mismatch" in str(exc) and "0.18.4" in str(exc)
        else:
            raise AssertionError("Wrong minor version was accepted")
    # Fake executable tools assert the wrapper passes only this project's files.
    banner=r/"mock-banner";maker=r/"mock-maker"
    banner.write_text("#!"+sys.executable+"\nimport sys,pathlib,wave\na=sys.argv; assert a[1]=='makebanner'\nwith wave.open(a[a.index('-a')+1],'rb') as f: assert not any(f.readframes(f.getnframes()))\npathlib.Path(a[a.index('-o')+1]).write_bytes(b'CBMD'+bytes(256))\n")
    maker.write_text("#!"+sys.executable+"\nimport sys,pathlib\na=sys.argv; assert a[a.index('-f')+1]=='cia' and a[a.index('-target')+1]=='t'\nassert a[a.index('-elf')+1].endswith('Solis.elf') and a[a.index('-icon')+1].endswith('Solis.smdh')\nassert tuple(int(a[a.index(flag)+1]) for flag in ('-major','-minor','-micro'))=="+repr(v)+"\npathlib.Path(a[a.index('-o')+1]).write_bytes("+repr(mock_cia())+")\n")
    banner.chmod(0o755);maker.chmod(0o755)
    output=mod.build(r,str(maker),str(banner))
    assert output.name=="Solis.cia" and output.read_bytes()==mock_cia()
    assert not (r/"Solis.3dsx").exists()
    previous=output.read_bytes()
    maker.write_text("#!"+sys.executable+"\nimport sys,pathlib\npathlib.Path(sys.argv[sys.argv.index('-o')+1]).write_bytes(b'truncated')\n")
    rejects(lambda:mod.build(r,str(maker),str(banner)))
    assert output.read_bytes()==previous
    rsf=r/"packaging/solis.rsf";rsf.write_text(rsf.read_text().replace("0xF5A71","0xF5A72"))
    rejects(lambda:mod.validate_identity(r))

makefile=(ROOT/"Makefile").read_text()
assert "all: cia" in makefile and "package-inputs: $(OUTPUT).elf $(OUTPUT).smdh" in makefile
assert "cia: cia-tools" in makefile and "install-sd: homebrew" in makefile
main=(ROOT/"source/main.cpp").read_text()
assert "if(isSolisTitle(entry.titleId))continue;" in main and "if(isSolisTitle(id)||" in main
assert "if(!homebrewLaunchContext()){message_=" in main
assert "launchTarget_=e.titleId;" in main and "aptSetChainloader(e.titleId" not in main
assert "clean&&!ultra::isSolisTitle(target)" in main
assert main.index("C2D_Fini();C3D_Fini();\n    if(target") < main.index("aptSetChainloader(target,media)")
assert "ptm_?" not in (ROOT/"include/tools_ui.inc").read_text()
print("PASS: CIA package inputs, title identity, mock tools, metadata checks, atomic output, native launch gating; no 3DSX dependency")

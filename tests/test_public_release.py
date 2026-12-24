from pathlib import Path
import re
s=Path("source/main.cpp").read_text()+Path("include/quick_controls_ui.inc").read_text()
m=Path("Makefile").read_text()
v=Path("VERSION").read_text().strip()
assert re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+",v)
assert "APP_TITLE := Solis $(VERSION)" in m and 'SOLIS_VERSION' in m
assert "settingsCategoryHit(x,y)" in s and "homeControlsHit" not in s
assert "openQuick()" in s
assert "if(quick_){inputQuick(down,rep);return;}" in s
assert "case QuickFaves:openCollection(2)" in s and "case QuickRecent:openCollection(3)" in s
assert "else if(quick_)topQuick()" in s and "else if(quick_)bottomQuick()" in s
assert "if(!startupPending_&&!quick_&&!cameraOpen_&&!camera_.busy()&&!wifiOpen_&&!powerOpen_&&scanWait_" in s
assert "void closeViewer(){rememberMovie();movie_.close();" in s
assert "audio_.stop();rememberMovie();movie_.close();" in s
assert "if(resumeEnabled_&&!safeMode_&&mp4&&movieIdentity(e.path,movieBookmark_))" in s
assert "resumeEnabled_=!resumeEnabled_" in s and "std::remove(ResumeFile)" in s
assert Path("LICENSE").is_file() and Path("THIRD_PARTY_NOTICES.md").is_file()
print("PASS: quick controls integration, verified collection paths, deferred scans, movie resume lifecycle, release metadata")

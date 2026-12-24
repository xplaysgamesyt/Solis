"""Source integration checks. Native hardware is not emulated."""
from pathlib import Path
main=Path("source/main.cpp").read_text()
quick=Path("include/quick_controls_ui.inc").read_text()
worker=Path("source/device_monitor.cpp").read_text()
assert "HIDUSER_GetSoundVolume(&value)" in worker
assert "CFGU_GetSystemModel(&value)" in worker
assert "threadCreate(worker,state_" in worker and "threadJoin(thread_,350*Ms)" in worker
assert "svcSleepThread(250*Ms)" in worker
assert "device_.start()" in main and "serviceDevice(dt)" in main
assert "const bool wantVolume=!startupPending_&&!safeMode_&&volume_.hardware()&&showingVolume" in main
assert "gfxSet3D(false);gfxSetWide(false);" in main
assert "gfxSet3D(false);gfxSetWide(false);" in Path("recovery/main.cpp").read_text()
assert "audio_.setVolume(volume_.gain())" in main and "movie_.setVolume(volume_.gain())" in main
assert "setVolume(volume_.displayPercent())" not in main
assert "volumeFreshMs_>2000" in main
assert "p.sync=loadInt(VolumeSyncFile,1,0,1)!=0" in main
assert "device_.shutdown()" in main and "self->invalidateVolumeRead()" in main
assert "case QuickVolume:if(value<0)toggleVolumeMode()" in quick
assert "consoleModelName(consoleModel_)" in main
print("PASS: native API integration, 2D screen mode, no double scaling, safe-mode/exit/wake, persisted mode")

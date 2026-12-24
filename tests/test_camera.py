"""Source integration and consent/lifecycle regressions; no hardware emulation."""
from pathlib import Path
ui=Path("source/main.cpp").read_text()
native=Path("source/camera_session.cpp").read_text()
photo=Path("source/camera_photo.cpp").read_text()
assert ui.count("camera_.begin(")==1
assert "if(cameraOpen_&&cameraStartPending_&&!camera_.busy())" in ui
assert "if(self->cameraOpen_)self->closeCamera();" in ui
assert "camera_.shutdown();" in ui
assert "camera_.requestPhoto()" in ui and "cameraCountdown_<=0)cameraCaptureNow()" in ui
assert "case CameraAction::Shutter:cameraShutter()" in ui
assert native.count("saveCameraJpeg(")==1
assert native.index("s.shot.exchange(false")<native.index("saveCameraJpeg(")
assert "ScanMailbox<CameraFrame,3>" in native
assert "camera.stopCapture()" in native
assert "svcWaitSynchronizationN(&index,events,2,false,50*Millisecond)" in native
assert "for(unsigned quality=0;quality<2&&!cancelled();" in native
assert "std::rename(tmp.c_str(),target.c_str())" in photo
assert "absent(target)&&absent(tmp)" in photo
assert 'case CameraAction::Gallery:cameraGallery()' in ui
assert "camera.receiveInto(completed^1u)" in native
assert native.index("camera.receiveInto(completed^1u)") < native.index("cameraPreview(camera.buffers[completed]")
assert "svcClearEvent(errorEvent)" in native and "RetryLimit=3" in native
assert "camera.open(s.front,s.preferVga?(quality==0):(quality==1),s.stop)" in native and "reopen<2" in native
assert "CameraNotice::Recovering" in native and "CameraNotice::Recovering" in ui
assert "Retrying camera..." in ui
assert 'cameraSourceRow(h,y*step)' in Path("source/camera_pixels.cpp").read_text()
assert 'cameraSourceRow(h,c.next_scanline)' in photo
print("PASS: explicit camera entry/shutter, bounded frame queue, sleep/exit stop, JPEG temp/publish and gallery integration")

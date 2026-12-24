#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
namespace ultra {
// Called only for an explicitly requested shutter, on the camera worker.
// No writes to Nintendo's camera/DCIM database or existing photos.
bool saveCameraJpeg(const std::string& directory,const std::uint16_t* pixels,std::size_t count,unsigned w,unsigned h,std::string& path,std::string& error);
}

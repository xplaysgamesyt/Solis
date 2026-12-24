#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
namespace ultra {
constexpr unsigned CameraViewWidth=320,CameraViewHeight=240;
constexpr unsigned CameraTexWidth=512,CameraTexHeight=256;
constexpr unsigned CameraTexPixels=CameraTexWidth*CameraTexHeight;
constexpr unsigned CameraVgaWidth=640,CameraVgaHeight=480;
constexpr const char* CameraPhotoDir="sdmc:/ultraos/media/photos";
// Camera DMA is row-major RGB565 from the upper-left. PICA texture memory
// uses 8x8 Morton tiles from the lower-left. Keep the 4:3 view undistorted.
bool cameraPreview(const std::uint16_t* source,std::size_t count,unsigned w,unsigned h,std::vector<std::uint16_t>& tiled);
void cameraRgbRow(const std::uint16_t* source,unsigned width,unsigned char* rgb);
}

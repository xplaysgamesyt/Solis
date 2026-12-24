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
// Camera DMA uses row-major RGB565. The original 2DS hardware report
// showed an upside-down view: correct the vertical source orientation
// once, identically in preview and saved stills. Do not mirror left/right.
// PICA textures use 8x8 Morton tiles from the lower-left.
constexpr unsigned cameraSourceRow(unsigned height,unsigned outputY){
    return height-1-outputY;
}
bool cameraPreview(const std::uint16_t* source,std::size_t count,unsigned w,unsigned h,std::vector<std::uint16_t>& tiled);
void cameraRgbRow(const std::uint16_t* source,unsigned width,unsigned char* rgb);
}

#pragma once
#include <string>
#include <vector>
namespace ultra {
// Full-resolution pre-tiled RGB565 hero. Its logical view is 400:205;
// the 512x256 storage is resampled on the Mac before packaging.
constexpr unsigned BackdropWidth=512,BackdropHeight=256;
constexpr unsigned BackdropBytes=BackdropWidth*BackdropHeight*2;
bool readPreparedBackdrop(const std::string& path,std::vector<unsigned char>& pixels);
}

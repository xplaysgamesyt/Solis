#pragma once
#include <string>
#include <vector>
namespace ultra {
constexpr unsigned ArtSize=256,ArtBytes=ArtSize*ArtSize*2;
// Decode local JPEG to full RGB565 tiled texture, preserving source aspect ratio
// within the specified destination aspect. No network or external artwork.
bool readJpegImage(const std::string& path,std::vector<unsigned char>& texture,std::string& error,unsigned aspectW=1,unsigned aspectH=1,unsigned textureW=ArtSize,unsigned textureH=ArtSize,bool fill=false);
}

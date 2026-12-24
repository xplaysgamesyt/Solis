#pragma once
#include "media_format.hpp"
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
namespace ultra {
// Native, narrow ISO-BMFF profile: constant-rate MJPEG <=256x144, PCM16 mono or silent.
// This is not a generic H.264/HEVC decoder. Data and sample indexes are bounds checked.
constexpr unsigned Mp4Width=256, Mp4Height=144, Mp4TexWidth=256, Mp4TexHeight=256;
constexpr unsigned Mp4TextureBytes=Mp4TexWidth*Mp4TexHeight*2;
class Mp4Reader {
public:
    bool open(std::FILE* file,MovieHeader& info,std::string& error);
    bool read(std::FILE* file,unsigned index,std::vector<unsigned char>& texture,void* pcm,std::string& error);
    void reset();
    bool silentFallback()const{return audioIgnored_;}
private:
    struct Sample { std::uint32_t offset=0,size=0; };
    struct AudioChunk { std::uint32_t offset=0,first=0,count=0; };
    std::vector<Sample> frames_;
    std::vector<AudioChunk> audio_;
    std::vector<unsigned char> jpeg_;
    unsigned width_=0,height_=0,fps_=0,audioCount_=0;
    bool audioIgnored_=false;
};
}

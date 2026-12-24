#pragma once
#include "media_format.hpp"
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
namespace ultra {
// Native, narrow ISO-BMFF profile: constant-rate MJPEG up to 400x224, PCM16 mono or silent.
// This is not a generic H.264/HEVC decoder. Data and sample indexes are bounds checked.
constexpr unsigned Mp4Width=256, Mp4Height=144, Mp4TexWidth=256, Mp4TexHeight=256;
constexpr unsigned Mp4TextureBytes=Mp4TexWidth*Mp4TexHeight*2;
constexpr unsigned Mp4SharpWidth=400,Mp4SharpHeight=224,Mp4SharpTexWidth=512,Mp4SharpTexHeight=256;
constexpr unsigned Mp4SharpTextureBytes=Mp4SharpTexWidth*Mp4SharpTexHeight*2;
constexpr bool mp4Sharp(unsigned w,unsigned h){return w>Mp4Width||h>Mp4Height;}
constexpr bool mp4Dimensions(unsigned w,unsigned h){return w&&h&&w<=Mp4SharpWidth&&h<=Mp4SharpHeight;}
class Mp4Reader {
public:
    bool open(std::FILE* file,MovieHeader& info,std::string& error);
    bool read(std::FILE* file,unsigned index,std::vector<unsigned char>& texture,void* pcm,std::string& error);
    void reset();
    bool silentFallback()const{return audioIgnored_;}
    bool sharp()const{return mp4Sharp(width_,height_);}
    unsigned width()const{return width_;}
    unsigned height()const{return height_;}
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

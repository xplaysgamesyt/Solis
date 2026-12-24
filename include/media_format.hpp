#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
namespace ultra {
constexpr unsigned VideoWidth=256, VideoHeight=128, VideoFps=12, VideoRate=24000;
constexpr unsigned TextureBytes=VideoWidth*VideoHeight*2, AudioSamples=VideoRate/VideoFps, AudioBytes=AudioSamples*2;
constexpr unsigned MaxPackedBytes=66000;
constexpr unsigned SmdhBytes=0x36c0;
// PICA200 tiled RGB565 pixel offset. x/y are measured from the texture's bottom-left.
std::size_t tiledIndex(unsigned x,unsigned y,unsigned width);
// SMDH metadata: local metadata only, no bundled commercial artwork.
bool parseSmdh(const unsigned char* data,std::size_t size,std::string& name,std::vector<std::uint16_t>& icon);
void flipGameIcon(std::vector<std::uint16_t>& icon);
bool readHomebrewSmdh(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon);
std::vector<std::string> loadKeys(const std::string& path);
bool saveKeys(const std::string& path,const std::vector<std::string>& keys);
void recordRecent(std::vector<std::string>& keys,const std::string& key,std::size_t cap=30);
bool toggleKey(std::vector<std::string>& keys,const std::string& key,std::size_t cap=256);
constexpr bool supportedMovieFps(unsigned fps){return fps==12||fps==15||fps==20||fps==24||fps==25||fps==30;}
struct MovieHeader { unsigned frames=0; bool audio=false; unsigned fps=VideoFps; unsigned audioSamples()const{return VideoRate/fps;} unsigned audioBytes()const{return audioSamples()*2;} };
bool readMovieHeader(std::FILE* file,MovieHeader& info,std::string& error);
bool readMovieFrame(std::FILE* file,std::vector<unsigned char>& texture,void* pcm,std::string& error,unsigned pcmBytes=AudioBytes);
bool readPhoto(const std::string& path,std::vector<unsigned char>& texture,std::string& error);
}

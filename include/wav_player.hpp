#pragma once
#include <3ds.h>
#include "ultra_core.hpp"
#include "mp3_decoder.hpp"
#include <array>
namespace ultra {
// Local WAV/MP3 player (name retained for source compatibility).
class WavPlayer {
public:
    ~WavPlayer(){stop();}
    bool play(const std::string& path,std::string& message);
    void stop();
    void pump();
    void togglePause();
    void setVolume(int percent);
    bool active()const{return ready_;}
    bool paused()const{return paused_;}
    unsigned seconds()const;
    unsigned duration()const{return info_.rate?static_cast<unsigned>(totalFrames_/info_.rate):0;}
    const std::string& path()const{return path_;}
    const std::string& status()const{return status_;}
private:
    static constexpr unsigned Frames=4096,Bytes=Frames*4;
    std::array<ndspWaveBuf,4> buffers_{};
    std::array<void*,4> memory_{};
    std::FILE* file_=nullptr;
    Mp3Decoder mp3_;
    WavInfo info_{};
    std::uint64_t totalFrames_=0,completed_=0;
    std::uint32_t remaining_=0;
    int volume_=70;
    bool ready_=false,paused_=false,ioError_=false,mp3Mode_=false,eof_=false;
    std::string path_,status_="Stopped";
};
}

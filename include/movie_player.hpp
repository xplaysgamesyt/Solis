#pragma once
#include <3ds.h>
#include "media_format.hpp"
#include "mp4_reader.hpp"
#include <array>
namespace ultra {
class MoviePlayer {
public:
    ~MoviePlayer(){ close(); }
    bool open(const std::string& path,std::string& message);
    void close();
    bool tick(double ms);
    void togglePause();
    void setVolume(int percent);
    bool seek(unsigned frame);
    bool paused()const{return paused_;}
    bool ended()const{return ended_;}
    bool audio()const{return dsp_;}
    unsigned frame()const{return displayIndex_;}
    bool isMp4()const{return isMp4_;}
    bool sharpMp4()const{return isMp4_&&mp4_.sharp();}
    unsigned width()const{return isMp4_?mp4_.width():VideoWidth;}
    unsigned height()const{return isMp4_?mp4_.height():VideoHeight;}
    unsigned fps()const{return info_.fps;}
    unsigned total()const{return info_.frames;}
    const std::string& status()const{return status_;}
    const std::vector<unsigned char>& image()const{return image_;}
private:
    struct Slot { std::vector<unsigned char> texture; void* pcm=nullptr; ndspWaveBuf wave{}; unsigned index=0; bool valid=false; };
    std::array<Slot,5> slots_{};
    std::FILE* file_=nullptr;
    MovieHeader info_{};
    Mp4Reader mp4_;
    bool isMp4_=false;
    int volume_=70;
    std::vector<unsigned char> image_,silentBuffer_;
    unsigned readIndex_=0,displayIndex_=0;
    bool dsp_=false,paused_=false,ended_=false,failed_=false;
    double elapsed_=0;
    std::string status_;
    bool fill(Slot& slot);
    bool readNext(std::vector<unsigned char>& texture,void* pcm,std::string& err);
    std::string playingStatus()const;
    bool silentNext();
    void stopDsp();
};
}

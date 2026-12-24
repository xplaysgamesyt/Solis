#include "wav_player.hpp"
#include "boot.hpp"
#include <algorithm>
namespace ultra {
bool WavPlayer::play(const std::string& path,std::string& message){
    stop();
    mp3Mode_=extension(path)==".mp3";
    if(mp3Mode_){
        if(!mp3_.open(path,message)){stop();return false;}
        info_.rate=mp3_.rate();info_.channels=mp3_.channels();info_.bits=16;totalFrames_=mp3_.totalFrames();
    }else{
        file_=std::fopen(path.c_str(),"rb");
        if(!readWavInfo(file_,info_,message)){stop();return false;}
        remaining_=info_.bytes;totalFrames_=info_.frames();
    }
    Result dspResult=-1;
    if(serviceAvailable("dsp::DSP")){
        bootPending("Opening audio service");srvSetBlockingPolicy(true);dspResult=ndspInit();srvSetBlockingPolicy(false);bootComplete("Audio service request returned");
    }
    if(R_FAILED(dspResult)){stop();message="DSP unavailable; use a DSP-capable homebrew setup.";return false;}
    ready_=true;
    for(auto& m:memory_){m=linearAlloc(Bytes);if(!m){stop();message="Not enough audio buffer memory.";return false;}}
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);ndspChnReset(0);ndspChnSetInterp(0,NDSP_INTERP_LINEAR);
    ndspChnSetRate(0,static_cast<float>(info_.rate));ndspChnSetFormat(0,info_.channels==2?NDSP_FORMAT_STEREO_PCM16:NDSP_FORMAT_MONO_PCM16);
    setVolume(volume_);path_=path;status_=mp3Mode_?"Playing MP3":"Playing WAV";
    pump();
    if(!ready_){message=status_;return false;}
    message=status_;return true;
}
void WavPlayer::stop(){
    if(ready_){ndspChnWaveBufClear(0);ndspChnReset(0);ndspExit();}
    ready_=paused_=ioError_=mp3Mode_=eof_=false;
    for(auto& m:memory_){if(m)linearFree(m);m=nullptr;}
    buffers_={};
    if(file_){std::fclose(file_);file_=nullptr;}
    mp3_.close();remaining_=0;info_={};totalFrames_=completed_=0;path_.clear();status_="Stopped";
}
void WavPlayer::setVolume(int percent){volume_=std::clamp(percent,0,100);if(ready_){float mix[12]={};mix[0]=mix[1]=volume_/100.f;ndspChnSetMix(0,mix);}}
void WavPlayer::togglePause(){if(!ready_)return;paused_=!paused_;ndspChnSetPaused(0,paused_);status_=paused_?"Paused":mp3Mode_?"Playing MP3":"Playing WAV";}
unsigned WavPlayer::seconds()const{
    if(!ready_||!info_.rate)return 0;
    std::uint64_t frames=completed_;
    for(const auto& b:buffers_){
        if(b.status==NDSP_WBUF_DONE)frames+=b.nsamples;
        else if(b.status==NDSP_WBUF_PLAYING)frames+=std::min(b.nsamples,ndspChnGetSamplePos(0));
    }
    if(totalFrames_)frames=std::min(frames,totalFrames_);
    return static_cast<unsigned>(frames/info_.rate);
}
void WavPlayer::pump(){
    if(!ready_||paused_)return;
    const unsigned frameBytes=info_.channels*2;
    bool queued=false;
    for(unsigned i=0;i<buffers_.size();++i){
        auto& b=buffers_[i];
        if(b.status==NDSP_WBUF_QUEUED||b.status==NDSP_WBUF_PLAYING){queued=true;continue;}
        if(b.status==NDSP_WBUF_DONE){completed_+=b.nsamples;b={};}
        if(eof_)continue;
        unsigned gotFrames=0;
        if(mp3Mode_){
            gotFrames=static_cast<unsigned>(mp3_.read(static_cast<std::int16_t*>(memory_[i]),Frames));
            if(gotFrames<Frames){eof_=true;ioError_=mp3_.failed();}
        }else{
            unsigned take=std::min<std::uint32_t>(remaining_,Frames*frameBytes);
            unsigned got=std::fread(memory_[i],1,take,file_);
            remaining_-=got;gotFrames=got/frameBytes;
            if(got!=take){ioError_=true;eof_=true;}
            if(!remaining_)eof_=true;
        }
        if(!gotFrames)continue;
        DSP_FlushDataCache(memory_[i],gotFrames*frameBytes);
        b={};b.data_vaddr=memory_[i];b.nsamples=gotFrames;
        ndspChnWaveBufAdd(0,&b);queued=true;
    }
    if(!queued&&eof_){const bool err=ioError_;stop();status_=err?"Audio decode/read error":"Playback finished";}
}
}

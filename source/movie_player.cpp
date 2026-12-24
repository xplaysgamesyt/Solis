#include "movie_player.hpp"
#include "boot.hpp"
#include <algorithm>
#include "ultra_core.hpp"
namespace ultra {
void MoviePlayer::stopDsp(){
    if(dsp_){ndspChnWaveBufClear(0);ndspChnReset(0);ndspExit();dsp_=false;}
    for(auto& s:slots_){if(s.pcm)linearFree(s.pcm);s.pcm=nullptr;s.wave={};s.valid=false;s.texture.clear();}
}
void MoviePlayer::close(){stopDsp();if(file_)std::fclose(file_);file_=nullptr;mp4_.reset();isMp4_=false;info_={};image_.clear();silentBuffer_.clear();readIndex_=displayIndex_=0;paused_=ended_=failed_=false;elapsed_=0;status_.clear();}
bool MoviePlayer::readNext(std::vector<unsigned char>& texture,void* pcm,std::string& err){
    return isMp4_?mp4_.read(file_,readIndex_,texture,pcm,err):readMovieFrame(file_,texture,pcm,err,info_.audioBytes());
}
std::string MoviePlayer::playingStatus()const{
    return std::string("Playing / ")+(dsp_?"audio":info_.audio?"DSP unavailable (silent)":isMp4_&&mp4_.silentFallback()?"unsupported audio (silent)":"silent");
}
bool MoviePlayer::fill(Slot& s){
    s.valid=false;if(readIndex_>=info_.frames||failed_)return false;
    std::string err;
    if(!readNext(s.texture,s.pcm,err)){failed_=true;status_=err;return false;}
    s.index=readIndex_++;s.valid=true;s.wave={};s.wave.data_vaddr=s.pcm;s.wave.nsamples=info_.audioSamples();
    DSP_FlushDataCache(s.pcm,info_.audioBytes());ndspChnWaveBufAdd(0,&s.wave);return true;
}
bool MoviePlayer::silentNext(){
    if(readIndex_>=info_.frames){ended_=true;status_="Finished";return false;}
    std::array<unsigned char,AudioBytes> pcm{};std::string err;
    if(!readNext(silentBuffer_,pcm.data(),err)){failed_=ended_=true;status_=err;return false;}
    image_.swap(silentBuffer_);displayIndex_=readIndex_++;return true;
}
bool MoviePlayer::open(const std::string& path,std::string& message){
    close();file_=std::fopen(path.c_str(),"rb");
    isMp4_=extension(path)==".mp4"||extension(path)==".m4v";
    if(!(isMp4_?mp4_.open(file_,info_,message):readMovieHeader(file_,info_,message))){close();return false;}
    Result dspResult=-1;
    if(info_.audio&&serviceAvailable("dsp::DSP")){
        bootPending("Opening movie audio service");srvSetBlockingPolicy(true);dspResult=ndspInit();srvSetBlockingPolicy(false);bootComplete("Movie audio request returned");
    }
    if(info_.audio&&R_SUCCEEDED(dspResult)){
        dsp_=true;
        for(auto& s:slots_){s.pcm=linearAlloc(info_.audioBytes());if(!s.pcm){stopDsp();break;}}
    }
    if(dsp_){
        ndspSetOutputMode(NDSP_OUTPUT_STEREO);ndspChnReset(0);ndspChnSetInterp(0,NDSP_INTERP_LINEAR);ndspChnSetRate(0,VideoRate);ndspChnSetFormat(0,NDSP_FORMAT_MONO_PCM16);
        setVolume(volume_);ndspChnSetPaused(0,true);
        for(auto& s:slots_)if(!fill(s))break;
        if(!slots_[0].valid){message=status_.empty()?"No movie frames.":status_;close();return false;}
        image_=slots_[0].texture;displayIndex_=slots_[0].index;ndspChnSetPaused(0,false);
        if(!failed_)status_=playingStatus();
    }else{
        if(!silentNext()){message=status_;close();return false;}
        status_=playingStatus();
    }
    message=status_;return true;
}
void MoviePlayer::setVolume(int percent){volume_=std::clamp(percent,0,100);if(dsp_){float mix[12]={};mix[0]=mix[1]=volume_/100.f;ndspChnSetMix(0,mix);}}
bool MoviePlayer::seek(unsigned frame){
    if(!file_||!isMp4_||!info_.frames)return false;
    bool keepPaused=paused_;readIndex_=std::min(frame,info_.frames-1);displayIndex_=readIndex_;
    ended_=failed_=false;elapsed_=0;
    if(dsp_){
        ndspChnSetPaused(0,true);ndspChnWaveBufClear(0);
        // Buffers remain allocated; clear all wave references only after removing queue.
        for(auto& slot:slots_){slot.valid=false;slot.wave={};}
        for(auto& slot:slots_)if(!fill(slot))break;
        if(!slots_[0].valid){ended_=true;return false;}
        image_=slots_[0].texture;displayIndex_=slots_[0].index;
        ndspChnSetPaused(0,keepPaused);
    }else if(!silentNext())return false;
    paused_=keepPaused;if(!failed_)status_=paused_?"Paused":playingStatus();return true;
}
void MoviePlayer::togglePause(){if(!file_||ended_)return;paused_=!paused_;if(dsp_)ndspChnSetPaused(0,paused_);status_=paused_?"Paused":playingStatus();}
bool MoviePlayer::tick(double ms){
    if(!file_||paused_||ended_)return false;
    if(!dsp_){
        elapsed_+=std::clamp(ms,0.0,250.0);
        if(elapsed_<1000.0/info_.fps)return false;
        elapsed_-=1000.0/info_.fps;
        silentNext();return true;
    }
    bool changed=false;Slot* latest=nullptr;
    // Select the frame corresponding to the playing audio packet. If the DSP
    // advanced more than one packet, show the newest eligible frame.
    for(auto& s:slots_)if(s.valid&&(s.wave.status==NDSP_WBUF_PLAYING||s.wave.status==NDSP_WBUF_DONE))if(!latest||s.index>latest->index)latest=&s;
    if(latest&&latest->index>displayIndex_){image_=latest->texture;displayIndex_=latest->index;changed=true;}
    // Refill in the original sequence order, even after a slow render.
    for(unsigned i=0;i<slots_.size();i++){
        Slot* free=nullptr;
        for(auto& s:slots_)if(s.valid&&s.wave.status==NDSP_WBUF_DONE&&(!free||s.index<free->index))free=&s;
        if(!free)break;
        fill(*free);
    }
    bool queued=false;for(auto& s:slots_)if(s.valid&&(s.wave.status==NDSP_WBUF_QUEUED||s.wave.status==NDSP_WBUF_PLAYING))queued=true;
    if(!queued&&(readIndex_>=info_.frames||failed_)){ended_=true;if(!failed_)status_="Finished";changed=true;}
    return changed;
}
}

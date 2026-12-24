#include "mp3_decoder.hpp"
#include <new>
#include <climits>
#include <algorithm>
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_NO_STDIO
#include "third_party/minimp3/minimp3_ex.h"
namespace ultra {
struct Mp3Decoder::State {
    std::FILE* file=nullptr;
    mp3dec_ex_t decoder{};
    mp3dec_io_t io{};
    bool opening=true;
    std::size_t budget=4*1024*1024;
    static size_t read(void* buf,size_t n,void* context){
        auto& self=*static_cast<State*>(context);
        if(self.opening){n=std::min(n,self.budget);self.budget-=n;}
        return std::fread(buf,1,n,self.file);
    }
    static int seek(uint64_t position,void* context){
        auto& self=*static_cast<State*>(context);
        if(position>LONG_MAX)return -1;
        return std::fseek(self.file,static_cast<long>(position),SEEK_SET);
    }
};
bool Mp3Decoder::open(const std::string& path,std::string& error){
    close();
    state_=new(std::nothrow) State;
    if(!state_){error="Cannot allocate MP3 decoder.";return false;}
    auto& s=*state_;
    s.file=std::fopen(path.c_str(),"rb");
    if(!s.file){close();error="Cannot open MP3.";return false;}
    s.io={State::read,&s,State::seek,&s};
    int result=mp3dec_ex_open_cb(&s.decoder,&s.io,MP3D_SEEK_TO_SAMPLE|MP3D_DO_NOT_SCAN);
    s.opening=false;
    if(result||s.decoder.info.layer!=3||s.decoder.info.channels<1||s.decoder.info.channels>2||s.decoder.info.hz<8000||s.decoder.info.hz>48000){
        close();error="Unsupported or damaged MP3.";return false;
    }
    error.clear();return true;
}
void Mp3Decoder::close(){if(state_){mp3dec_ex_close(&state_->decoder);if(state_->file)std::fclose(state_->file);delete state_;state_=nullptr;}}
unsigned Mp3Decoder::rate()const{return state_?state_->decoder.info.hz:0;}
unsigned Mp3Decoder::channels()const{return state_?state_->decoder.info.channels:0;}
std::uint64_t Mp3Decoder::totalFrames()const{return channels()?state_->decoder.samples/channels():0;}
std::size_t Mp3Decoder::read(std::int16_t* dst,std::size_t frames){return channels()&&dst?mp3dec_ex_read(&state_->decoder,dst,frames*channels())/channels():0;}
bool Mp3Decoder::failed()const{return state_&&(state_->decoder.last_error||std::ferror(state_->file));}
}

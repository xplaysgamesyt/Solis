#include "mp3_decoder.hpp"
#include "music_tags.hpp"
#include <cassert>
#include <array>
#include <iostream>
using namespace ultra;
int main(int argc,char** argv){
    assert(argc==5);
    auto tags=readMusicTags(argv[4]);assert(tags.title=="Solis test tone"&&tags.artist=="Local audio"&&tags.album=="Decoder fixture");
    assert(readMusicTags(argv[3]).title.empty());
    for(int i=1;i<=2;++i){
        Mp3Decoder decoder;std::string err;
        assert(decoder.open(argv[i],err));
        const auto channels=decoder.channels(),rate=decoder.rate();
        assert(channels==(i==1?2:1));assert(rate==(i==1?44100:22050));
        std::array<std::int16_t,8192> pcm{};
        std::uint64_t samples=0;unsigned nonzero=0;
        for(;;){auto n=decoder.read(pcm.data(),4096);if(!n)break;samples+=n;for(unsigned j=0;j<n*channels;j++)nonzero+=pcm[j]!=0;}
        assert(!decoder.failed()&&samples>rate*1.9&&samples<rate*2.2&&nonzero>rate);
        decoder.close();assert(!decoder.rate());
    }
    Mp3Decoder decoder;std::string err;assert(!decoder.open(argv[3],err));
    std::cout<<"PASS: native file-backed MP3 decode (stereo VBR, mono CBR), EOF, invalid input\n";
}

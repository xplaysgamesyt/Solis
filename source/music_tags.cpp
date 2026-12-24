#include "music_tags.hpp"
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
namespace ultra {
namespace {
uint32_t number(const unsigned char* b,bool sync){
    uint32_t n=0;for(int i=0;i<4;i++){if(sync&&(b[i]&128))return UINT32_MAX;n=(n<<(sync?7:8))|b[i];}return n;
}
std::string text(const unsigned char* data,std::size_t n){
    if(n<2)return {};
    int encoding=*data++;--n;std::string out;
    auto put=[&](unsigned c){if(out.size()>=100)return;out+=c>=32&&c<=126?static_cast<char>(c):'?';};
    if(encoding==0||encoding==3){
        for(std::size_t i=0;i<n&&data[i]&&out.size()<100;i++){
            unsigned c=data[i];if(encoding==3&&(c&192)==128)continue;put(c);
        }
    }else if(encoding==1||encoding==2){
        bool little=false;
        if(encoding==1){
            if(n<2)return {};
            if(data[0]==255&&data[1]==254)little=true;else if(data[0]!=254||data[1]!=255)return {};
            data+=2;n-=2;
        }
        for(std::size_t i=0;i+1<n&&out.size()<100;i+=2){
            unsigned c=little?(data[i]|data[i+1]<<8):(data[i]<<8|data[i+1]);if(!c)break;put(c);
        }
    }
    return out;
}
}
MusicTags readMusicTags(const std::string& path){
    MusicTags result;FILE* f=std::fopen(path.c_str(),"rb");if(!f)return result;
    unsigned char head[10]{};
    if(std::fread(head,1,10,f)!=10||std::memcmp(head,"ID3",3)||(head[3]!=3&&head[3]!=4)||head[5]&0xC0){std::fclose(f);return result;}
    uint32_t bytes=number(head+6,true);
    if(bytes==UINT32_MAX){std::fclose(f);return result;}
    // Large embedded pictures, extended headers and unsynchronized tags are not decoded.
    bytes=std::min<std::uint32_t>(bytes,128u*1024u);
    std::vector<unsigned char> data(bytes);
    auto got=std::fread(data.data(),1,bytes,f);std::fclose(f);
    for(std::size_t off=0;off+10<=got;){
        auto* frame=data.data()+off;if(!frame[0])break;
        uint32_t len=number(frame+4,head[3]==4);
        if(!len||len>got-off-10)break;
        if(!frame[8]&&!frame[9]){
            if(std::memcmp(frame,"TIT2",4)==0)result.title=text(frame+10,len);
            else if(std::memcmp(frame,"TPE1",4)==0)result.artist=text(frame+10,len);
            else if(std::memcmp(frame,"TALB",4)==0)result.album=text(frame+10,len);
        }
        off+=10+len;
    }
    return result;
}
}

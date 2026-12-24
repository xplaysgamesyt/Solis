#include "title_cache.hpp"
#include <cstdio>
#include <array>
#include <cstring>
#include <utility>
#include <zlib.h>
namespace ultra {
namespace {
constexpr unsigned IconWords=4096, NameMax=100, HeaderBytes=16;
constexpr char Signature[]="SLT1";
void put32(unsigned char* p,std::uint32_t val){for(unsigned i=0;i<4;i++)p[i]=static_cast<unsigned char>(val>>(i*8));}
std::uint32_t get32(const unsigned char* p){return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
std::uint32_t checksum(const std::string& name,const std::vector<std::uint16_t>& icon){
    auto crc=crc32(0,reinterpret_cast<const unsigned char*>(name.data()),name.size());
    return static_cast<std::uint32_t>(icon.empty()?crc:crc32(crc,reinterpret_cast<const unsigned char*>(icon.data()),icon.size()*2));
}
bool cleanName(const std::string& s){
    if(s.empty()||s.size()>NameMax)return false;
    for(unsigned char c:s)if(c<32||c==127)return false;
    return true;
}
}
std::string titleCachePath(const std::string& directory,unsigned media,std::uint64_t id){
    char leaf[32];std::snprintf(leaf,sizeof leaf,"/%u-%016llX.slt",media,static_cast<unsigned long long>(id));
    return directory+leaf;
}
bool loadTitleMetadata(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon){
    FILE* f=std::fopen(path.c_str(),"rb");if(!f)return false;
    std::array<unsigned char,HeaderBytes> h{};
    bool good=std::fread(h.data(),1,h.size(),f)==h.size()&&std::memcmp(h.data(),Signature,4)==0;
    auto length=get32(h.data()+4),words=get32(h.data()+8);
    good=good&&length>0&&length<=NameMax&&(words==0||words==IconWords);
    std::string n;std::vector<std::uint16_t> pixels;
    if(good){
        n.resize(length);pixels.resize(words);
        good=std::fread(n.data(),1,length,f)==length&&(!words||std::fread(pixels.data(),2,words,f)==words)&&
             std::fgetc(f)==EOF&&!std::ferror(f)&&cleanName(n)&&checksum(n,pixels)==get32(h.data()+12);
    }
    std::fclose(f);
    if(!good)return false;
    name=std::move(n);icon=std::move(pixels);return true;
}
bool saveTitleMetadata(const std::string& path,const std::string& name,const std::vector<std::uint16_t>& icon){
    if(!cleanName(name)||(icon.size()!=0&&icon.size()!=IconWords))return false;
    auto temp=path+".tmp";FILE* f=std::fopen(temp.c_str(),"wb");if(!f)return false;
    std::array<unsigned char,HeaderBytes> h{};std::memcpy(h.data(),Signature,4);
    put32(h.data()+4,name.size());put32(h.data()+8,icon.size());put32(h.data()+12,checksum(name,icon));
    bool ok=std::fwrite(h.data(),1,h.size(),f)==h.size()&&std::fwrite(name.data(),1,name.size(),f)==name.size()&&(icon.empty()||std::fwrite(icon.data(),2,icon.size(),f)==icon.size());
    if(std::fclose(f)!=0)ok=false;
    if(ok){
        if(std::rename(temp.c_str(),path.c_str())==0)return true;
        // Some FAT implementations refuse to rename over an existing entry.
        // Only remove an already validated cache record, never another file.
        std::string oldName;std::vector<std::uint16_t> oldIcon;
        if(loadTitleMetadata(path,oldName,oldIcon)&&std::remove(path.c_str())==0&&std::rename(temp.c_str(),path.c_str())==0)return true;
    }
    std::remove(temp.c_str());return false;
}
}

#include "installed_snapshot.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <cstdio>
#include <set>
#include <utility>
#include <zlib.h>
namespace ultra {
namespace {
constexpr unsigned MaxName=100,IconWords=4096,Header=16;
constexpr std::size_t MaxBytes=MAX_FILES*(16+MaxName+IconWords*2);
void put32(std::vector<unsigned char>& b,std::uint32_t x){for(unsigned i=0;i<4;i++)b.push_back(static_cast<unsigned char>(x>>(8*i)));}
std::uint32_t get32(const unsigned char* b){return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);}
bool cleanName(const std::string& s){if(s.empty()||s.size()>MaxName)return false;for(unsigned char c:s)if(c<32||c==127)return false;return true;}
std::uint32_t checksum(const std::vector<unsigned char>& b){return static_cast<std::uint32_t>(crc32(0,b.data(),b.size()));}
}
bool validInstalledKey(std::uint64_t id,unsigned media){auto kind=id>>32;return (media==0||media==1)&&(kind==0x00040000||kind==0x00048004);}
Entry makeInstalledEntry(std::uint64_t id,unsigned media,const std::string& name){
    Entry e;char hex[17]{};std::snprintf(hex,sizeof hex,"%016llX",static_cast<unsigned long long>(id));
    e.titleId=id;e.mediaType=media;e.path=hex;
    e.name=name.empty()?std::string("Title ")+hex:name;
    e.detail=std::string(media==1?"SD / ":"NAND / ")+hex;return e;
}
bool loadInstalledSnapshot(const std::string& path,std::vector<Entry>& entries){
    FILE* f=std::fopen(path.c_str(),"rb");if(!f)return false;
    unsigned char h[Header]{};
    bool ok=std::fread(h,1,Header,f)==Header&&!std::memcmp(h,"SLI2",4);
    auto count=get32(h+4),size=get32(h+8);
    ok=ok&&count<=MAX_FILES&&size<=MaxBytes&&(count==0?size==0:size>=count*16u);
    std::vector<unsigned char> data;
    if(ok){data.resize(size);ok=(!size||std::fread(data.data(),1,size,f)==size)&&std::fgetc(f)==EOF&&!std::ferror(f)&&checksum(data)==get32(h+12);}
    std::fclose(f);if(!ok)return false;
    std::vector<Entry> out;out.reserve(count);std::set<std::pair<unsigned,std::uint64_t>> seen;
    std::size_t at=0;
    for(unsigned i=0;i<count;i++){
        if(data.size()-at<16)return false;
        auto p=data.data()+at;std::uint64_t id=std::uint64_t(get32(p))|(std::uint64_t(get32(p+4))<<32);
        unsigned media=p[8],length=p[9],words=unsigned(p[10])|(unsigned(p[11])<<8);
        if(get32(p+12)!=0||!validInstalledKey(id,media)||!seen.emplace(media,id).second||!length||length>MaxName||(words&&words!=IconWords))return false;
        at+=16;if(data.size()-at<length+words*2u)return false;
        std::string name(reinterpret_cast<const char*>(data.data()+at),length);at+=length;
        if(!cleanName(name))return false;
        auto e=makeInstalledEntry(id,media,name);e.icon.resize(words);
        for(unsigned j=0;j<words;j++)e.icon[j]=std::uint16_t(data[at+2*j])|(std::uint16_t(data[at+2*j+1])<<8);
        at+=words*2u;out.push_back(std::move(e));
    }
    if(at!=data.size())return false;
    entries=std::move(out);return true;
}
bool saveInstalledSnapshot(const std::string& path,const std::vector<Entry>& entries){
    if(entries.size()>MAX_FILES)return false;
    std::vector<unsigned char> data;data.reserve(entries.size()*128);
    std::set<std::pair<unsigned,std::uint64_t>> seen;
    for(auto& e:entries){
        if(!validInstalledKey(e.titleId,e.mediaType)||!seen.emplace(e.mediaType,e.titleId).second||
           !cleanName(e.name)||(e.icon.size()&&e.icon.size()!=IconWords))return false;
        put32(data,static_cast<std::uint32_t>(e.titleId));put32(data,static_cast<std::uint32_t>(e.titleId>>32));
        unsigned words=e.icon.size();data.push_back(static_cast<unsigned char>(e.mediaType));data.push_back(static_cast<unsigned char>(e.name.size()));
        data.push_back(static_cast<unsigned char>(words));data.push_back(static_cast<unsigned char>(words>>8));put32(data,0);
        data.insert(data.end(),e.name.begin(),e.name.end());
        for(auto pixel:e.icon){data.push_back(static_cast<unsigned char>(pixel));data.push_back(static_cast<unsigned char>(pixel>>8));}
    }
    std::vector<unsigned char> h{'S','L','I','2'};put32(h,entries.size());put32(h,data.size());put32(h,checksum(data));
    auto temp=path+".tmp";FILE* f=std::fopen(temp.c_str(),"wb");if(!f)return false;
    bool ok=std::fwrite(h.data(),1,h.size(),f)==h.size()&&(data.empty()||std::fwrite(data.data(),1,data.size(),f)==data.size());
    if(std::fclose(f)!=0)ok=false;
    if(ok){
        if(std::rename(temp.c_str(),path.c_str())==0)return true;
        // The snapshot is disposable, but keep a validated prior copy if FAT refuses replacement.
        std::vector<Entry> previous;
        if(loadInstalledSnapshot(path,previous)&&std::remove(path.c_str())==0&&std::rename(temp.c_str(),path.c_str())==0)return true;
    }
    std::remove(temp.c_str());return false;
}
}

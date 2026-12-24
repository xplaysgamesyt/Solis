#include "media_format.hpp"
#include <algorithm>
#include <array>
#include <climits>
#include <cstring>
#include <zlib.h>
namespace ultra {
namespace {
unsigned le16(const unsigned char* p) { return p[0]|(unsigned(p[1])<<8); }
std::uint32_t le32(const unsigned char* p) { return p[0]|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24); }
std::string titleAt(const unsigned char* p) {
    std::string name;
    // The launcher currently renders a region-safe ASCII subset of metadata.
    for(unsigned i=0;i<64;i++) {
        unsigned c=le16(p+2*i); if(!c) break;
        if(c>=32&&c<127) name+=static_cast<char>(c);
        else if(c==10||c==13||c==9) name+=' ';
        else if(c>=0x00c0&&c<=0x00ff) { static const char latin[]="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"; name+=latin[c-0xc0]; }
        else name+='?';
    }
    auto n=name.find_last_not_of(' '); if(n!=std::string::npos) name.resize(n+1); else name.clear();
    return name;
}
bool readPacked(std::FILE* f,std::vector<unsigned char>& texture,std::string& error) {
    unsigned char n[4]; if(!f||std::fread(n,1,4,f)!=4) {error="Media packet is truncated.";return false;}
    std::uint32_t bytes=le32(n);
    if(bytes==0||bytes>MaxPackedBytes) {error="Invalid compressed packet size.";return false;}
    std::vector<unsigned char> packed(bytes);
    if(std::fread(packed.data(),1,bytes,f)!=bytes) {error="Media data is truncated.";return false;}
    texture.resize(TextureBytes); uLongf out=texture.size();
    if(uncompress(texture.data(),&out,packed.data(),packed.size())!=Z_OK||out!=TextureBytes) {error="Invalid image packet.";return false;}
    return true;
}
}
std::size_t tiledIndex(unsigned x,unsigned y,unsigned width) {
    unsigned m=0; for(unsigned i=0;i<3;i++){m|=((x>>i)&1u)<<(2*i);m|=((y>>i)&1u)<<(2*i+1);}
    return ((y/8)*(width/8)+(x/8))*64+m;
}
bool parseSmdh(const unsigned char* data,std::size_t size,std::string& name,std::vector<std::uint16_t>& icon) {
    if(!data||size<SmdhBytes||std::memcmp(data,"SMDH",4)!=0) return false;
    name=titleAt(data+8+0x200); // English first, fall back to another populated language.
    if(name.empty()||name.find_first_not_of("? ")==std::string::npos) {
        for(unsigned i: {8u,2u,3u,4u,5u,0u}) { auto candidate=titleAt(data+8+i*0x200); if(!candidate.empty()&&candidate.find_first_not_of("? ")!=std::string::npos) {name=candidate;break;} }
    }
    if(name.find_first_not_of("? ")==std::string::npos) name.clear();
    // Fill every texel, preserving the orientation verified in Beta 2. Interpolate
    // RGB channels (not packed 565 integers) so enlargement has no block edges.
    // 48x48 native SMDH data remains the detail ceiling; local art adds real detail.
    icon.resize(64*64);
    const auto* pixels=data+0x24c0;
    auto sample=[&](unsigned x,unsigned y){return le16(pixels+2*tiledIndex(x,y,48));};
    for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++){
        unsigned fx=x*47*256/63,fy=y*47*256/63;
        unsigned ix=fx>>8,iy=fy>>8,jx=std::min(ix+1,47u),jy=std::min(iy+1,47u);
        unsigned dx=fx&255,dy=fy&255,a=sample(ix,iy),b=sample(jx,iy),c=sample(ix,jy),d=sample(jx,jy);
        auto channel=[&](unsigned shift,unsigned mask){
            unsigned u=((a>>shift)&mask)*(256-dx)+((b>>shift)&mask)*dx;
            unsigned v=((c>>shift)&mask)*(256-dx)+((d>>shift)&mask)*dx;
            return ((u*(256-dy)+v*dy+32768)>>16)<<shift;
        };
        icon[tiledIndex(x,y,64)]=channel(11,31)|channel(5,63)|channel(0,31);
    }
    return true;
}
void flipGameIcon(std::vector<std::uint16_t>& icon){
    if(icon.size()!=64*64)return;
    for(unsigned y=0;y<32;y++)for(unsigned x=0;x<64;x++)std::swap(icon[tiledIndex(x,y,64)],icon[tiledIndex(x,63-y,64)]);
}
bool readHomebrewSmdh(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon) {
    std::FILE* f=std::fopen(path.c_str(),"rb"); if(!f) return false;
    std::array<unsigned char,44> h{}; std::vector<unsigned char> data(SmdhBytes); bool ok=false;
    if(std::fread(h.data(),1,h.size(),f)==h.size()&&!std::memcmp(h.data(),"3DSX",4)&&le16(h.data()+4)>=44) {
        auto off=le32(h.data()+32), bytes=le32(h.data()+36);
        if(bytes>=SmdhBytes&&off>=44&&off<=0x7fffffffu&&std::fseek(f,static_cast<long>(off),SEEK_SET)==0&&std::fread(data.data(),1,data.size(),f)==data.size()) ok=parseSmdh(data.data(),data.size(),name,icon);
    }
    std::fclose(f); return ok;
}
std::vector<std::string> loadKeys(const std::string& path) {
    std::vector<std::string> out; auto* f=std::fopen(path.c_str(),"rb"); if(!f)return out; char b[512];
    while(out.size()<256&&std::fgets(b,sizeof b,f)) {
        auto len=std::strcspn(b,"\r\n"); if(len==sizeof b-1&&!std::feof(f)){int c;while((c=std::fgetc(f))!=EOF&&c!='\n'){}continue;}
        b[len]='\0'; if(len&&std::find(out.begin(),out.end(),b)==out.end()) out.emplace_back(b);
    }
    std::fclose(f);return out;
}
bool saveKeys(const std::string& path,const std::vector<std::string>& keys) {
    auto* f=std::fopen(path.c_str(),"wb");if(!f)return false; bool ok=true;
    for(const auto& k:keys) if(!k.empty()&&k.size()<511&&k.find_first_of("\r\n")==std::string::npos) if(std::fprintf(f,"%s\n",k.c_str())<0){ok=false;break;}
    if(std::fclose(f))ok=false;
    return ok;
}
void recordRecent(std::vector<std::string>& keys,const std::string& key,std::size_t cap) {
    if(key.empty()||key.size()>=511||key.find_first_of("\r\n")!=std::string::npos)return;
    keys.erase(std::remove(keys.begin(),keys.end(),key),keys.end());keys.insert(keys.begin(),key);if(keys.size()>cap)keys.resize(cap);
}
bool toggleKey(std::vector<std::string>& keys,const std::string& key,std::size_t cap) {
    auto it=std::find(keys.begin(),keys.end(),key);if(it!=keys.end()){keys.erase(it);return false;}
    if(keys.size()>=cap||key.empty()||key.size()>=511||key.find_first_of("\r\n")!=std::string::npos)return false;
    keys.push_back(key);return true;
}
bool readMovieHeader(std::FILE* f,MovieHeader& info,std::string& error) {
    info={};error.clear();unsigned char h[32];
    if(!f||std::fread(h,1,32,f)!=32||std::memcmp(h,"UVM1",4)){error="Not a valid UVM movie.";return false;}
    if(le16(h+4)!=1||le16(h+6)!=VideoWidth||le16(h+8)!=VideoHeight||!supportedMovieFps(le16(h+10))||le32(h+12)!=VideoRate||le32(h+20)>1){error="Unsupported movie profile.";return false;}
    info.frames=le32(h+16);info.audio=le32(h+20)!=0;info.fps=le16(h+10);
    if(!info.frames||info.frames>info.fps*60u*60u*8u){error="Invalid movie frame count.";return false;}
    return true;
}
bool readMovieFrame(std::FILE* f,std::vector<unsigned char>& texture,void* pcm,std::string& error,unsigned pcmBytes) {
    if(!pcmBytes||pcmBytes>AudioBytes||pcmBytes%2){error="Invalid movie audio profile.";return false;}
    if(!readPacked(f,texture,error))return false;
    if(!pcm||std::fread(pcm,1,pcmBytes,f)!=pcmBytes){error="Movie audio packet is truncated.";return false;}
    return true;
}
bool readPhoto(const std::string& path,std::vector<unsigned char>& texture,std::string& error) {
    auto* f=std::fopen(path.c_str(),"rb"); unsigned char h[8];bool ok=false;
    if(f&&std::fread(h,1,8,f)==8&&!std::memcmp(h,"UIM1",4)&&le16(h+4)==VideoWidth&&le16(h+6)==VideoHeight)ok=readPacked(f,texture,error);
    else error="Not a valid UIM photo.";
    if(f)std::fclose(f);
    return ok;
}
}

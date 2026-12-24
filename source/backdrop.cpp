#include "backdrop.hpp"
#include <cstdio>
#include <cstring>
namespace ultra {
bool readPreparedBackdrop(const std::string& path,std::vector<unsigned char>& pixels){
    pixels.clear();
    FILE* f=std::fopen(path.c_str(),"rb");if(!f)return false;
    char magic[4]{};
    bool ok=std::fread(magic,1,4,f)==4&&std::memcmp(magic,"SIB1",4)==0;
    // Refuse malformed/truncated/oversized files before allocating memory.
    if(ok)ok=std::fseek(f,0,SEEK_END)==0&&std::ftell(f)==static_cast<long>(BackdropBytes+4)&&std::fseek(f,4,SEEK_SET)==0;
    if(ok){pixels.resize(BackdropBytes);ok=std::fread(pixels.data(),1,BackdropBytes,f)==BackdropBytes&&std::fgetc(f)==EOF;}
    std::fclose(f);
    if(!ok)pixels.clear();
    return ok;
}
}

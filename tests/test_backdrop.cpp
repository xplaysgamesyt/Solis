#include "backdrop.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace ultra;
int main(){
    auto dir=fs::temp_directory_path()/("solis-art-"+std::to_string(getpid()));
    fs::create_directories(dir);auto p=(dir/"art.sib").string();
    auto write=[&](const char* magic,unsigned bytes){
        std::ofstream f(p,std::ios::binary|std::ios::trunc);
        f.write(magic,4);std::vector<char> image(bytes,42);f.write(image.data(),image.size());
    };
    std::vector<unsigned char> data(3,1);
    assert(!readPreparedBackdrop(p,data)&&data.empty());
    write("SIB1",BackdropBytes);
    assert(readPreparedBackdrop(p,data)&&data.size()==BackdropBytes&&data.front()==42&&data.back()==42);
    write("SIB0",BackdropBytes);assert(!readPreparedBackdrop(p,data)&&data.empty());
    write("SIB1",BackdropBytes-1);assert(!readPreparedBackdrop(p,data)&&data.empty());
    write("SIB1",BackdropBytes+1);assert(!readPreparedBackdrop(p,data)&&data.empty());
    fs::remove_all(dir);
    std::cout<<"PASS: full-resolution prepared backdrop, missing/bad/truncated/oversize refusal\n";
}

#include "title_cache.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace ultra;
int main(){
    auto dir=fs::temp_directory_path()/("solis-cache-"+std::to_string(getpid()));
    fs::create_directories(dir);
    auto p=titleCachePath(dir.string(),1,0x0004000000000001ULL);
    assert(p!=titleCachePath(dir.string(),0,0x0004000000000001ULL));
    std::vector<std::uint16_t> icon(4096,0xABCD),got;
    std::string name;
    assert(!loadTitleMetadata(p,name,got));
    assert(saveTitleMetadata(p,"A title",icon));
    assert(loadTitleMetadata(p,name,got)&&name=="A title"&&got==icon);
    assert(saveTitleMetadata(p,"Name only",{}));
    assert(loadTitleMetadata(p,name,got)&&name=="Name only"&&got.empty());
    // Tamper with name bytes; even a name-only record has a checksum.
    {std::fstream f(p,std::ios::in|std::ios::out|std::ios::binary);f.seekp(16);f.put('Z');}
    assert(!loadTitleMetadata(p,name,got));
    assert(!saveTitleMetadata(p,std::string(101,'x'),icon));
    assert(!saveTitleMetadata(p,"Name",{1,2,3}));
    assert(saveTitleMetadata(p,"Title 2",icon));
    fs::resize_file(p,20);assert(!loadTitleMetadata(p,name,got));
    fs::remove_all(dir);
    std::cout<<"PASS: native title cache roundtrip, checksum (including name-only), different media IDs, corruption and length limits\n";
}

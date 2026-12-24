#include "catalog_scan.hpp"
#include "file_tools.hpp"
#include "media_format.hpp"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <cstring>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace ultra;
static void writeFile(const fs::path& path,const std::string& bytes){
    fs::create_directories(path.parent_path());std::ofstream f(path,std::ios::binary);f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));assert(f.good());
}
static std::string smdh(const char* name){
    std::string b(SmdhBytes,'\0');b.replace(0,4,"SMDH");
    for(std::size_t i=0;i<std::strlen(name);++i)b[8+0x200+2*i]=name[i];
    return b;
}
int main(){
    auto tmp=fs::temp_directory_path()/("solis-catalog-"+std::to_string(getpid()));
    fs::remove_all(tmp);fs::create_directories(tmp);auto old=fs::current_path();fs::current_path(tmp);
    std::string exe(60,'\0');exe.replace(0,4,"3DSX");exe[4]=32;exe[6]=8;exe[16]=4;
    writeFile("sdmc:/3ds/Standalone.3dsx",exe);
    writeFile("sdmc:/3ds/Standalone.smdh",smdh("Standalone Title"));
    writeFile("sdmc:/3ds/Folder App/boot.3dsx",exe);
    writeFile("sdmc:/3ds/Named/Named.3dsx",exe);
    writeFile("sdmc:/3ds/Named/icon.smdh",smdh("Named Icon"));
    writeFile("sdmc:/3ds/one/two/three/four/Deep.3DSX",exe);
    writeFile("sdmc:/3ds/one/two/three/four/five/TooDeep.3dsx",exe);
    writeFile("sdmc:/3ds/.hidden/Hidden.3dsx",exe);
    writeFile("sdmc:/3ds/ignore.txt","ignore");
    fs::create_directory_symlink(tmp/"sdmc:/3ds", "sdmc:/3ds/loop");
    DirectoryScanJob job;job.start("sdmc:/3ds",{".3dsx"},4);
    assert(job.active());unsigned pumps=0;
    while(job.active()){auto visited=job.visited();job.pump(2);assert(job.visited()-visited<=2);assert(++pumps<1000);}
    auto raw=job.take();assert(raw.available&&!raw.capped&&raw.entries.size()==4&&pumps>1);
    job.start("sdmc:/3ds",{".3dsx"},4);job.pump(1);job.cancel();assert(!job.active());
    job.start("sdmc:/missing",{".3dsx"},4);assert(!job.active()&&!job.take().available);
    HomebrewScanJob apps;apps.start("sdmc:/3ds");unsigned stages=0;
    while(apps.active()){apps.pump();assert(++stages<1000);}
    auto result=apps.take();assert(result.entries.size()==4);
    auto find=[&](const std::string& name){return std::find_if(result.entries.begin(),result.entries.end(),[&](const Entry& e){return e.name==name;});};
    assert(find("Standalone Title")!=result.entries.end()&&find("Standalone Title")->icon.size()==4096);
    assert(find("Folder App")!=result.entries.end());
    assert(find("Named Icon")!=result.entries.end()&&find("Named Icon")->icon.size()==4096);
    assert(find("Deep")!=result.entries.end());
    assert(isHomebrewBundle("sdmc:/3ds/Folder App/boot.3dsx","sdmc:/3ds"));
    assert(isHomebrewBundle("sdmc:/3ds/Named/Named.3dsx","sdmc:/3ds"));
    assert(!isHomebrewBundle("sdmc:/3ds/boot.3dsx","sdmc:/3ds"));
    assert(validHomebrew(find("Folder App")->path));
    std::vector<std::uint32_t> argv;assert(makeLaunchArgs(find("Folder App")->path,"",argv));
    assert(argv[0]==1&&std::string(reinterpret_cast<const char*>(argv.data()+1))==find("Folder App")->path);
    for(unsigned i=0;i<270;i++)writeFile("sdmc:/big/"+std::to_string(i)+".mp3","x");
    job.start("sdmc:/big",{".mp3"},0);while(job.active())job.pump(6);
    auto cap=job.take();assert(cap.capped&&cap.entries.size()==MAX_FILES);
    fs::current_path(old);fs::remove_all(tmp);
    std::cout<<"PASS: bounded incremental discovery, nested homebrew, bundle names, external metadata, cancellation, symlink refusal, caps and launch arguments\n";
}

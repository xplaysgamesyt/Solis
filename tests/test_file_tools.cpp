#include "file_tools.hpp"
#include "solis.hpp"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace ultra;
static void write(const fs::path& path,const std::string& data){
    std::ofstream out(path,std::ios::binary);out.write(data.data(),static_cast<std::streamsize>(data.size()));assert(out.good());
}
static std::string read(const fs::path& path){std::ifstream in(path,std::ios::binary);return {std::istreambuf_iterator<char>(in),{}};}
static void complete(CopyJob& j){
    unsigned pumps=0;while(j.active()){assert(++pumps<10000);j.pump();}
}
int main(){
    assert(!validLeaf("..")&&!validLeaf("../bad")&&!validLeaf("bad:name")&&!validLeaf("CON")&&!validLeaf("bad.")&&validLeaf("My Save.dat"));
    assert(pathWithin("sdmc:/solis/files","sdmc:/SOLIS/FILES/Folder/test.bin"));
    assert(!pathWithin("sdmc:/solis/files","sdmc:/solis/files-old/test.bin")&&!pathWithin("sdmc:/solis/files","sdmc:/solis/files/../other"));
    assert(retroPlatform("thing.GBC")=="Game Boy"&&retroPlatform("title.sfc")=="SNES"&&retroPlatform("bad.zip").empty());
    // Geometry: x and y centers must match for narrow/long strings and small pills.
    for(float width:{18.f,100.f,500.f})for(float height:{20.f,35.f}){
        auto t=fitTextInBox(12,40,58,34,width,height,0.66f);
        assert(t.scale>0&&std::abs(t.x+width*t.scale/2-41)<.001f&&std::abs(t.y+height*t.scale/2-57)<.001f);
        assert(t.x>=12&&t.y>=40&&t.x+width*t.scale<=70.001f&&t.y+height*t.scale<=74.001f);
    }
    auto base=fs::temp_directory_path()/("solis-rc1-"+std::to_string(getpid()));
    fs::remove_all(base);fs::create_directories(base/"src"/"nested");fs::create_directories(base/"dest");
    std::string payload;payload.resize(170000);for(std::size_t i=0;i<payload.size();++i)payload[i]=static_cast<char>((i*89)%251);
    write(base/"src"/"nested"/"save.dat",payload);write(base/"src"/"empty.bin","");
    FileNode node;std::string err;
    assert(localInfo((base/"src").string(),node)&&node.directory);
    CopyJob job;
    auto dest=(base/"dest"/"copy").string();
    assert(job.start(localCopySource(),node,dest,err));
    assert(!fs::exists(dest));
    complete(job);assert(job.state()==CopyJob::State::Complete&&job.files()==2&&job.bytes()==payload.size()&&job.verifiedBytes()==payload.size());
    assert(read(base/"dest"/"copy"/"nested"/"save.dat")==payload&&fs::file_size(base/"dest"/"copy"/"empty.bin")==0);
    assert(!job.start(localCopySource(),node,dest,err)); // final file cannot be overwritten
    assert(!job.start(localCopySource(),node,(base/"src"/"nested"/"self").string(),err)); // no recursive destination
    assert(localInfo((base/"src"/"nested"/"save.dat").string(),node));
    auto target=(base/"dest"/"cancel.bin").string();assert(job.start(localCopySource(),node,target,err));job.pump();job.pump();job.cancel();
    assert(job.state()==CopyJob::State::Cancelled&&!fs::exists(target)&&fs::exists(target+".solis-partial"));
    assert(read(base/"src"/"nested"/"save.dat")==payload);
    auto corrupt=(base/"dest"/"corrupt.bin").string();assert(job.start(localCopySource(),node,corrupt,err));job.pump();
    while(job.bytes()<payload.size())job.pump();
    job.pump(); // finish flushing file and open verification stream
    {std::fstream out(corrupt+".solis-partial",std::ios::binary|std::ios::in|std::ios::out);out.put('!');out.flush();}
    complete(job);assert(job.state()==CopyJob::State::Failed&&!fs::exists(corrupt)&&fs::exists(corrupt+".solis-partial"));
    // A competing file created before finalisation cannot be overwritten.
    auto occupied=(base/"dest"/"race.bin").string();assert(job.start(localCopySource(),node,occupied,err));job.pump();write(occupied,"existing");complete(job);
    assert(job.state()==CopyJob::State::Failed&&read(occupied)=="existing");
    // Restricted rename and folder operations.
    assert(makeFolder((base/"dest").string(),"New folder",err));
    assert(!makeFolder((base/"dest").string(),"New folder",err));
    assert(renameManaged((base/"dest").string(),(base/"dest"/"New folder").string(),"Renamed",err));
    assert(!renameManaged((base/"dest").string(),(base/"src"/"empty.bin").string(),"x",err));
#ifndef __3DS__
    fs::create_symlink(base/"src"/"nested"/"save.dat",base/"src"/"link");
    std::vector<FileNode> nodes;assert(!listLocal((base/"src").string(),nodes,err,true));
#endif
    // Structurally valid format fixture, NOT executable or distributable software.
    auto prior=fs::current_path();fs::current_path(base);fs::create_directories("sdmc:/3ds");fs::create_directories("sdmc:/solis");
    std::string hdr(60,'\0');hdr.replace(0,4,"3DSX");hdr[4]=32;hdr[6]=8;hdr[16]=4;
    write("sdmc:/3ds/emulator.3dsx",hdr);write("sdmc:/3ds/not-an-app.3dsx","garbage");
    assert(validHomebrew("sdmc:/3ds/emulator.3dsx")&&!validHomebrew("sdmc:/3ds/not-an-app.3dsx"));
    assert(writeRetroMapping("sdmc:/solis/retro.tsv","Game Boy","sdmc:/3ds/emulator.3dsx"));
    assert(writeRetroMapping("sdmc:/solis/retro.tsv","NES","sdmc:/3ds/emulator.3dsx"));
    assert(readRetroMapping("sdmc:/solis/retro.tsv","Game Boy")=="sdmc:/3ds/emulator.3dsx");
    assert(readRetroMapping("sdmc:/solis/retro.tsv","NES")=="sdmc:/3ds/emulator.3dsx");
    assert(!writeRetroMapping("sdmc:/solis/retro.tsv","fake","sdmc:/3ds/emulator.3dsx"));
    std::vector<std::uint32_t> args;
    assert(makeLaunchArgs("sdmc:/3ds/emulator.3dsx","sdmc:/roms/My own game.gb",args)&&args.size()==256&&args[0]==2);
    auto* p=reinterpret_cast<const char*>(args.data()+1);assert(std::string(p)=="sdmc:/3ds/emulator.3dsx");
    assert(std::string(p+std::string(p).size()+1)=="sdmc:/roms/My own game.gb");
    assert(!makeLaunchArgs("sdmc:/luma/not.3dsx","",args)&&!makeLaunchArgs("sdmc:/3ds/emulator.3dsx","sdmc:/roms/../bad.gb",args));
    fs::current_path(prior);fs::remove_all(base);
    std::cout<<"PASS: centering geometry, safe paths, multi-chunk file and tree copies, readback CRC, cancellation, collision and recursive refusal, managed folders, local app validation, ROM mapping and argv\n";
}

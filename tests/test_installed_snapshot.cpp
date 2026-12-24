#include "installed_snapshot.hpp"
#include "scan_mailbox.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <unistd.h>
namespace fs=std::filesystem;
using namespace ultra;
int main(){
    auto dir=fs::temp_directory_path()/("solis-snapshot-"+std::to_string(getpid()));
    fs::create_directories(dir);auto p=(dir/"installed.bin").string();
    auto a=makeInstalledEntry(0x0004000000000001ULL,1,"Example title");
    auto b=makeInstalledEntry(0x0004800400000002ULL,0,"Another title");
    a.icon.assign(4096,0x8421);
    std::vector<Entry> saved{a,b},read;
    assert(saveInstalledSnapshot(p,saved)&&loadInstalledSnapshot(p,read));
    assert(read.size()==2&&read[0].name==a.name&&read[0].icon==a.icon&&read[1].titleId==b.titleId);
    assert(!saveInstalledSnapshot(p,{a,a}));
    auto invalid=makeInstalledEntry(0x0004000E00000001ULL,1,"Update only");
    assert(!saveInstalledSnapshot(p,{invalid}));
    {std::fstream f(p,std::ios::in|std::ios::out|std::ios::binary);f.seekp(40);f.put('Z');}
    assert(!loadInstalledSnapshot(p,read));
    assert(saveInstalledSnapshot(p,{})); // normal empty library
    assert(loadInstalledSnapshot(p,read)&&read.empty());
    fs::remove_all(dir);
    ScanMailbox<std::vector<unsigned>,4> q;
    constexpr unsigned N=10000;
    std::thread producer([&]{
        for(unsigned i=0;i<N;i++){std::vector<unsigned> item{i};while(!q.push(item))std::this_thread::yield();}
    });
    for(unsigned i=0;i<N;i++){std::vector<unsigned> item;while(!q.pop(item))std::this_thread::yield();assert(item.size()==1&&item[0]==i);}
    producer.join();
    std::vector<unsigned> empty;assert(!q.pop(empty));
    std::cout<<"PASS: snapshot validation, duplicate/title-type refusal, checksum, empty library, bounded mailbox ordering\n";
}

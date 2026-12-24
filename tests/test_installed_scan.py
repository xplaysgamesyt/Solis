"""Compile the native scan state machine with fake AM services; checks control flow, not actual 3DS IPC."""
from pathlib import Path
import tempfile,subprocess,os,shlex
s=Path("source/main.cpp").read_text()
catalog=s[s.index("struct Catalog {"):s.index("std::map<std::string,std::string> aliases()")]
scanner=s[s.index("class InstalledScanJob {"):s.index("\nclass App {")]
prefix=r'''
#include "ultra_core.hpp"
#include "title_cache.hpp"
#include "installed_snapshot.hpp"
#include "launcher_identity.hpp"
#include "scan_mailbox.hpp"
#include <thread>
#include <chrono>
#include <atomic>
#include <dirent.h>
#include <new>
#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <map>
#include <cassert>
#include <cstdio>
#include <iostream>
using namespace ultra;
using u32=std::uint32_t;using u64=std::uint64_t;using Result=int;
enum FS_MediaType{MEDIATYPE_NAND=0,MEDIATYPE_SD=1};
#define R_FAILED(x) ((x)<0)
#define R_SUCCEEDED(x) ((x)>=0)
const char* TitleCacheDir="test-cache";
const char* SnapshotFile="test-snapshot.bin";
#include <filesystem>
bool ensureDirectory(const std::string& path){std::filesystem::create_directories(path);return true;}
struct MockThread {std::thread t;std::atomic<bool> done{false};};
using Thread=MockThread*;
Thread threadCreate(void(*run)(void*),void* state,std::size_t,int,int,bool){
    auto* t=new MockThread;t->t=std::thread([=]{run(state);t->done.store(true);});return t;
}
int threadJoin(Thread t,long long ns){
    auto end=std::chrono::steady_clock::now()+std::chrono::nanoseconds(ns);
    while(!t->done.load()){if(std::chrono::steady_clock::now()>=end)return -1;std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    if(t->t.joinable())t->t.join();
    return 0;
}
void threadFree(Thread t){delete t;}
void threadDetach(Thread t){t->t.detach();} // only exercised if a mock fails to terminate
void svcSleepThread(long long ns){std::this_thread::sleep_for(std::chrono::nanoseconds(ns));}
bool slowMetadata=false;std::atomic<bool> metadataStarted{false};
bool port=true,openOk=true,opened=false;unsigned exitCalls=0,metadataCalls=0,queryCalls=0;
bool serviceAvailable(const char* x){return port&&std::string(x)=="am:u";}
void srvSetBlockingPolicy(bool b){assert(!b);}
Result amInit(){if(!openOk)return -1;assert(!opened);opened=true;return 0;}
void amExit(){assert(opened);opened=false;++exitCalls;}
Result AM_GetTitleCount(FS_MediaType media,u32* count){assert(opened);++queryCalls;*count=media==MEDIATYPE_SD?4:1;return 0;}
Result AM_GetTitleList(u32* received,FS_MediaType media,u32 count,u64* ids){
    assert(opened);++queryCalls;
    if(media==MEDIATYPE_SD){assert(count==4);ids[3]=SolisTitleId;ids[0]=0x0004000000000001ULL;ids[1]=0x0004000E00000001ULL;ids[2]=0x0004000000000002ULL;}
    else{assert(count==1);ids[0]=0x0004800400000001ULL;}
    *received=count;return 0;
}
bool readInstalledMetadata(FS_MediaType,u64 id,std::string& name,std::vector<std::uint16_t>& icon){assert(opened);++metadataCalls;if(slowMetadata){metadataStarted.store(true);std::this_thread::sleep_for(std::chrono::milliseconds(175));}name="Game "+std::to_string(id&0xffffffff);icon.assign(4096,1);return true;}
Result AM_GetTitleProductCode(FS_MediaType,u64,char* product){product[0]='X';product[1]=0;return 0;}
namespace ultra {
void sortEntries(std::vector<Entry>& e){std::sort(e.begin(),e.end(),[](auto& a,auto& b){return a.name<b.name;});}
std::string uiText(const std::string& s,std::size_t n){return s.substr(0,n);}
}
std::map<std::string,std::string> aliases(){return {};}
'''
test=r'''
int main(){
    InstalledScanJob job;port=false;job.start();assert(!job.pump());auto unavailable=job.take();assert(unavailable.partial&&!unavailable.am);
    port=true;openOk=false;job.start();assert(!job.pump());assert(job.take().partial);openOk=true;
    job.start();unsigned steps=0;bool idsBeforeMetadata=false;
    while(job.active()){auto meta=metadataCalls,query=queryCalls;job.pump();bool ids=false;auto updates=job.takeUpdates(ids);if(ids&&!updates.empty()&&metadataCalls==0)idsBeforeMetadata=true;assert(metadataCalls-meta<=1&&queryCalls-query<=1);assert(++steps<100);}
    assert(idsBeforeMetadata);
    auto result=job.take();assert(result.am&&!result.partial&&result.installed.size()==3&&!opened&&exitCalls==1&&metadataCalls==2);
    job.start();while(job.active())job.pump();assert(job.cacheHits()==2&&metadataCalls==2);
    assert(job.take().installed.size()==3);
    job.start(true);while(job.active())job.pump();assert(job.cacheHits()==0&&metadataCalls==4);
    assert(job.take().installed.size()==3);
    job.start();assert(job.pump()&&opened);job.cancel();assert(!job.active()&&!opened&&exitCalls==4);
    // Full worker: ID packet arrives before simulated 175 ms metadata call.
    slowMetadata=true;InstalledWorker worker;assert(worker.begin(true));
    bool gotIds=false,gotFinish=false;InstalledPacket packet;
    auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    while(std::chrono::steady_clock::now()<deadline&&!gotFinish){
        if(worker.pop(packet)){if(packet.kind==InstalledPacket::Ids)gotIds=true;if(packet.kind==InstalledPacket::Finished)gotFinish=true;}
        else std::this_thread::sleep_for(std::chrono::milliseconds(1));
        if(metadataStarted.load()&&gotIds){
            auto begin=std::chrono::steady_clock::now();InstalledPacket tmp;bool popped=worker.pop(tmp);
            assert(std::chrono::steady_clock::now()-begin<std::chrono::milliseconds(100));
            if(popped&&tmp.kind==InstalledPacket::Finished)gotFinish=true;
        }
    }
    assert(gotIds&&gotFinish);
    while(!worker.finished())std::this_thread::sleep_for(std::chrono::milliseconds(1));
    while(!worker.reap())std::this_thread::sleep_for(std::chrono::milliseconds(1));
    slowMetadata=false;std::vector<Entry> snap;assert(loadInstalledSnapshot(SnapshotFile,snap)&&snap.size()==3);
    std::cout<<"PASS: AM partial/failed access, IDs before metadata, cache reuse/refresh and asynchronous worker with simulated slow IPC\n";
}
'''
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/"test.cpp";path.write_text(prefix+catalog+scanner+test)
    cmd=shlex.split(os.environ.get("CXX","c++"))+["-std=c++17","-Wall","-Wextra","-Iinclude",str(path),"source/title_cache.cpp","source/installed_snapshot.cpp","-pthread","-lz","-o",str(Path(tmp)/"test")]
    subprocess.run(cmd,check=True)
    subprocess.run([str(Path(tmp)/"test")],cwd=tmp,check=True)

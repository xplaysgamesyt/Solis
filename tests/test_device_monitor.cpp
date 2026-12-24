#include "device_monitor.hpp"
#include "boot.hpp"
#include <atomic>
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>
#include <cstring>
struct MockThread {std::thread t;std::atomic<bool> done{false};};
std::atomic<int> slider{0},model{5},reads{0},queries{0};
std::atomic<bool> blocked{false};
Thread threadCreate(void(*entry)(void*),void* data,std::size_t,int,int,bool){
    auto* out=new MockThread;
    out->t=std::thread([=]{entry(data);out->done.store(true);});
    return out;
}
Result threadJoin(Thread t,s64 timeout){
    auto end=std::chrono::steady_clock::now()+std::chrono::nanoseconds(timeout);
    while(!t->done.load()&&std::chrono::steady_clock::now()<end)std::this_thread::sleep_for(std::chrono::milliseconds(1));
    if(!t->done.load())return -1;
    t->t.join();return 0;
}
void threadFree(Thread t){delete t;}
void threadDetach(Thread t){
    // Mock thread lifetime is retained until its worker returns.
    std::thread([t]{t->t.join();delete t;}).detach();
}
void svcSleepThread(s64 ns){std::this_thread::sleep_for(std::chrono::nanoseconds(ns));}
void srvSetBlockingPolicy(bool){}
Result cfguInit(){return 0;}
void cfguExit(){}
Result CFGU_GetSystemModel(u8* v){queries.fetch_add(1);*v=static_cast<u8>(model.load());return 0;}
Result HIDUSER_GetSoundVolume(u8* v){
    reads.fetch_add(1);
    while(blocked.load())std::this_thread::sleep_for(std::chrono::milliseconds(5));
    int value=slider.load();if(value<0)return -1;
    *v=static_cast<u8>(value);return 0;
}
namespace ultra {bool serviceAvailable(const char* name){return std::strcmp(name,"cfg:u")==0;}}
template<typename F> bool waitFor(F f,int timeout=1500){
    auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(timeout);
    while(std::chrono::steady_clock::now()<end){if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(10));}
    return f();
}
int main(){
    using ultra::DeviceMonitor;
    {
        DeviceMonitor d;
        assert(d.revision()==0&&d.rawVolume()==-1);
        assert(d.start());d.requestModel();
        assert(waitFor([&]{return d.model()==5;}));
        assert(queries==1&&reads==0);
        d.setVolumeActive(true);assert(waitFor([&]{return d.revision()>0&&d.rawVolume()==0;}));
        slider=63;assert(waitFor([&]{return d.rawVolume()==63;}));
        slider=255;assert(waitFor([&]{return d.rawVolume()==-1;}));
        d.setVolumeActive(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        auto n=reads.load();std::this_thread::sleep_for(std::chrono::milliseconds(350));assert(reads==n);
        d.requestModel();assert(queries==1);assert(d.shutdown());
    }
    {
        DeviceMonitor d;assert(d.start());blocked=true;slider=32;
        auto n=reads.load();d.setVolumeActive(true);
        assert(waitFor([&]{return reads.load()>n;}));
        auto start=std::chrono::steady_clock::now();assert(!d.shutdown());
        assert(std::chrono::steady_clock::now()-start<std::chrono::seconds(1));
        blocked=false;
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
    }
    std::cout<<"PASS: mock read-only queries, live reading, unavailable/hidden behavior, bounded stalled-worker exit\n";
}

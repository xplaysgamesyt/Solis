#include "device_monitor.hpp"
#include "boot.hpp"
#include <atomic>
#include <new>
namespace ultra {
struct DeviceMonitor::State {
    std::atomic<bool> stop{false},volumeActive{false},modelRequested{false};
    std::atomic<unsigned> revision{0};
    std::atomic<int> raw{-1},model{-2};
    // Owner and worker each hold a reference. A stalled request can be
    // detached without freeing state that the worker might still access.
    std::atomic<unsigned> refs{2};
    void release(){if(refs.fetch_sub(1,std::memory_order_acq_rel)==1)delete this;}
};
namespace {constexpr s64 Ms=1000000LL;}
void DeviceMonitor::worker(void* data){
    auto* s=static_cast<State*>(data);
    unsigned backoff=0;
    while(!s->stop.load(std::memory_order_acquire)){
        if(s->modelRequested.exchange(false,std::memory_order_acq_rel)){
            if(s->model.load(std::memory_order_acquire)==-2){
                int model=-1;
                // Only query the ordinary user configuration service; no
                // firmware, protected data or model-specific writes.
                srvSetBlockingPolicy(false);
                if(serviceAvailable("cfg:u")&&R_SUCCEEDED(cfguInit())){
                    u8 value=255;
                    if(R_SUCCEEDED(CFGU_GetSystemModel(&value))&&value<=5)model=value;
                    cfguExit();
                }
                s->model.store(model,std::memory_order_release);
            }
        }
        if(s->stop.load(std::memory_order_acquire))break;
        if(!s->volumeActive.load(std::memory_order_acquire)){backoff=0;}
        else if(backoff){--backoff;}
        else {
            // HID is already initialized by normal libctru application startup.
            // Failure only affects the display: native audio keeps its normal gain.
            u8 value=255;
            int raw=R_SUCCEEDED(HIDUSER_GetSoundVolume(&value))&&value<=63?value:-1;
            if(s->volumeActive.load(std::memory_order_acquire)&&!s->stop.load(std::memory_order_acquire)){
                s->raw.store(raw,std::memory_order_relaxed);
                s->revision.fetch_add(1,std::memory_order_release);
            }
            if(raw<0)backoff=7; // back off to two seconds on denied/unavailable reads
        }
        svcSleepThread(250*Ms);
    }
    s->release();
}
bool DeviceMonitor::start(){
    if(thread_)return true;
    if(attempted_)return false;
    attempted_=true;
    state_=new(std::nothrow) State;
    if(!state_)return false;
    thread_=threadCreate(worker,state_,16*1024,0x33,-2,false);
    if(!thread_){delete state_;state_=nullptr;return false;}
    return true;
}
void DeviceMonitor::setVolumeActive(bool active){if(state_)state_->volumeActive.store(active,std::memory_order_release);}
void DeviceMonitor::requestModel(){if(state_&&state_->model.load(std::memory_order_acquire)==-2)state_->modelRequested.store(true,std::memory_order_release);}
unsigned DeviceMonitor::revision()const{return state_?state_->revision.load(std::memory_order_acquire):0;}
int DeviceMonitor::rawVolume()const{return state_?state_->raw.load(std::memory_order_acquire):-1;}
int DeviceMonitor::model()const{return state_?state_->model.load(std::memory_order_acquire):-1;}
bool DeviceMonitor::shutdown(){
    if(!thread_)return true;
    state_->volumeActive.store(false,std::memory_order_release);
    state_->stop.store(true,std::memory_order_release);
    bool stopped=R_SUCCEEDED(threadJoin(thread_,350*Ms));
    if(stopped)threadFree(thread_);else threadDetach(thread_);
    state_->release();state_=nullptr;thread_=nullptr;return stopped;
}
}

#include "camera_session.hpp"
#include "camera_photo.hpp"
#include "boot.hpp"
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <thread>
struct MockThread {std::thread t;std::atomic<bool> done{false};};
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
void threadDetach(Thread t){std::thread([t]{t->t.join();delete t;}).detach();}
void srvSetBlockingPolicy(bool){}
void svcSleepThread(s64){std::this_thread::sleep_for(std::chrono::milliseconds(1));}
namespace {
std::atomic<int> injected{2},opens{0},starts{0},clears{0},stops{0},frames{0},swaps{0},shots{0},allocs{0};
std::atomic<bool> alwaysFail{false},rejectVga{false};
std::atomic<unsigned> shotWidth{0};
void* dma=nullptr;void* lastDMA=nullptr;u32 bytes=0;
bool active=false;
}
Result camInit(){++opens;return 0;}
void camExit(){dma=nullptr;lastDMA=nullptr;active=false;}
Result CAMU_SetSize(u32,u32 size,u32){return rejectVga&&size==SIZE_VGA?-1:0;}
Result CAMU_SetOutputFormat(u32,u32,u32){return 0;}
Result CAMU_SetFrameRate(u32,u32){return 0;}
Result CAMU_SetAutoExposure(u32,bool){return 0;}
Result CAMU_SetAutoWhiteBalance(u32,bool){return 0;}
Result CAMU_SetNoiseFilter(u32,bool){return 0;}
Result CAMU_Activate(u32){return 0;}
Result CAMU_SetTrimming(u32,bool){return 0;}
Result CAMU_GetMaxBytes(u32* b,s16,s16){*b=256;return 0;}
Result CAMU_SetTransferBytes(u32,u32,s16,s16){return 0;}
Result CAMU_GetBufferErrorInterruptEvent(Handle* h,u32){*h=2;return 0;}
Result CAMU_ClearBuffer(u32){dma=nullptr;return 0;}
Result CAMU_SetReceiving(Handle* h,void* p,u32,u32 size,s16){
    // Cannot arm over an active transfer. Alternate buffers while running.
    assert(!dma);
    if(active&&lastDMA){assert(lastDMA!=p);++swaps;}
    dma=p;lastDMA=p;bytes=size;*h=1;return 0;
}
Result CAMU_StartCapture(u32){assert(dma);active=true;++starts;return 0;}
Result CAMU_StopCapture(u32){active=false;dma=nullptr;++stops;return 0;}
Result CAMU_IsBusy(bool* b,u32){*b=active;return 0;}
Result CAMU_PlayShutterSound(u32){assert(!active);return 0;}
Result svcCloseHandle(Handle){return 0;}
Result svcClearEvent(Handle h){assert(h==2);++clears;return 0;}
Result svcWaitSynchronizationN(s32* n,const Handle* h,s32 count,bool all,s64){
    assert(count==2&&!all&&h[0]==1&&h[1]==2&&active&&dma);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
    if(alwaysFail.load()||injected.fetch_sub(1)>0){*n=1;return 0;}
    std::memset(dma,0x55,bytes);dma=nullptr;*n=0;++frames;return 0;
}
Result GSPGPU_FlushDataCache(const void*,u32){return 0;}
Result GSPGPU_InvalidateDataCache(const void*,u32){return 0;}
void* linearAlloc(std::size_t n){++allocs;return std::malloc(n);}
void linearFree(void* p){assert(!active);--allocs;std::free(p);}
namespace ultra {
bool serviceAvailable(const char*){return true;}
bool saveCameraJpeg(const std::string&,const std::uint16_t* p,std::size_t n,unsigned w,unsigned h,std::string& path,std::string&){
    assert(!active&&n==std::size_t(w)*h&&((w==320&&h==240)||(w==640&&h==480))&&p[0]==0x5555);
    ++shots;shotWidth=w;path="mock.jpg";return true;
}
}
int main(){
    using namespace std::chrono;
    ultra::CameraSession camera;
    assert(camera.begin(false,false));
    bool recovered=false,ready=false,saved=false,requested=false;
    auto deadline=steady_clock::now()+seconds(3);
    while(steady_clock::now()<deadline&&!saved){
        ultra::CameraNotice notice;
        while(camera.popNotice(notice)){
            if(notice.kind==ultra::CameraNotice::Recovering)recovered=true;
            if(notice.kind==ultra::CameraNotice::Ready){assert(notice.width==320&&notice.height==240);ready=true;}
            if(notice.kind==ultra::CameraNotice::Saved)saved=true;
            assert(notice.kind!=ultra::CameraNotice::Failed);
        }
        ultra::CameraFrame frame;
        if(camera.popFrame(frame)&&!requested){assert(frame.width==320&&frame.texture.size()==ultra::CameraTexPixels);requested=camera.requestPhoto();}
        std::this_thread::sleep_for(milliseconds(1));
    }
    assert(recovered&&ready&&requested&&saved&&shots==1&&starts>=3&&clears>=3);
    for(int i=0;i<100&&swaps==0;++i)std::this_thread::sleep_for(milliseconds(1));
    assert(swaps>0);
    assert(camera.shutdown());assert(allocs==0);
    assert(camera.begin(false));
    deadline=steady_clock::now()+seconds(3);requested=false;saved=false;
    while(steady_clock::now()<deadline&&!saved){
        ultra::CameraFrame frame;if(camera.popFrame(frame)&&!requested){assert(frame.width==640&&frame.height==480);requested=camera.requestPhoto();}
        ultra::CameraNotice n;while(camera.popNotice(n))if(n.kind==ultra::CameraNotice::Saved)saved=true;
        std::this_thread::sleep_for(milliseconds(1));
    }
    assert(saved&&shots==2&&shotWidth==640);assert(camera.shutdown());
    rejectVga=true;assert(camera.begin(false));deadline=steady_clock::now()+seconds(3);ready=false;
    while(steady_clock::now()<deadline&&!ready){ultra::CameraFrame frame;if(camera.popFrame(frame)){assert(frame.width==320&&frame.height==240);ready=true;}std::this_thread::sleep_for(milliseconds(1));}
    assert(ready);assert(camera.shutdown());rejectVga=false;
    // Persistent interruption is bounded, including full service reopen and
    // alternate resolution; an explicit retry can open a fresh session.
    alwaysFail=true;int before=opens.load();assert(camera.begin(true));
    deadline=steady_clock::now()+seconds(3);
    bool terminal=false;
    while(steady_clock::now()<deadline&&!camera.finished()){
        ultra::CameraNotice notice;while(camera.popNotice(notice))if(notice.kind==ultra::CameraNotice::Failed)terminal=true;
        std::this_thread::sleep_for(milliseconds(1));
    }
    ultra::CameraNotice notice;while(camera.popNotice(notice))if(notice.kind==ultra::CameraNotice::Failed)terminal=true;
    assert(camera.finished()&&terminal&&opens-before==4&&allocs==0);
    assert(camera.shutdown());alwaysFail=false;assert(camera.begin(true));
    assert(camera.shutdown());
    std::cout<<"PASS: camera interrupt recovery, alternate DMA buffers, explicit JPEG shutter, bounded persistent failures and restart\n";
}

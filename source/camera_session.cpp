#include "camera_session.hpp"
#include "camera_photo.hpp"
#include "scan_mailbox.hpp"
#include "boot.hpp"
#include <atomic>
#include <new>
#include <cstdio>
#include <array>
namespace ultra {
struct CameraSession::State {
    std::atomic<bool> stop{false},done{false},shot{false};
    bool front=false,preferVga=true;
    ScanMailbox<CameraFrame,3> frames;
    ScanMailbox<CameraNotice,8> notices;
};
namespace {
constexpr s64 Millisecond=1000000LL;
constexpr unsigned WaitSlices=40;
constexpr unsigned RetryLimit=3;
std::string code(const char* stage,Result r){
    char text[100];std::snprintf(text,sizeof text,"%s (0x%08lX)",stage,static_cast<unsigned long>(static_cast<u32>(r)));return text;
}
// All CAM calls are confined to this worker. The receive buffer remains
// allocated until the service has stopped/deactivated and camExit returned.
struct NativeCamera {
    bool initialized=false,activated=false,started=false;
    Handle receive=0,errorEvent=0;
    std::array<u16*,2> buffers{};
    unsigned target=0;
    bool quiescent=true;
    unsigned width=0,height=0;
    u32 transfer=0;
    const u32 port=PORT_CAM1;
    std::string error;
    bool check(Result r,const char* stage){if(R_SUCCEEDED(r))return true;error=code(stage,r);return false;}
    void closeReceive(){if(receive){svcCloseHandle(receive);receive=0;}}
    bool stopCapture(){
        bool stopped=true;
        if(started){stopped=check(CAMU_StopCapture(port),"Camera stop");started=false;}
        // Do not rearm on a transfer which may still be using our buffers.
        if(activated){
            bool idle=false;
            for(unsigned n=0;n<40;++n){
                bool busy=true;
                if(R_FAILED(CAMU_IsBusy(&busy,port)))break;
                if(!busy){idle=true;break;}
                svcSleepThread(5*Millisecond);
            }
            stopped=stopped&&idle;
            if(stopped)stopped=check(CAMU_ClearBuffer(port),"Camera clear after stop");
        }
        closeReceive();
        if(errorEvent){svcCloseHandle(errorEvent);errorEvent=0;}
        quiescent=stopped;
        if(!stopped&&error.empty())error="Camera did not stop in time.";
        return stopped;
    }
    void close(){
        if(initialized){
            stopCapture();
            if(activated){CAMU_Activate(SELECT_NONE);activated=false;}
            camExit();initialized=false;
        }
        // Never free DMA backing memory before releasing the camera service.
        for(auto& buffer:buffers){if(buffer){linearFree(buffer);buffer=nullptr;}}
        quiescent=true;
    }
    ~NativeCamera(){close();}
    bool open(bool front,bool vga,const std::atomic<bool>& cancel){
        close();width=vga?640:320;height=vga?480:240;
        if(cancel.load(std::memory_order_acquire))return false;
        if(!check(camInit(),"Camera service unavailable"))return false;
        initialized=true;
        const u32 select=front?SELECT_IN1:SELECT_OUT1;
        if(cancel.load(std::memory_order_acquire))return false;
        if(!check(CAMU_SetSize(select,vga?SIZE_VGA:SIZE_QVGA,CONTEXT_A),"Camera size")||
           !check(CAMU_SetOutputFormat(select,OUTPUT_RGB_565,CONTEXT_A),"Camera format")||
           !check(CAMU_SetFrameRate(select,FRAME_RATE_15_TO_5),"Camera frame rate"))return false;
        // Automatic white balance/exposure and noise filtering are optional:
        // firmware denial of a cosmetic adjustment need not prevent capture.
        CAMU_SetAutoExposure(select,true);CAMU_SetAutoWhiteBalance(select,true);CAMU_SetNoiseFilter(select,true);
        if(cancel.load(std::memory_order_acquire))return false;
        if(!check(CAMU_Activate(select),"Camera activate"))return false;
        activated=true;
        if(!check(CAMU_SetTrimming(port,false),"Camera cropping")||
           !check(CAMU_GetMaxBytes(&transfer,static_cast<s16>(width),static_cast<s16>(height)),"Camera transfer size")||
           !transfer||transfer>32767||
           !check(CAMU_SetTransferBytes(port,transfer,static_cast<s16>(width),static_cast<s16>(height)),"Camera transfer")){if(error.empty())error="Invalid camera transfer size.";return false;}
        for(auto& buffer:buffers){
            buffer=static_cast<u16*>(linearAlloc(width*height*2u));
            if(!buffer){error="Not enough camera memory.";return false;}
        }
        return true;
    }
    bool receiveInto(unsigned index){
        if(!buffers[index]||receive)return false;
        target=index;
        // Flush/invalidate CPU cache around DMA. Never read or process the
        // buffer currently owned by the camera.
        GSPGPU_FlushDataCache(buffers[index],width*height*2u);
        if(!check(CAMU_SetReceiving(&receive,buffers[index],port,width*height*2u,static_cast<s16>(transfer)),"Camera receive")||!receive){
            if(error.empty())error="Camera receive event missing.";
            return false;
        }
        quiescent=false;return true;
    }
    bool arm(){
        if(!quiescent)return false;
        error.clear();
        if(!check(CAMU_ClearBuffer(port),"Camera clear"))return false;
        if(!check(CAMU_GetBufferErrorInterruptEvent(&errorEvent,port),"Camera error event")||!errorEvent){
            if(error.empty())error="Camera error event missing.";
            return false;
        }
        // A prior interrupted frame may leave the service event signaled.
        // Consume/clear only after the previous capture is stopped.
        svcClearEvent(errorEvent);
        if(!receiveInto(0))return false;
        if(!check(CAMU_StartCapture(port),"Camera start"))return false;
        started=true;return true;
    }
    bool frame(const std::atomic<bool>& cancel,unsigned& completed){
        for(unsigned n=0;n<WaitSlices;++n){
            if(cancel.load(std::memory_order_acquire))return false;
            if(!receive||!errorEvent){error="Camera receive event unavailable.";return false;}
            // Wait on receive AND buffer error together, prioritizing the
            // completed receive if both are signaled. Finite wait for B/sleep.
            Handle events[2]={receive,errorEvent};
            s32 index=-1;
            if(R_FAILED(svcWaitSynchronizationN(&index,events,2,false,50*Millisecond)))continue;
            if(index==0){
                completed=target;closeReceive();
                GSPGPU_InvalidateDataCache(buffers[completed],width*height*2u);
                return true;
            }
            if(index==1){error="Camera buffer interrupted.";return false;}
        }
        error="Camera timed out.";return false;
    }

};
}
void CameraSession::worker(void* data){
    auto& s=*static_cast<State*>(data);
    auto cancelled=[&]{return s.stop.load(std::memory_order_acquire);};
    auto notice=[&](CameraNotice::Kind kind,const std::string& text,const std::string& path={},unsigned w=0,unsigned h=0){
        CameraNotice packet;packet.kind=kind;packet.text=text;packet.path=path;packet.width=w;packet.height=h;
        s.notices.push(packet);
    };
    NativeCamera camera;
    // Do not request undocumented services or bypass a permission failure.
    srvSetBlockingPolicy(false);
    if(!serviceAvailable("cam:u")&&!serviceAvailable("cam:s")&&!serviceAvailable("cam:c")){
        notice(CameraNotice::Failed,"Camera service unavailable in this launcher.");
        s.done.store(true,std::memory_order_release);return;
    }
    // Prefer full-resolution 640x480 when requested. Fall back to the
    // other resolution after bounded recovery. QVGA is the fast mode.
    bool ready=false;
    for(unsigned quality=0;quality<2&&!cancelled();++quality){
        for(unsigned reopen=0;reopen<2&&!cancelled();++reopen){
            camera.error.clear();
            if(!camera.open(s.front,s.preferVga?(quality==0):(quality==1),s.stop)||cancelled()||!camera.arm()){
                camera.close();continue;
            }
            bool reported=false;
            unsigned failures=0,goodFrames=0;
            while(!cancelled()){
                unsigned completed=0;
                bool received=camera.frame(s.stop,completed);
                if(cancelled())break;
                if(received){
                    if(!reported){notice(CameraNotice::Ready,"Camera ready",{},camera.width,camera.height);reported=true;ready=true;}
                    if(++goodFrames>=5){goodFrames=5;failures=0;}
                    const bool capture=s.shot.exchange(false,std::memory_order_acq_rel);
                    // Give DMA its other buffer before CPU swizzling/preview.
                    // On an explicit shutter, stop before JPEG encoding instead.
                    bool armed=capture?camera.stopCapture():camera.receiveInto(completed^1u);
                    CameraFrame packet;
                    packet.width=camera.width;packet.height=camera.height;
                    if(s.frames.canPush()&&cameraPreview(camera.buffers[completed],std::size_t(camera.width)*camera.height,camera.width,camera.height,packet.texture))
                        s.frames.push(packet);
                    if(capture&&!cancelled()){
                        if(armed){
                            CAMU_PlayShutterSound(SHUTTER_SOUND_TYPE_NORMAL);
                            std::string path,error;
                            if(saveCameraJpeg(CameraPhotoDir,camera.buffers[completed],std::size_t(camera.width)*camera.height,camera.width,camera.height,path,error))
                                notice(CameraNotice::Saved,"Photo saved",path,camera.width,camera.height);
                            else notice(CameraNotice::SaveFailed,error);
                            if(cancelled())break;
                            armed=camera.arm();
                        }else notice(CameraNotice::SaveFailed,"Capture interrupted. Try again.");
                    }
                    if(armed)continue;
                }
                // Failed receive or rearm: discard the incomplete frame,
                // stop/drain, obtain a fresh event, and arm a new transfer.
                if(cancelled())break;
                goodFrames=0;
                if(s.shot.exchange(false,std::memory_order_acq_rel))notice(CameraNotice::SaveFailed,"Capture interrupted. Try again.");
                notice(CameraNotice::Recovering,"Recovering camera...");
                reported=false;
                if(++failures>=RetryLimit||!camera.stopCapture())break;
                svcSleepThread(80*Millisecond);
                if(cancelled())break;
                if(!camera.arm())break;
            }
            camera.close();
            if(cancelled())break;
            // Reopen the entire camera service once at this resolution
            // before trying the alternate resolution. Never loop forever.
            svcSleepThread(100*Millisecond);
        }
    }
    if(!cancelled()){
        if(s.shot.exchange(false,std::memory_order_acq_rel))notice(CameraNotice::SaveFailed,"Capture interrupted. Try again.");
        notice(CameraNotice::Failed,(camera.error.empty()?(ready?"Camera stopped. A to retry.":"Camera could not start. A to retry."):camera.error+" A to retry."));
    }
    camera.close();
    s.done.store(true,std::memory_order_release);
}
bool CameraSession::begin(bool front,bool preferVga){
    if(thread_)return false;
    state_=new(std::nothrow) State;
    if(!state_)return false;
    state_->front=front;state_->preferVga=preferVga;
    thread_=threadCreate(worker,state_,64*1024,0x33,-2,false);
    if(!thread_){delete state_;state_=nullptr;return false;}
    return true;
}
bool CameraSession::finished()const{return state_&&state_->done.load(std::memory_order_acquire);}
bool CameraSession::requestPhoto(){
    if(!state_||finished()||state_->stop.load(std::memory_order_acquire))return false;
    bool expected=false;return state_->shot.compare_exchange_strong(expected,true,std::memory_order_acq_rel);
}
void CameraSession::requestStop(){if(state_){state_->stop.store(true,std::memory_order_release);state_->shot.store(false,std::memory_order_release);}}
bool CameraSession::popFrame(CameraFrame& out){return state_&&state_->frames.pop(out);}
bool CameraSession::popNotice(CameraNotice& out){return state_&&state_->notices.pop(out);}
bool CameraSession::reap(){
    if(!thread_||!finished()||R_FAILED(threadJoin(thread_,0)))return false;
    threadFree(thread_);thread_=nullptr;delete state_;state_=nullptr;return true;
}
bool CameraSession::shutdown(){
    if(!thread_)return true;
    requestStop();
    bool stopped=R_SUCCEEDED(threadJoin(thread_,600*Millisecond));
    if(stopped){threadFree(thread_);delete state_;}
    else threadDetach(thread_); // State is independent and survives until process exit.
    thread_=nullptr;state_=nullptr;return stopped;
}
}

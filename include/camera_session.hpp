#pragma once
#include "camera_pixels.hpp"
#include <3ds.h>
#include <string>
#include <vector>
namespace ultra {
struct CameraFrame {std::vector<std::uint16_t> texture;unsigned width=0,height=0;};
struct CameraNotice {
    enum Kind {Ready,Recovering,Saved,SaveFailed,Failed} kind=Failed;
    std::string text,path;
    unsigned width=0,height=0;
};
class CameraSession {
    struct State;
    State* state_=nullptr;
    Thread thread_=nullptr;
    static void worker(void* data);
public:
    CameraSession()=default;
    CameraSession(const CameraSession&)=delete;
    CameraSession& operator=(const CameraSession&)=delete;
    ~CameraSession(){shutdown();}
    bool begin(bool front,bool preferVga=true);
    bool busy()const{return thread_!=nullptr;}
    bool finished()const;
    bool requestPhoto();
    void requestStop();
    bool popFrame(CameraFrame& out);
    bool popNotice(CameraNotice& out);
    bool reap();
    bool shutdown();
};
}

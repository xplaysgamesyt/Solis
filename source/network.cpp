#include <3ds.h>
#include "network.hpp"
#include "boot.hpp"
#include <algorithm>
namespace ultra {
namespace {
bool open(NetworkReport& report,const std::atomic<bool>& stop){
    srvSetBlockingPolicy(false);
    if(stop.load())return false;
    if(!serviceAvailable("ac:u")||R_FAILED(acInit())){
        report.detail="Wi-Fi service unavailable. Use System Settings.";
        return false;
    }
    return true;
}
void sample(NetworkReport& report){
    u32 status=0;
    if(R_FAILED(ACU_GetStatus(&status))){
        report.state=NetworkState::Unknown;
        report.detail="Connection status unavailable.";
        return;
    }
    report.state=status==3?NetworkState::Connected:status==1?NetworkState::Disconnected:NetworkState::Unknown;
    if(report.state==NetworkState::Connected){
        char ssid[64]{};
        u32 length=0;
        if(R_SUCCEEDED(ACU_GetSSIDLength(&length))&&length<=32&&R_SUCCEEDED(ACU_GetSSID(ssid))){
            for(u32 i=0;i<length&&ssid[i];++i){
                unsigned char c=static_cast<unsigned char>(ssid[i]);
                report.ssid+=c>=32&&c<=126?static_cast<char>(c):'?';
            }
        }
        report.detail="Connected to a saved network.";
    }else report.detail=report.state==NetworkState::Disconnected?"Not connected to Wi-Fi.":"Connection status pending.";
}
}
void readNetwork(NetworkReport& report,const std::atomic<bool>& stop){
    if(!open(report,stop))return;
    if(!stop.load())sample(report);
    acExit();
}
void connectSavedNetwork(NetworkReport& report,const std::atomic<bool>& stop){
    if(!open(report,stop))return;
    if(stop.load()){acExit();return;}
    sample(report);
    if(report.state!=NetworkState::Connected&&!stop.load()){
        acuConfig config{};
        Handle event=0;
        if(R_FAILED(ACU_CreateDefaultConfig(&config))||R_FAILED(svcCreateEvent(&event,RESET_ONESHOT))){
            report.detail="Cannot prepare connection. Use Internet Settings.";
        }else{
            Result started=ACU_ConnectAsync(&config,event);
            bool signaled=false;
            if(R_SUCCEEDED(started)){
                // Bound the client wait; the firmware may finish its request later.
                for(unsigned attempt=0;attempt<120&&!stop.load();++attempt){
                    if(R_SUCCEEDED(svcWaitSynchronization(event,100*1000*1000LL))){signaled=true;break;}
                }
            }
            if(!stop.load()){
                report.ssid.clear();sample(report);
                if(report.state!=NetworkState::Connected)
                    report.detail=R_FAILED(started)?"Connection request denied. Use System Settings.":signaled?"Could not connect. Check saved Wi-Fi.":"Still waiting. Refresh or use Internet Settings.";
            }
            svcCloseHandle(event);
        }
    }
    acExit();
}
}

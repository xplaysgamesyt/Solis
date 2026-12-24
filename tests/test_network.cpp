#include <3ds.h>
#include "network.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace ultra;
namespace {bool allowed=true,signal=true,connectOK=true;u32 state=1;int waits=0,opens=0,closes=0,events=0;}
namespace ultra {bool serviceAvailable(const char* service){return allowed&&std::strcmp(service,"ac:u")==0;}}
void srvSetBlockingPolicy(bool b){assert(!b);}
Result acInit(){++opens;return 0;}
void acExit(){++closes;}
Result ACU_GetStatus(u32* s){*s=state;return 0;}
Result ACU_GetSSIDLength(u32* n){*n=8;return 0;}
Result ACU_GetSSID(char* out){std::memcpy(out,"Test\x01" "Net",8);return 0;}
Result ACU_CreateDefaultConfig(acuConfig*){return 0;}
Result ACU_ConnectAsync(const acuConfig*,Handle){return connectOK?0:-1;}
Result svcCreateEvent(Handle* h,u32){*h=1;++events;return 0;}
Result svcWaitSynchronization(Handle h,s64 timeout){assert(h==1&&timeout==100000000);++waits;if(signal){state=3;return 0;}return -1;}
Result svcCloseHandle(Handle h){assert(h==1);--events;return 0;}
int main(){
    std::atomic<bool> stop{false};
    NetworkReport report;
    readNetwork(report,stop);assert(report.state==NetworkState::Disconnected);
    report={};connectSavedNetwork(report,stop);assert(report.state==NetworkState::Connected&&report.ssid=="Test?Net"&&waits==1&&events==0);
    state=1;signal=false;waits=0;report={};connectSavedNetwork(report,stop);assert(waits==120&&report.state==NetworkState::Disconnected&&report.detail.find("Still waiting")!=std::string::npos);
    connectOK=false;waits=0;report={};connectSavedNetwork(report,stop);assert(waits==0&&report.detail.find("denied")!=std::string::npos);
    allowed=false;report={};readNetwork(report,stop);assert(report.state==NetworkState::Unknown&&opens==closes&&events==0);
    allowed=true;stop=true;report={};int old=opens;connectSavedNetwork(report,stop);assert(opens==old);
    std::cout<<"PASS: native Wi-Fi status, saved-network connection, timeout, denied service, cancellation, SSID sanitation\n";
}

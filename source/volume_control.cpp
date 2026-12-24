#include "volume_control.hpp"
#include <algorithm>
namespace ultra {
int sliderPercent(int raw){return raw>=0&&raw<=63?(raw*100+31)/63:-1;}
bool MediaVolume::setHardware(bool enabled){
    if(hardware_==enabled)return false;
    hardware_=enabled;percent_=-1;return true;
}
bool MediaVolume::setManual(int percent){
    int next=std::clamp(percent,0,100);
    if(manual_==next)return false;
    manual_=next;return true;
}
bool MediaVolume::observeRaw(int slider){
    int next=sliderPercent(slider);
    if(next==percent_)return false;
    percent_=next;return true;
}
const char* consoleModelName(int model){
    switch(model){
        case 0:return "Nintendo 3DS";
        case 1:return "Nintendo 3DS XL";
        case 2:return "New Nintendo 3DS";
        case 3:return "Nintendo 2DS";
        case 4:return "New Nintendo 3DS XL";
        case 5:return "New Nintendo 2DS XL";
        default:return "3DS family";
    }
}
}

#include "volume_control.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace ultra;
int main(){
    assert(sliderPercent(-1)==-1&&sliderPercent(64)==-1&&sliderPercent(255)==-1);
    assert(sliderPercent(0)==0&&sliderPercent(63)==100&&sliderPercent(32)==51);
    for(int i=1;i<=63;++i)assert(sliderPercent(i)>sliderPercent(i-1));
    MediaVolume v;
    assert(v.hardware()&&v.gain()==100&&v.displayPercent()==-1&&v.manual()==70);
    assert(v.observeRaw(0)&&v.displayPercent()==0&&v.gain()==100);
    assert(v.observeRaw(32)&&v.displayPercent()==51&&v.gain()==100);
    assert(!v.observeRaw(32));
    assert(v.observeRaw(63)&&v.displayPercent()==100&&v.gain()==100);
    assert(v.observeRaw(255)&&v.displayPercent()==-1&&v.gain()==100);
    v.setManual(38);assert(v.gain()==100);
    assert(v.setHardware(false)&&v.gain()==38&&v.displayPercent()==38);
    v.observeRaw(17);assert(v.gain()==38&&v.displayPercent()==38);
    v.setManual(-4);assert(v.gain()==0);v.setManual(150);assert(v.gain()==100);
    v.setManual(45);v.setHardware(true);assert(v.displayPercent()==-1&&v.gain()==100);
    v.setHardware(false);assert(v.gain()==45);
    const char* names[]={"Nintendo 3DS","Nintendo 3DS XL","New Nintendo 3DS","Nintendo 2DS","New Nintendo 3DS XL","New Nintendo 2DS XL"};
    for(int i=0;i<6;++i)assert(!std::strcmp(consoleModelName(i),names[i]));
    assert(!std::strcmp(consoleModelName(-1),"3DS family"));
    assert(!std::strcmp(consoleModelName(255),"3DS family"));
    std::cout<<"PASS: 64 slider positions, no double scaling, manual trim retained, six family model IDs\n";
}

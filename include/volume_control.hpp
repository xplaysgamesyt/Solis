#pragma once
namespace ultra {
// Hardware mode displays the position of the physical slider. It must not
// multiply that value into NDSP: the console already controls output volume.
// Manual mode applies an independent, saved software trim.
class MediaVolume {
    bool hardware_=true;
    int manual_=70,percent_=-1;
public:
    bool hardware()const{return hardware_;}
    int manual()const{return manual_;}
    int displayPercent()const{return hardware_?percent_:manual_;}
    int gain()const{return hardware_?100:manual_;}
    bool setHardware(bool enabled);
    bool setManual(int percent);
    bool observeRaw(int slider);
};
int sliderPercent(int raw); // 0..63 -> rounded 0..100; invalid -> -1
const char* consoleModelName(int model); // CFGU model IDs, unknown-safe
}

#include "solis.hpp"
#include "mp4_reader.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace ultra;
int main(){
    const auto box=coverPlacement(400,205,400,240);
    assert(box.x<0&&std::abs(box.y)<0.001f&&box.w>=400&&std::abs(box.h-240)<0.001f);
    assert(std::abs(box.w/box.h-400.f/205.f)<0.001f);
    assert(std::abs(box.x+box.w/2-200)<0.001f);
    auto vertical=coverPlacement(100,300,400,240);
    assert(vertical.y<0&&std::abs(vertical.w-400)<0.001f&&vertical.h>240);
    assert(coverPlacement(0,1,400,240).w==0);
    assert(homeThemeHit(238,3)&&homeThemeHit(311,28));
    assert(!homeThemeHit(237,3)&&!homeThemeHit(312,28)&&!homeThemeHit(239,29));
    for(int i=0;i<8;++i){
        int x=8+(i%4)*78,y=32+(i/4)*83;
        assert(homeTileHit(x,y)==i&&homeTileHit(x+69,y+73)==i);
        assert(homeTileHit(x+70,y)==-1&&homeTileHit(x,y+74)==-1);
    }
    assert(cameraHit(160,139)==CameraAction::Shutter);
    assert(cameraHit(122,101)==CameraAction::None);
    assert(cameraHit(274,18)==CameraAction::Back);
    assert(cameraHit(54,56)==CameraAction::Grid&&cameraHit(266,56)==CameraAction::Timer);
    assert(cameraHit(54,139)==CameraAction::Gallery&&cameraHit(266,139)==CameraAction::Flip);
    assert(cameraHit(160,204)==CameraAction::None);
    for(int i=0;i<6;++i){assert(settingsCategoryHit(7,29+i*28)==i);assert(settingsCategoryHit(312,56+i*28)==i);}
    assert(settingsCategoryHit(7,28)==-1&&settingsCategoryHit(313,180)==-1&&settingsCategoryHit(7,197)==-1);
    assert(cameraHit(160,56)==CameraAction::Quality);
    assert(mp4Dimensions(400,224)&&mp4Sharp(400,224)&&mp4Dimensions(256,144)&&!mp4Sharp(256,144)&&!mp4Dimensions(401,224)&&!mp4Dimensions(400,225));
    assert(quickHit(274,16).item==QuickCount);
    assert(quickHit(165,52).item==QuickBrightness&&quickHit(165,52).value==1);
    assert(quickHit(300,52).value==5);
    assert(quickHit(156,100).value==0&&quickHit(303,100).value==100);
    assert(quickHit(80,100).value==-1);
    for(int i=0;i<8;++i){
        int x=8+i%2*156,y=112+i/2*32;
        assert(quickHit(x,y).item==QuickTheme+i&&quickHit(x+147,y+28).item==QuickTheme+i);
        assert(quickHit(x+148,y).item==-1&&quickHit(x,y+29).item==-1);
    }
    assert(quickHit(123,70).item==-1);
    assert(wifiHit(274,16)==3&&wifiHit(160,45)==0&&wifiHit(160,96)==1&&wifiHit(160,147)==2);
    assert(wifiHit(160,91)==-1&&wifiHit(160,198)==-1);
    assert(powerHit(8,126)==0&&powerHit(311,183)==1&&powerHit(160,150)==-1);
    assert(powerHit(160,100)==-1&&powerHit(311,184)==-1);
    // Grid cards, 2px shadows and icons all stay inside their occupied cell.
    for(int i=0;i<GridCount;++i){
        int x=7+(i%4)*78,y=42+(i/4)*53;
        assert(x+8+60<=320&&y+51<=205);
        assert(gridHit(x+17,y+4,0,GridCount)==i);
        assert(gridHit(x+58,y+45,0,GridCount)==i);
    }
    assert(gridHit(85,94,0,12)==-1);
    std::cout<<"PASS: cover crop, theme hit area, grid geometry\n";
}

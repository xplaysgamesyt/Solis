#include "camera_pixels.hpp"
#include <cassert>
#include <iostream>
using namespace ultra;
unsigned addr(unsigned x,unsigned y){
    y=255-y;
    unsigned pixel=0;
    for(unsigned b=0;b<3;++b)pixel|=((x>>b)&1)<<(2*b),pixel|=((y>>b)&1)<<(2*b+1);
    return ((y/8)*64+x/8)*64+pixel;
}
int main(){
    std::vector<std::uint16_t> dst;
    for(unsigned w:{320u,640u}){
        unsigned h=w*3/4,step=w/320;
        std::vector<std::uint16_t> src(w*h,0x07e0);
        // Asymmetric corners of the sampled sensor rows. The new
        // preview must flip top/bottom but never exchange left/right.
        src[(step-1)*w]=0xf800;src[(step-1)*w+319*step]=0x001f;
        src[(h-1)*w]=0xffff;src[(h-1)*w+319*step]=0xffe0;
        assert(cameraSourceRow(h,0)==h-1);
        assert(cameraSourceRow(h,h-1)==0);
        assert(cameraPreview(src.data(),src.size(),w,h,dst));
        assert(dst.size()==CameraTexPixels);
        assert(dst[addr(0,0)]==0xffff&&dst[addr(319,0)]==0xffe0);
        assert(dst[addr(0,239)]==0xf800&&dst[addr(319,239)]==0x001f);
        assert(dst[addr(150,160)]==0x07e0);
        assert(!cameraPreview(src.data(),src.size()-1,w,h,dst)&&dst.empty());
    }
    std::uint16_t src[]={0xf800,0x07e0,0x001f,0xffff,0};
    unsigned char rgb[15]={};cameraRgbRow(src,5,rgb);
    const unsigned char expected[]={255,0,0,0,255,0,0,0,255,255,255,255,0,0,0};
    for(int i=0;i<15;++i)assert(rgb[i]==expected[i]);
    assert(!cameraPreview(nullptr,0,320,240,dst));
    std::cout<<"PASS: Camera VGA/QVGA dimensions, corner orientation, RGB565 decoding, invalid data\n";
}

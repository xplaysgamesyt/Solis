#include "camera_pixels.hpp"
namespace ultra {
namespace {
constexpr unsigned morton(unsigned x,unsigned y){
    return (x&1)|((y&1)<<1)|((x&2)<<1)|((y&2)<<2)|((x&4)<<2)|((y&4)<<3);
}
}
bool cameraPreview(const std::uint16_t* source,std::size_t count,unsigned w,unsigned h,std::vector<std::uint16_t>& tiled){
    if(!source||!((w==320&&h==240)||(w==640&&h==480))||count!=std::size_t(w)*h){tiled.clear();return false;}
    if(tiled.size()!=CameraTexPixels)tiled.assign(CameraTexPixels,0);
    // Downsample 2:1 on VGA, direct copy on QVGA. No floating point or allocation per pixel.
    const unsigned step=w/CameraViewWidth;
    for(unsigned y=0;y<CameraViewHeight;++y){
        unsigned sy=CameraTexHeight-1-y;
        unsigned row=(sy/8)*(CameraTexWidth/8)*64;
        const auto srcRow=std::size_t(cameraSourceRow(h,y*step))*w;
        for(unsigned x=0;x<CameraViewWidth;++x){
            unsigned dst=row+(x/8)*64+morton(x,sy);
            tiled[dst]=source[srcRow+x*step];
        }
    }
    return true;
}
void cameraRgbRow(const std::uint16_t* source,unsigned width,unsigned char* rgb){
    for(unsigned x=0;x<width;++x){
        unsigned c=source[x],r=(c>>11)&31,g=(c>>5)&63,b=c&31;
        rgb[3*x]=static_cast<unsigned char>((r<<3)|(r>>2));
        rgb[3*x+1]=static_cast<unsigned char>((g<<2)|(g>>4));
        rgb[3*x+2]=static_cast<unsigned char>((b<<3)|(b>>2));
    }
}
}

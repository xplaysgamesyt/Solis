#include "jpeg_image.hpp"
#include "media_format.hpp"
#include <algorithm>
#include <cstdio>
#include <csetjmp>
#include <memory>
#include <jpeglib.h>
namespace ultra {
namespace {
struct JErr {jpeg_error_mgr base;std::jmp_buf jump;};
void fail(j_common_ptr c){std::longjmp(reinterpret_cast<JErr*>(c->err)->jump,1);}
void warning(j_common_ptr c,int level){if(level<0)fail(c);}
}
bool readJpegImage(const std::string& path,std::vector<unsigned char>& texture,std::string& error,unsigned aw,unsigned ah,unsigned tw,unsigned th,bool fill){
    error.clear();texture.clear();if(!aw||!ah||!((tw==ArtSize&&th==ArtSize)||(tw==512&&th==256))){error="Invalid image aspect.";return false;}
    FILE* f=std::fopen(path.c_str(),"rb");if(!f){error="Cannot open JPEG.";return false;}
    if(std::fseek(f,0,SEEK_END)){std::fclose(f);error="Cannot seek JPEG.";return false;}
    long len=std::ftell(f);if(len<4||len>8*1024*1024){std::fclose(f);error="JPEG exceeds 8 MiB or is invalid.";return false;}
    std::rewind(f);
    std::vector<unsigned char> data(static_cast<std::size_t>(len));bool read=std::fread(data.data(),1,data.size(),f)==data.size();std::fclose(f);
    if(!read||data[0]!=255||data[1]!=216){error="Invalid JPEG.";return false;}
    auto context=std::make_unique<jpeg_decompress_struct>();auto errorContext=std::make_unique<JErr>();
    auto& c=*context;auto& e=*errorContext; c.err=jpeg_std_error(&e.base);e.base.error_exit=fail;e.base.emit_message=warning;
    auto sourcePtr=std::make_unique<std::vector<unsigned char>>();auto& source=*sourcePtr;volatile bool created=false;
    if(setjmp(e.jump)){if(created)jpeg_destroy_decompress(&c);error="JPEG decoding failed.";texture.clear();return false;}
    jpeg_create_decompress(&c);created=true;jpeg_mem_src(&c,data.data(),data.size());
    if(jpeg_read_header(&c,TRUE)!=JPEG_HEADER_OK||!c.image_width||!c.image_height||c.image_width>4096||c.image_height>4096||c.progressive_mode){jpeg_destroy_decompress(&c);error="Use baseline JPEG up to 4096x4096.";return false;}
    c.scale_num=1;c.scale_denom=1;
    while(c.scale_denom<8&&std::max(c.image_width,c.image_height)/c.scale_denom>512)c.scale_denom*=2;
    c.out_color_space=JCS_RGB;c.dct_method=JDCT_IFAST;c.do_fancy_upsampling=FALSE;c.do_block_smoothing=FALSE;
    if(!jpeg_start_decompress(&c)||c.output_components!=3||c.output_width>1024||c.output_height>1024){jpeg_destroy_decompress(&c);error="JPEG output unsupported.";return false;}
    unsigned w=c.output_width,h=c.output_height;source.resize(w*h*3);
    while(c.output_scanline<h){JSAMPROW row=source.data()+c.output_scanline*w*3;if(jpeg_read_scanlines(&c,&row,1)!=1){jpeg_destroy_decompress(&c);error="Incomplete JPEG.";return false;}}
    if(!jpeg_finish_decompress(&c)){jpeg_destroy_decompress(&c);error="Incomplete JPEG.";return false;}
    jpeg_destroy_decompress(&c);created=false;
    // Keep an exact logical aspect ratio even though PICA's texture storage
    // has power-of-two dimensions. For a hero image, crop to fill instead of
    // letterboxing. Cover and photo callers retain the original contain mode.
    unsigned dw=tw,dh=th,sx=0,sy=0,sw=w,sh=h;
    const bool wider=static_cast<unsigned long long>(w)*ah>static_cast<unsigned long long>(h)*aw;
    if(fill){
        if(wider){sw=std::max(1u,static_cast<unsigned>(static_cast<unsigned long long>(h)*aw/ah));sx=(w-sw)/2;}
        else{sh=std::max(1u,static_cast<unsigned>(static_cast<unsigned long long>(w)*ah/aw));sy=(h-sh)/2;}
    }else if(wider)dh=std::max(1u,static_cast<unsigned>(static_cast<unsigned long long>(th)*h*aw/(static_cast<unsigned long long>(w)*ah)));
    else dw=std::max(1u,static_cast<unsigned>(static_cast<unsigned long long>(tw)*w*ah/(static_cast<unsigned long long>(h)*aw)));
    dw=std::min(dw,tw);dh=std::min(dh,th);
    texture.assign(std::size_t(tw)*th*2,0);
    for(unsigned y=0;y<dh;y++)for(unsigned x=0;x<dw;x++){
        auto i=(std::size_t(sy+y*sh/dh)*w+sx+x*sw/dw)*3;
        unsigned pixel=((source[i]>>3)<<11)|((source[i+1]>>2)<<5)|(source[i+2]>>3);
        auto dst=2*tiledIndex(x+(tw-dw)/2,th-1-(y+(th-dh)/2),tw);
        texture[dst]=pixel&255;texture[dst+1]=pixel>>8;
    }
    return true;
}
}

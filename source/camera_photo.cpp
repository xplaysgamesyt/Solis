#include "camera_photo.hpp"
#include "camera_pixels.hpp"
#include "file_tools.hpp"
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <ctime>
#include <csetjmp>
#include <memory>
#include <vector>
#include <sys/stat.h>
#include <jpeglib.h>
namespace ultra {
namespace {
struct JpegError{jpeg_error_mgr base;std::jmp_buf jump;};
void jpegFail(j_common_ptr c){std::longjmp(reinterpret_cast<JpegError*>(c->err)->jump,1);}
bool writeJpeg(FILE* file,const std::uint16_t* pixels,unsigned w,unsigned h){
    // Construct all nontrivial C++ objects before setjmp. A JPEG failure
    // returns through libjpeg cleanup, not through C++ stack objects.
    auto context=std::make_unique<jpeg_compress_struct>();
    auto err=std::make_unique<JpegError>();
    std::vector<unsigned char> row(w*3);
    auto& c=*context;
    c.err=jpeg_std_error(&err->base);err->base.error_exit=jpegFail;
    volatile bool created=false;
    if(setjmp(err->jump)){if(created)jpeg_destroy_compress(&c);return false;}
    jpeg_create_compress(&c);created=true;
    jpeg_stdio_dest(&c,file);c.image_width=w;c.image_height=h;c.input_components=3;c.in_color_space=JCS_RGB;
    jpeg_set_defaults(&c);jpeg_set_quality(&c,90,TRUE);
    jpeg_start_compress(&c,TRUE);
    while(c.next_scanline<c.image_height){
        cameraRgbRow(pixels+std::size_t(cameraSourceRow(h,c.next_scanline))*w,w,row.data());
        JSAMPROW scan=row.data();
        if(jpeg_write_scanlines(&c,&scan,1)!=1){jpeg_destroy_compress(&c);return false;}
    }
    jpeg_finish_compress(&c);jpeg_destroy_compress(&c);
    return std::ferror(file)==0;
}
}
bool saveCameraJpeg(const std::string& directory,const std::uint16_t* pixels,std::size_t count,unsigned w,unsigned h,std::string& path,std::string& error){
    path.clear();error.clear();
    if(!pixels||!((w==320&&h==240)||(w==640&&h==480))||count!=std::size_t(w)*h){error="Invalid camera frame.";return false;}
    if(!ensureDirectory(directory)){error="Cannot create Photos folder.";return false;}
    // Existing names are never replaced. Include the console timestamp and
    // a collision suffix, and write a non-gallery temp file first.
    auto now=std::time(nullptr);char stamp[32]{};
    std::tm local{};
    if(localtime_r(&now,&local)&&std::strftime(stamp,sizeof stamp,"%Y%m%d_%H%M%S",&local)){}
    else std::snprintf(stamp,sizeof stamp,"%lld",static_cast<long long>(now));
    std::string target,tmp;
    struct stat st{};
    auto absent=[&](const std::string& p){return stat(p.c_str(),&st)!=0&&errno==ENOENT;};
    bool available=false;
    for(unsigned n=0;n<1000;++n){
        char leaf[80];std::snprintf(leaf,sizeof leaf,"Solis_%s_%03u.jpg",stamp,n);
        target=directory+"/"+leaf;tmp=target+".partial";
        if(absent(target)&&absent(tmp)){available=true;break;}
    }
    if(!available){error="Too many photos with the same timestamp.";return false;}
    FILE* f=std::fopen(tmp.c_str(),"wb");
    if(!f){error="Cannot open photo / SD card unavailable.";return false;}
    bool ok=writeJpeg(f,pixels,w,h);
    if(std::fclose(f)!=0)ok=false;
    if(ok&&absent(target)&&std::rename(tmp.c_str(),target.c_str())==0){path=target;return true;}
    std::remove(tmp.c_str());error="Photo could not be saved.";return false;
}
}

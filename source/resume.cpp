#include "resume.hpp"
#include <cstdio>
#include <sys/stat.h>
#include <algorithm>
#include <cerrno>
namespace ultra {
namespace {
constexpr unsigned MaxPath=1024;
bool validPath(const std::string& p){
    return !p.empty()&&p.size()<=MaxPath&&p.find('\0')==std::string::npos;
}
bool writeNumber(FILE* f,std::uint64_t v,unsigned n){
    for(unsigned i=0;i<n;++i)if(std::fputc(static_cast<unsigned char>(v>>(i*8)),f)==EOF)return false;
    return true;
}
bool readNumber(FILE* f,std::uint64_t& v,unsigned n){
    v=0;for(unsigned i=0;i<n;++i){int c=std::fgetc(f);if(c==EOF)return false;v|=std::uint64_t(c)<<(8*i);}
    return true;
}
}
bool movieIdentity(const std::string& path,MovieBookmark& b){
    struct stat s{};
    if(!validPath(path)||stat(path.c_str(),&s)||!S_ISREG(s.st_mode)||s.st_size<=0||s.st_mtime<0)return false;
    b.path=path;b.size=static_cast<std::uint64_t>(s.st_size);b.modified=static_cast<std::int64_t>(s.st_mtime);return true;
}
unsigned resumeFrame(const MovieBookmark& a,const MovieBookmark& b){
    if(!validPath(a.path)||a.path!=b.path||!a.size||a.size!=b.size||a.modified<0||a.modified!=b.modified||
       !a.total||a.total!=b.total||!a.fps||a.fps!=b.fps||a.fps>120||a.frame>=a.total)return 0;
    // Do not resume very close to the start or end.
    if(a.frame<5*a.fps||a.total-a.frame<=10*a.fps)return 0;
    return a.frame;
}
bool loadMovieBookmark(const std::string& file,MovieBookmark& b){
    b={};FILE* f=std::fopen(file.c_str(),"rb");if(!f)return false;
    char magic[4]{};std::uint64_t n=0,size=0,stamp=0,frame=0,total=0,fps=0;
    bool ok=std::fread(magic,1,4,f)==4&&std::string(magic,4)=="SLR1"&&
        readNumber(f,n,2)&&n>0&&n<=MaxPath&&readNumber(f,size,8)&&size>0&&readNumber(f,stamp,8)&&stamp<=INT64_MAX&&
        readNumber(f,frame,4)&&readNumber(f,total,4)&&total>0&&frame<total&&readNumber(f,fps,2)&&fps>0&&fps<=120;
    std::string path;
    if(ok){path.resize(static_cast<std::size_t>(n));ok=std::fread(path.data(),1,path.size(),f)==path.size()&&validPath(path)&&std::fgetc(f)==EOF&&!std::ferror(f);}
    std::fclose(f);
    if(ok)b={path,size,static_cast<std::int64_t>(stamp),static_cast<unsigned>(frame),static_cast<unsigned>(total),static_cast<unsigned>(fps)};
    return ok;
}
bool saveMovieBookmark(const std::string& file,const MovieBookmark& b){
    if(!validPath(b.path)||!b.size||b.modified<0||!b.total||b.frame>=b.total||!b.fps||b.fps>120)return false;
    std::string tmp=file+".tmp";FILE* f=std::fopen(tmp.c_str(),"wb");if(!f)return false;
    bool ok=std::fwrite("SLR1",1,4,f)==4&&writeNumber(f,b.path.size(),2)&&writeNumber(f,b.size,8)&&
        writeNumber(f,static_cast<std::uint64_t>(b.modified),8)&&writeNumber(f,b.frame,4)&&writeNumber(f,b.total,4)&&writeNumber(f,b.fps,2)&&
        std::fwrite(b.path.data(),1,b.path.size(),f)==b.path.size();
    if(std::fclose(f))ok=false;
    if(ok&&std::rename(tmp.c_str(),file.c_str())==0)return true;
    // Some FAT implementations refuse to rename over existing files.
    // Preserve the previous bookmark while publishing the new one.
    if(ok&&(errno==EEXIST||errno==ENOTEMPTY)){
        std::string backup=file+".old";
        std::remove(backup.c_str());
        if(std::rename(file.c_str(),backup.c_str())==0){
            if(std::rename(tmp.c_str(),file.c_str())==0){std::remove(backup.c_str());return true;}
            std::rename(backup.c_str(),file.c_str());
        }
    }
    std::remove(tmp.c_str());return false;
}
}

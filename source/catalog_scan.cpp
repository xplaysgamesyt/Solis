#include "catalog_scan.hpp"
#include "file_tools.hpp"
#include "media_format.hpp"
#include "solis.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
namespace ultra {
void DirectoryScanJob::cancel(){
    for(auto& frame:stack_)if(frame.dir)closedir(frame.dir);
    stack_.clear();active_=false;
}
void DirectoryScanJob::finish(){cancel();sortEntries(result_.entries);}
void DirectoryScanJob::start(const std::string& root,const std::vector<std::string>& extensions,unsigned depth){
    cancel();result_={};visited_=0;extensions_=extensions;
    DIR* dir=opendir(root.c_str());
    if(!dir)return;
    result_.available=true;active_=true;stack_.push_back({dir,root,std::min(depth,MaxDepth)});
}
bool DirectoryScanJob::pump(unsigned budget){
    while(active_&&budget--){
        if(stack_.empty()){finish();break;}
        if(visited_>=MaxVisited){result_.capped=true;finish();break;}
        auto& frame=stack_.back();errno=0;auto* d=readdir(frame.dir);
        if(!d){
            // libctru devoptab uses ENOENT on normal EOF.
            bool error=errno!=0;
#ifdef __3DS__
            error=error&&errno!=ENOENT;
#endif
            if(error)result_.capped=true;
            closedir(frame.dir);stack_.pop_back();continue;
        }
        ++visited_;std::string name=d->d_name;
        if(name.empty()||name[0]=='.'||!validLeaf(name))continue;
        auto path=frame.path+(frame.path.back()=='/'?"":"/")+name;
        if(path.size()>750)continue;
        struct stat st{};
#ifdef __3DS__
        if(stat(path.c_str(),&st)!=0)continue;
#else
        if(lstat(path.c_str(),&st)!=0)continue; // do not traverse symlinks
#endif
        if(S_ISDIR(st.st_mode)){
            if(frame.depth){unsigned childDepth=frame.depth-1;DIR* dir=opendir(path.c_str());if(dir)stack_.push_back({dir,std::move(path),childDepth});}
        }else if(S_ISREG(st.st_mode)){
            auto ext=extension(name);if(std::find(extensions_.begin(),extensions_.end(),ext)==extensions_.end())continue;
            if(result_.entries.size()>=MAX_FILES){result_.capped=true;finish();break;}
            Entry e;e.name=name.substr(0,name.size()-ext.size());e.detail=ext+" / "+formatSize(static_cast<std::uint64_t>(st.st_size));e.path=std::move(path);e.size=static_cast<std::uint64_t>(st.st_size);result_.entries.push_back(std::move(e));
        }
    }
    if(active_&&stack_.empty())finish();
    return active_;
}
ScanResult DirectoryScanJob::take(){cancel();return std::move(result_);}
std::string homebrewDisplayName(const std::string& path){
    auto leaf=leafName(path);auto ext=extension(leaf);
    auto stem=leaf.substr(0,leaf.size()-ext.size());
    auto parent=parentPath(path);
    if(foldSearch(stem)=="boot"&&!parent.empty()&&foldSearch(leafName(parent))!="3ds")return leafName(parent);
    return stem;
}
bool isHomebrewBundle(const std::string& path,const std::string& root){
    auto parent=parentPath(path);if(parent.empty()||foldSearch(parent)==foldSearch(root)||!pathWithin(root,path))return false;
    auto leaf=leafName(path);if(extension(leaf)!=".3dsx")return false;
    auto stem=leaf.substr(0,leaf.size()-5);return foldSearch(stem)=="boot"||foldSearch(stem)==foldSearch(leafName(parent));
}
static bool readSidecar(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon){
    FILE* f=std::fopen(path.c_str(),"rb");if(!f)return false;
    std::vector<unsigned char> data(SmdhBytes);
    bool ok=std::fread(data.data(),1,data.size(),f)==data.size()&&parseSmdh(data.data(),data.size(),name,icon);
    std::fclose(f);return ok;
}
bool readHomebrewMetadata(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon){
    if(readHomebrewSmdh(path,name,icon))return true;
    auto ext=extension(path);if(ext!=".3dsx")return false;
    if(readSidecar(path.substr(0,path.size()-ext.size())+".smdh",name,icon))return true;
    // Some bundle authors use a separate icon.smdh.
    if(isHomebrewBundle(path,"sdmc:/3ds")||foldSearch(leafName(path))=="boot.3dsx")
        return readSidecar(parentPath(path)+"/icon.smdh",name,icon);
    return false;
}
void HomebrewScanJob::start(const std::string& root){
    cancel();result_={};next_=0;metadata_=false;active_=true;
    files_.start(root,{".3dsx"},DirectoryScanJob::MaxDepth);
}
void HomebrewScanJob::cancel(){files_.cancel();active_=false;}
bool HomebrewScanJob::pump(){
    if(!active_)return false;
    if(!metadata_){
        if(files_.pump(6))return true;
        result_=files_.take();metadata_=true;return true;
    }
    if(next_<result_.entries.size()){
        auto& e=result_.entries[next_++];e.name=homebrewDisplayName(e.path);
        std::string title;if(readHomebrewMetadata(e.path,title,e.icon)&&!title.empty())e.name=title;
        return true;
    }
    sortEntries(result_.entries);active_=false;return false;
}
std::string HomebrewScanJob::progress()const{
    return metadata_?"App metadata "+std::to_string(next_)+"/"+std::to_string(result_.entries.size()):"Scanning SD folders ("+std::to_string(files_.visited())+" entries)";
}
ScanResult HomebrewScanJob::take(){cancel();return std::move(result_);}
}

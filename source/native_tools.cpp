#include "native_tools.hpp"
#include <3ds.h>
#include <3ds/util/utf.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
namespace ultra {
namespace {
std::string resultError(const char* label,Result result){char message[96];std::snprintf(message,sizeof message,"%s (0x%08lX)",label,static_cast<unsigned long>(static_cast<u32>(result)));return message;}
class UserSaveSource final:public CopySource{
    FS_Archive archive_{};Handle file_=0;std::uint64_t offset_=0,size_=0;
public:
    explicit UserSaveSource(FS_Archive archive):archive_(archive){}
    ~UserSaveSource()override{close();FSUSER_CloseArchive(archive_);}
    bool list(const std::string& path,std::vector<FileNode>& out,std::string& error)override{
        Handle dir=0;std::array<u16,768> wide{};
        auto len=utf8_to_utf16(wide.data(),reinterpret_cast<const uint8_t*>(path.c_str()),wide.size()-1);
        if(len<0||static_cast<std::size_t>(len)>=wide.size()){error="Save path too long.";return false;}
        auto result=FSUSER_OpenDirectory(&dir,archive_,fsMakePath(PATH_UTF16,wide.data()));
        if(R_FAILED(result)){error=resultError("Cannot read save folder",result);return false;}
        bool ok=true;out.clear();
        // Small batches limit RAM; the caller copies one directory per frame.
        std::array<FS_DirectoryEntry,8> entries{};
        for(;;){
            u32 count=0;result=FSDIR_Read(dir,&count,entries.size(),entries.data());
            if(R_FAILED(result)||count>entries.size()){error=resultError("Save directory read failed",result);ok=false;break;}
            if(!count)break;
            for(u32 i=0;i<count;i++){
                auto& e=entries[i];std::array<uint8_t,768> name{};e.name[0x105]=0;
                auto chars=utf16_to_utf8(name.data(),e.name,name.size()-1);
                if(chars<0||static_cast<std::size_t>(chars)>=name.size()){error="Invalid save filename.";ok=false;break;}
                std::string n(reinterpret_cast<char*>(name.data()));
                if(n=="."||n=="..")continue;
                auto child=joinPath(path,n);
                if(child.empty()||out.size()>=MaxToolFiles){error="Unsafe filename or directory limit.";ok=false;break;}
                bool folder=(e.attributes&FS_ATTRIBUTE_DIRECTORY)!=0;
                out.push_back({n,child,folder,folder?0:e.fileSize});
            }
            if(!ok)break;
        }
        FSDIR_Close(dir);
        if(!ok)out.clear();return ok;
    }
    bool open(const std::string& path,std::uint64_t expected,std::string& error)override{
        close();std::array<u16,768> wide{};
        auto len=utf8_to_utf16(wide.data(),reinterpret_cast<const uint8_t*>(path.c_str()),wide.size()-1);
        if(len<0||static_cast<std::size_t>(len)>=wide.size()){error="Save path too long.";return false;}
        auto result=FSUSER_OpenFile(&file_,archive_,fsMakePath(PATH_UTF16,wide.data()),FS_OPEN_READ,0);
        if(R_FAILED(result)){file_=0;error=resultError("Cannot open save file",result);return false;}
        u64 size=0;
        if(R_FAILED(FSFILE_GetSize(file_,&size))||size!=expected){error="Save file changed.";close();return false;}
        size_=size;offset_=0;return true;
    }
    bool read(void* buf,std::size_t size,std::size_t& got)override{
        got=0;if(!file_)return false;if(offset_>=size_){u64 actual=0;return R_SUCCEEDED(FSFILE_GetSize(file_,&actual))&&actual==size_;}
        u32 received=0;auto count=static_cast<u32>(std::min<std::uint64_t>(size,size_-offset_));
        auto res=FSFILE_Read(file_,&received,offset_,buf,count);
        if(R_FAILED(res)||received>count)return false;
        got=received;offset_+=received;return true;
    }
    void close()override{if(file_){FSFILE_Close(file_);file_=0;}size_=offset_=0;}
};
Result sendLoader(Handle loader,unsigned command,unsigned index,const void* pointer,unsigned size){
    u32* words=getThreadCommandBuffer();words[0]=IPC_MakeHeader(command,0,2);words[1]=IPC_Desc_StaticBuffer(size,index);words[2]=static_cast<u32>(reinterpret_cast<uintptr_t>(pointer));
    Result res=svcSendSyncRequest(loader);return R_FAILED(res)?res:static_cast<Result>(words[1]);
}
}
std::unique_ptr<CopySource> openUserSave(std::uint64_t title,std::string& error){
    if((title>>32)!=0x00040000){error="Only SD-installed 3DS user titles.";return {};}
    // Archive path is media type, lower title ID, upper title ID.
    // No FS create, write, secure-value, commit or restore calls are made.
    std::array<u32,3> path={MEDIATYPE_SD,static_cast<u32>(title),static_cast<u32>(title>>32)};
    FS_Archive archive{};auto res=FSUSER_OpenArchive(&archive,ARCHIVE_USER_SAVEDATA,{PATH_BINARY,sizeof(path),path.data()});
    if(R_FAILED(res)){error=resultError("Save unavailable or not created",res);return {};}
    return std::make_unique<UserSaveSource>(archive);
}
bool homebrewLaunchContext(){const auto flags=envGetSystemRunFlags();return envIsHomebrew()&&(flags&RUNFLAG_APTCHAINLOAD)!=0&&!(flags&(RUNFLAG_APTREINIT|RUNFLAG_APTWORKAROUND));}
bool handoffHomebrew(const std::string& executable,const std::string& rom,std::string& error){
    // Use the ordinary hb:ldr protocol employed by devkitPro's Rosalina hbmenu.
    // Explicit user-selected executables and ROM arguments; no firmware writes.
    if(!homebrewLaunchContext()){error="Launch context cannot chainload. Use Homebrew Launcher.";return false;}
    if(!pathWithin("sdmc:/3ds",executable)||!validHomebrew(executable)){error="Missing or invalid homebrew executable.";return false;}
    FileNode romInfo;if(!rom.empty()&&(!localInfo(rom,romInfo)||romInfo.directory)){error="ROM file not available.";return false;}
    std::vector<u32> args;if(!makeLaunchArgs(executable,rom,args)){error="Invalid or oversized launch arguments.";return false;}
    Handle loader=0;Result res=svcConnectToPort(&loader,"hb:ldr");
    if(R_FAILED(res)){error="Rosalina loader not available. Use Homebrew Launcher.";return false;}
    // Send arguments first. If target setting fails, no new target was requested.
    res=sendLoader(loader,3,1,args.data(),static_cast<unsigned>(args.size()*sizeof(u32)));
    if(R_SUCCEEDED(res)){const char* path=executable.c_str()+5;res=sendLoader(loader,2,0,path,static_cast<unsigned>(std::strlen(path)+1));}
    svcCloseHandle(loader);
    if(R_FAILED(res)){error=resultError("Loader request failed",res);return false;}
    aptSetChainloaderToSelf();error.clear();return true;
}
}

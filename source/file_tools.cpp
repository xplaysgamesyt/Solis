#include "file_tools.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <map>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
namespace ultra {
namespace {
std::string lower(std::string s){for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
bool pathSafe(const std::string& path){
    if(path.empty()||path.size()>768)return false;
    std::size_t start=path.rfind("sdmc:/",0)==0?6:path[0]=='/'?1:0;
    if(start==path.size())return true;
    while(start<path.size()){
        auto end=path.find('/',start);auto item=path.substr(start,end==std::string::npos?end:end-start);
        if(!validLeaf(item))return false;
        if(end==std::string::npos)return true;
        start=end+1;
    }
    return true;
}
bool fileStat(const std::string& path,struct stat& st){
#ifdef __3DS__
    return stat(path.c_str(),&st)==0;
#else
    return lstat(path.c_str(),&st)==0;
#endif
}
std::FILE* createExclusive(const std::string& path){
    int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0666);
    if(fd<0)return nullptr;
    auto* f=fdopen(fd,"wb");if(!f)close(fd);return f;
}
uint32_t le(const unsigned char* p,unsigned n){uint32_t v=0;for(unsigned i=0;i<n;++i)v|=static_cast<uint32_t>(p[i])<<(8*i);return v;}
class LocalSource final:public CopySource {
    std::FILE* file_=nullptr;
public:
    ~LocalSource()override{close();}
    bool list(const std::string& path,std::vector<FileNode>& out,std::string& error)override{return listLocal(path,out,error,true);}
    bool open(const std::string& path,std::uint64_t expected,std::string& error)override{
        close();FileNode node;
        if(!localInfo(path,node)||node.directory||node.size!=expected){error="Source changed or inaccessible.";return false;}
        file_=std::fopen(path.c_str(),"rb");if(!file_){error="Cannot open source.";return false;}return true;
    }
    bool read(void* out,std::size_t size,std::size_t& got)override{if(!file_)return false;got=std::fread(out,1,size,file_);return !std::ferror(file_);}
    void close()override{if(file_){std::fclose(file_);file_=nullptr;}}
};
}
bool validLeaf(const std::string& n){
    if(n.empty()||n.size()>240||n=="."||n==".."||n.back()==' '||n.back()=='.')return false;
    for(unsigned char c:n)if(c<32||c==127||c=='/'||c=='\\'||c==':'||c=='*'||c=='?'||c=='"'||c=='<'||c=='>'||c=='|')return false;
    // FAT/Windows reserved device names are not portable.
    auto name=lower(n.substr(0,n.find('.')));
    if(name=="con"||name=="prn"||name=="aux"||name=="nul"||(name.size()==4&&(name.substr(0,3)=="com"||name.substr(0,3)=="lpt")&&name[3]>='1'&&name[3]<='9'))return false;
    return true;
}
bool pathWithin(const std::string& root,const std::string& path){
    if(!pathSafe(root)||!pathSafe(path))return false;
    auto a=lower(root),b=lower(path);while(a.size()>1&&a.back()=='/')a.pop_back();
    return b==a||(b.size()>a.size()&&b.compare(0,a.size(),a)==0&&b[a.size()]=='/');
}
std::string leafName(const std::string& p){auto i=p.rfind('/');return i==std::string::npos?p:p.substr(i+1);}
std::string parentPath(const std::string& p){auto i=p.rfind('/');return i==std::string::npos?std::string{}:i==0?"/":i==5&&p.rfind("sdmc:/",0)==0?"sdmc:/":p.substr(0,i);}
std::string joinPath(const std::string& root,const std::string& leaf){if(root.empty()||!validLeaf(leaf))return {};auto p=root+(root.back()=='/'?"":"/")+leaf;return pathSafe(p)?p:std::string{};}
bool localExists(const std::string& p){struct stat st{};return fileStat(p,st);}
bool localInfo(const std::string& p,FileNode& out){
    struct stat st{};if(!pathSafe(p)||!fileStat(p,st)||(!S_ISREG(st.st_mode)&&!S_ISDIR(st.st_mode)))return false;
    out={leafName(p),p,S_ISDIR(st.st_mode),S_ISREG(st.st_mode)?static_cast<std::uint64_t>(st.st_size):0};
    return true;
}
bool listLocal(const std::string& p,std::vector<FileNode>& out,std::string& error,bool strict){
    out.clear();error.clear();if(!pathSafe(p)){error="Invalid folder.";return false;}
    DIR* dir=opendir(p.c_str());if(!dir){error="Folder not found.";return false;}
    bool ok=true;
    for(;;){
        errno=0;auto* d=readdir(dir);
        if(!d){
            // libctru devoptab explicitly reports ENOENT on normal EOF.
            bool failed=errno!=0;
#ifdef __3DS__
            failed=failed&&errno!=ENOENT;
#endif
            if(failed){error="Directory read failed.";ok=false;}break;
        }
        std::string n=d->d_name;if(n=="."||n=="..")continue;
        auto path=joinPath(p,n);FileNode item;
        if(path.empty()||!localInfo(path,item)){
            if(strict){error="Unsupported or inaccessible entry.";ok=false;break;}continue;
        }
        if(out.size()>=MaxToolFiles){error="Directory exceeds 1024 entries.";ok=false;break;}
        out.push_back(std::move(item));
    }
    closedir(dir);
    if(!ok&&strict){out.clear();return false;}
    std::sort(out.begin(),out.end(),[](const FileNode& a,const FileNode& b){if(a.directory!=b.directory)return a.directory;return lower(a.name)<lower(b.name);});
    return ok;
}
bool ensureDirectory(const std::string& p){
    FileNode node;if(localInfo(p,node))return node.directory;
    if(!pathSafe(p)||p=="/"||p=="sdmc:/")return false;
    auto parent=parentPath(p);if(!parent.empty()&&!ensureDirectory(parent))return false;
    return mkdir(p.c_str(),0777)==0||(localInfo(p,node)&&node.directory);
}
bool makeFolder(const std::string& parent,const std::string& name,std::string& error){
    auto p=joinPath(parent,name);if(p.empty()){error="Invalid folder name.";return false;}
    if(localExists(p)){error="Name already exists.";return false;}
    if(mkdir(p.c_str(),0777)!=0){error="Could not create folder.";return false;}error="Folder created.";return true;
}
bool renameManaged(const std::string& workspace,const std::string& oldPath,const std::string& name,std::string& error){
    if(!pathWithin(workspace,oldPath)||lower(workspace)==lower(oldPath)){error="Rename only inside Solis Files.";return false;}
    auto newPath=joinPath(parentPath(oldPath),name);FileNode node;
    if(newPath.empty()||!localInfo(oldPath,node)||localExists(newPath)){error="Invalid name, existing destination or missing file.";return false;}
    if(std::rename(oldPath.c_str(),newPath.c_str())!=0){error="Rename failed.";return false;}error="Renamed.";return true;
}
bool validHomebrew(const std::string& path){
    FileNode n;if(!localInfo(path,n)||n.directory||n.size<40||n.size>64*1024*1024ull||lower(path.substr(path.find_last_of('.')==std::string::npos?path.size():path.find_last_of('.')))!=".3dsx")return false;
    auto* f=std::fopen(path.c_str(),"rb");if(!f)return false;unsigned char hdr[32]{};auto got=std::fread(hdr,1,32,f);std::fclose(f);
    if(got!=32||std::memcmp(hdr,"3DSX",4))return false;
    auto h=le(hdr+4,2),rel=le(hdr+6,2),code=le(hdr+16,4),ro=le(hdr+20,4),data=le(hdr+24,4),bss=le(hdr+28,4);
    return h>=32&&h<=256&&rel>=8&&rel<=128&&code>0&&data>=bss&&
      static_cast<std::uint64_t>(h)+3ull*rel+code+ro+data-bss<=n.size;
}
std::string retroPlatform(const std::string& p){
    auto dot=p.find_last_of('.');if(dot==std::string::npos)return {};auto ext=lower(p.substr(dot));
    if(ext==".gb"||ext==".gbc")return "Game Boy";
    if(ext==".gba")return "Game Boy Advance";
    if(ext==".nes")return "NES";
    if(ext==".sfc"||ext==".smc")return "SNES";
    if(ext==".md"||ext==".gen")return "Mega Drive";
    if(ext==".sms"||ext==".gg")return "Master System / GG";
    if(ext==".pce")return "PC Engine";
    if(ext==".ws"||ext==".wsc")return "WonderSwan";
    if(ext==".nds")return "Nintendo DS";
    return {};
}
std::string readRetroMapping(const std::string& config,const std::string& platform){
    FILE* f=std::fopen(config.c_str(),"rb");if(!f)return {};
    std::string result;char line[1024]{};unsigned rows=0;
    while(rows++<64&&std::fgets(line,sizeof line,f)){
        std::string row=line;while(!row.empty()&&(row.back()=='\r'||row.back()=='\n'))row.pop_back();
        auto tab=row.find('\t');if(tab!=std::string::npos&&row.substr(0,tab)==platform){auto p=row.substr(tab+1);if(pathWithin("sdmc:/3ds",p)&&validHomebrew(p))result=p;}
    }
    std::fclose(f);return result;
}
bool writeRetroMapping(const std::string& config,const std::string& platform,const std::string& emulator){
    if(!pathWithin("sdmc:/3ds",emulator)||!validHomebrew(emulator)||platform.empty()||platform.find_first_of("\t\r\n")!=std::string::npos)return false;
    const std::array<const char*,9> names={"Game Boy","Game Boy Advance","NES","SNES","Mega Drive","Master System / GG","PC Engine","WonderSwan","Nintendo DS"};
    if(std::find(names.begin(),names.end(),platform)==names.end())return false;
    auto tmp=config+".tmp";if(localExists(tmp))return false;
    auto* f=createExclusive(tmp);if(!f)return false;
    bool ok=true;
    for(const auto* name:names){auto val=platform==name?emulator:readRetroMapping(config,name);if(!val.empty()&&std::fprintf(f,"%s\t%s\n",name,val.c_str())<0)ok=false;}
    if(std::fclose(f)!=0)ok=false;
    if(ok&&std::rename(tmp.c_str(),config.c_str())==0)return true;
    // Some FAT implementations refuse to rename over an existing file.
    // Rotate only this Solis-owned preference, and roll back on failure.
    auto previous=config+".prev";
    if(ok&&localExists(config)&&!localExists(previous)&&std::rename(config.c_str(),previous.c_str())==0){
        if(std::rename(tmp.c_str(),config.c_str())==0){std::remove(previous.c_str());return true;}
        std::rename(previous.c_str(),config.c_str());
    }
    std::remove(tmp.c_str());return false;
}
bool makeLaunchArgs(const std::string& executable,const std::string& optionalFile,std::vector<uint32_t>& args){
    args.clear();
    if(!pathWithin("sdmc:/3ds",executable)||executable.size()>500||(!optionalFile.empty()&&(!pathWithin("sdmc:/roms",optionalFile)||retroPlatform(optionalFile).empty())))return false;
    if(executable.size()+1+(optionalFile.empty()?0:optionalFile.size()+1)>1020)return false;
    args.resize(256,0);args[0]=optionalFile.empty()?1:2;
    char* dst=reinterpret_cast<char*>(args.data()+1);std::memcpy(dst,executable.c_str(),executable.size()+1);
    if(!optionalFile.empty())std::memcpy(dst+executable.size()+1,optionalFile.c_str(),optionalFile.size()+1);
    return true;
}
std::unique_ptr<CopySource> localCopySource(){return std::make_unique<LocalSource>();}

bool CopyJob::start(std::unique_ptr<CopySource> source,const FileNode& root,const std::string& dest,std::string& error){
    if(active()){error="Another transfer is running.";return false;}
    closeStreams();source_.reset();queue_.clear();buffer_.clear();
    state_=State::Idle;phase_=Phase::Select;bytes_=verified_=remaining_=0;nodes_=files_=0;currentName_.clear();message_.clear();
    if(!source||!pathSafe(dest)||!validLeaf(leafName(dest))||localExists(dest)||pathWithin(root.path,dest)){error="Invalid, existing or recursive destination.";return false;}
    final_=dest;stage_=dest+".solis-partial";
    if(!pathSafe(stage_)||localExists(stage_)){error="A partial copy already exists. Choose a new name.";return false;}
    FileNode parent;if(!localInfo(parentPath(dest),parent)||!parent.directory){error="Destination folder missing.";return false;}
    source_=std::move(source);buffer_.resize(CopyChunk);queue_.push_back({root,stage_,0});nodes_=1;state_=State::Running;message_="Preparing transfer...";error.clear();return true;
}
void CopyJob::closeStreams(){
    if(source_)source_->close();
    if(dst_){std::fclose(dst_);dst_=nullptr;}if(verify_){std::fclose(verify_);verify_=nullptr;}
}
void CopyJob::fail(const std::string& msg){closeStreams();source_.reset();queue_.clear();buffer_.clear();state_=State::Failed;message_=msg+" Partial copy retained.";}
void CopyJob::cancel(){if(active()){closeStreams();source_.reset();queue_.clear();buffer_.clear();state_=State::Cancelled;message_="Cancelled. Partial copy retained.";}}
void CopyJob::finish(){
    closeStreams();source_.reset();queue_.clear();buffer_.clear();
    if(localExists(final_)||std::rename(stage_.c_str(),final_.c_str())!=0){state_=State::Failed;message_="Final rename failed. Partial copy retained.";return;}
    state_=State::Complete;message_="Verified copy complete.";
}
bool CopyJob::pump(){
    if(!active())return false;
    if(phase_==Phase::Select){
        if(queue_.empty()){finish();return true;}
        current_=std::move(queue_.front());queue_.pop_front();currentName_=current_.node.name;
        if(current_.depth>24){fail("Folder nesting limit exceeded.");return true;}
        if(current_.node.directory){
            if(mkdir(current_.destination.c_str(),0777)!=0){fail("Cannot create destination folder.");return true;}
            std::vector<FileNode> list;std::string error;
            if(!source_->list(current_.node.path,list,error)){fail(error);return true;}
            if(nodes_+list.size()>MaxCopyNodes){fail("Transfer exceeds 4096 entries.");return true;}nodes_+=list.size();
            for(auto& child:list){auto target=joinPath(current_.destination,child.name);if(target.empty()){fail("Unsafe destination name.");return true;}queue_.push_back({std::move(child),std::move(target),current_.depth+1});}
            return true;
        }
        std::string error;
        if(!source_->open(current_.node.path,current_.node.size,error)){fail(error);return true;}
        dst_=createExclusive(current_.destination);if(!dst_){fail("Cannot create destination file.");return true;}
        remaining_=current_.node.size;inputCrc_=crc32(0,Z_NULL,0);phase_=Phase::Write;return true;
    }
    if(phase_==Phase::Write){
        if(remaining_){
            auto take=static_cast<std::size_t>(std::min<std::uint64_t>(remaining_,buffer_.size()));std::size_t got=0;
            if(!source_->read(buffer_.data(),take,got)||got!=take||std::fwrite(buffer_.data(),1,got,dst_)!=got){fail("Read/write failed or SD card full.");return true;}
            inputCrc_=crc32(inputCrc_,buffer_.data(),static_cast<uInt>(got));remaining_-=got;bytes_+=got;return true;
        }
        std::size_t extra=0;if(!source_->read(buffer_.data(),1,extra)||extra){fail("Source size changed.");return true;}
        source_->close();auto* f=dst_;dst_=nullptr;if(std::fclose(f)!=0){fail("SD write flush failed.");return true;}
        verify_=std::fopen(current_.destination.c_str(),"rb");if(!verify_){fail("Cannot reopen copy for verification.");return true;}
        remaining_=current_.node.size;outputCrc_=crc32(0,Z_NULL,0);phase_=Phase::Verify;return true;
    }
    if(remaining_){
        auto take=static_cast<std::size_t>(std::min<std::uint64_t>(remaining_,buffer_.size()));
        if(std::fread(buffer_.data(),1,take,verify_)!=take){fail("Verification read failed.");return true;}
        outputCrc_=crc32(outputCrc_,buffer_.data(),static_cast<uInt>(take));remaining_-=take;verified_+=take;return true;
    }
    if(std::fgetc(verify_)!=EOF||std::ferror(verify_)||inputCrc_!=outputCrc_){fail("CRC or length mismatch.");return true;}
    std::fclose(verify_);verify_=nullptr;++files_;phase_=Phase::Select;return true;
}
}

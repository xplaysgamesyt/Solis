#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <string>
#include <vector>
namespace ultra {
struct FileNode {
    std::string name,path;
    bool directory=false;
    std::uint64_t size=0;
};
constexpr std::size_t MaxToolFiles=1024,MaxCopyNodes=4096,CopyChunk=64*1024;
bool validLeaf(const std::string& name);
bool pathWithin(const std::string& root,const std::string& path);
std::string leafName(const std::string& path);
std::string parentPath(const std::string& path);
std::string joinPath(const std::string& root,const std::string& leaf);
bool localExists(const std::string& path);
bool localInfo(const std::string& path,FileNode& out);
bool listLocal(const std::string& path,std::vector<FileNode>& out,std::string& error,bool strict=false);
bool ensureDirectory(const std::string& path);
bool makeFolder(const std::string& parent,const std::string& name,std::string& error);
bool renameManaged(const std::string& workspace,const std::string& oldPath,const std::string& newName,std::string& error);
bool validHomebrew(const std::string& path);
std::string retroPlatform(const std::string& path);
std::string readRetroMapping(const std::string& config,const std::string& platform);
bool writeRetroMapping(const std::string& config,const std::string& platform,const std::string& emulator);
bool makeLaunchArgs(const std::string& executable,const std::string& optionalFile,std::vector<std::uint32_t>& args);

class CopySource {
public:
    virtual ~CopySource()=default;
    virtual bool list(const std::string& path,std::vector<FileNode>& out,std::string& error)=0;
    virtual bool open(const std::string& path,std::uint64_t expected,std::string& error)=0;
    virtual bool read(void* buf,std::size_t size,std::size_t& got)=0;
    virtual void close()=0;
};
std::unique_ptr<CopySource> localCopySource();
class CopyJob {
public:
    enum class State { Idle, Running, Complete, Failed, Cancelled };
    ~CopyJob(){cancel();}
    CopyJob()=default;CopyJob(const CopyJob&)=delete;CopyJob& operator=(const CopyJob&)=delete;
    bool start(std::unique_ptr<CopySource> source,const FileNode& root,const std::string& destination,std::string& error);
    bool pump(); // one directory or at most one 64 KiB read/write/readback per call
    void cancel();
    bool active()const{return state_==State::Running;}
    State state()const{return state_;}
    const std::string& message()const{return message_;}
    const std::string& destination()const{return final_;}
    std::uint64_t bytes()const{return bytes_;}
    std::uint64_t verifiedBytes()const{return verified_;}
    unsigned files()const{return files_;}
    const std::string& currentName()const{return currentName_;}
private:
    struct Task {FileNode node;std::string destination;unsigned depth=0;};
    enum class Phase { Select, Write, Verify };
    void fail(const std::string& message);
    void closeStreams();
    void finish();
    State state_=State::Idle;
    Phase phase_=Phase::Select;
    std::unique_ptr<CopySource> source_;
    std::deque<Task> queue_;
    std::vector<unsigned char> buffer_;
    std::FILE* dst_=nullptr,*verify_=nullptr;
    Task current_;
    std::string final_,stage_,message_,currentName_;
    std::uint64_t bytes_=0,verified_=0,remaining_=0;
    unsigned nodes_=0,files_=0;
    unsigned long inputCrc_=0,outputCrc_=0;
};
}

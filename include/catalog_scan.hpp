#pragma once
#include "ultra_core.hpp"
#include <dirent.h>
#include <vector>
namespace ultra {
// Cooperative scanner: each pump is bounded by the number of filesystem steps,
// not elapsed wall time (one filesystem call can still block on slow storage).
class DirectoryScanJob {
public:
    DirectoryScanJob()=default;
    ~DirectoryScanJob(){cancel();}
    DirectoryScanJob(const DirectoryScanJob&)=delete;
    DirectoryScanJob& operator=(const DirectoryScanJob&)=delete;
    void start(const std::string& root,const std::vector<std::string>& extensions,unsigned depth);
    bool pump(unsigned budget=4);
    void cancel();
    bool active()const{return active_;}
    unsigned visited()const{return visited_;}
    const ScanResult& result()const{return result_;}
    ScanResult take();
    static constexpr unsigned MaxVisited=8192,MaxDepth=4;
private:
    struct Frame{DIR* dir=nullptr;std::string path;unsigned depth=0;};
    std::vector<Frame> stack_;
    std::vector<std::string> extensions_;
    ScanResult result_;
    bool active_=false;
    unsigned visited_=0;
    void finish();
};
// Friendly name and bundle detection, matching normal /3ds/ folder layouts.
std::string homebrewDisplayName(const std::string& path);
bool isHomebrewBundle(const std::string& path,const std::string& root);
bool readHomebrewMetadata(const std::string& path,std::string& name,std::vector<std::uint16_t>& icon);
class HomebrewScanJob {
public:
    void start(const std::string& root);
    bool pump();
    void cancel();
    bool active()const{return active_;}
    std::string progress()const;
    const ScanResult& result()const{return result_;}
    std::size_t readyCount()const{return metadata_?next_:0;}
    ScanResult take();
private:
    DirectoryScanJob files_;
    ScanResult result_;
    std::size_t next_=0;
    bool active_=false,metadata_=false;
};
}

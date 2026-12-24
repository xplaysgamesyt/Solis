#include <3ds.h>
#include <citro2d.h>
#include "ultra_core.hpp"
#include "wav_player.hpp"
#include "media_format.hpp"
#include "movie_player.hpp"
#include "solis.hpp"
#include "jpeg_image.hpp"
#include "backdrop.hpp"
#include "boot.hpp"
#include "dm_sans_font.hpp"
#include "music_tags.hpp"
#include "file_tools.hpp"
#include "native_tools.hpp"
#include "catalog_scan.hpp"
#include "title_cache.hpp"
#include "installed_snapshot.hpp"
#include "scan_mailbox.hpp"
#include "camera_session.hpp"
#include "resume.hpp"
#include "volume_control.hpp"
#include "device_monitor.hpp"
#include "async_job.hpp"
#include "network.hpp"
#include "launcher_identity.hpp"
#include <set>
#include <new>
#include <zlib.h>
#include <atomic>
#include <cstdlib>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <utility>
#include <sys/stat.h>

// Decoder helpers can use a larger stack than the minimal homebrew default.
extern "C" { u32 __stacksize__=128*1024; }
namespace {
using namespace ultra;
TickCounter launchClock{};
std::atomic<unsigned> firstHomeMs{0};
struct ExactBatterySample{int level=-1;};
void readExactBattery(ExactBatterySample& result,const std::atomic<bool>& stop){
    srvSetBlockingPolicy(false);
    if(!stop.load()&&serviceAvailable("mcu::HWC")&&R_SUCCEEDED(mcuHwcInit())){
        u8 pct=0;if(!stop.load()&&R_SUCCEEDED(MCUHWC_GetBatteryLevel(&pct))&&pct<=100)result.level=pct;
        mcuHwcExit();
    }
}
bool musicFile(const std::string& path){auto ext=extension(path);return ext==".wav"||ext==".mp3";}
std::string songTime(unsigned seconds){char out[24];std::snprintf(out,sizeof out,"%u:%02u",seconds/60,seconds%60);return out;}

constexpr const char* TitleCacheDir = "sdmc:/solis/title-cache-v11";
constexpr const char* SnapshotFile = "sdmc:/solis/installed-v12.bin";
constexpr const char* ResumeEnabledFile = "sdmc:/solis/movie-resume-enabled.txt";
constexpr const char* ResumeFile = "sdmc:/solis/movie-resume.bin";
constexpr const char* ThemeFile = "sdmc:/solis/theme.txt";
constexpr const char* AliasFile = "sdmc:/ultraos/titles.tsv";
constexpr const char* FavesFile = "sdmc:/ultraos/favourites.txt";
constexpr const char* RecentFile = "sdmc:/ultraos/recent.txt";
constexpr const char* IconFile = "sdmc:/solis/iconflip.txt";
constexpr const char* AccentFile = "sdmc:/solis/accent.txt";
constexpr const char* BrightnessFile = "sdmc:/solis/brightness.txt";
constexpr const char* VolumeFile = "sdmc:/solis/volume.txt";
constexpr const char* VolumeSyncFile = "sdmc:/solis/volume-sync.txt";
constexpr const char* MotionFile = "sdmc:/solis/motion.txt";
constexpr const char* SortFile = "sdmc:/solis/sort.txt";
constexpr const char* StartupFile = "sdmc:/solis/startup-beta2.txt";
constexpr const char* LayoutFile = "sdmc:/solis/layout.txt";
constexpr const char* ClockFile = "sdmc:/solis/clock.txt";
constexpr const char* AutoNextFile = "sdmc:/solis/autonext.txt";
constexpr const char* FontFile = "sdmc:/solis/font-rc2.txt";
constexpr const char* PerformanceFile = "sdmc:/solis/performance.txt";
constexpr const char* WorkspaceFiles = "sdmc:/solis/files";
constexpr const char* StoreRoot = "sdmc:/solis/store";
constexpr const char* BackupRoot = "sdmc:/solis/backups";
constexpr const char* RetroRoot = "sdmc:/roms";
constexpr const char* RetroConfig = "sdmc:/solis/retro.tsv";
enum ToolPage {ToolHub,ToolTimer,ToolDiagnostics,ToolFiles,ToolBackups,ToolRetro,ToolStore,ToolChooseEmulator};
struct ToolItem {std::string name,detail;FileNode file;std::uint64_t title=0;};
constexpr const char* ArtworkFile = "sdmc:/solis/artwork.txt";
// Read all startup SD data off the render/input thread. Only the result
// is handed to App; the job never accesses native GPU or App state.
struct StartupPreferences {
    bool recovery=false,light=false,iconAlternate=false;
    int accent=0,volume=70,musicMode=0;
    bool sync=true,animations=true,fast=true,descending=false,startGames=false,clock24=true,resume=true,artwork=true,list=false;
    std::vector<std::string> favorites,recent;
};
void readStartupPreferences(StartupPreferences& p,const std::atomic<bool>& stop){
    TickCounter prefsClock{};osTickCounterStart(&prefsClock);
    p.recovery=startBootLog();
    if(stop.load())return;
    char timing[104];
    std::snprintf(timing,sizeof timing,"First Home frame: %lu ms after app entry",static_cast<unsigned long>(firstHomeMs.load()));
    bootLog(timing);
    if(p.recovery)return;
    if(FILE* old=std::fopen(ThemeFile,"rb")){std::fclose(old);p.light=loadLightTheme(ThemeFile);}
    else p.light=loadLightTheme("sdmc:/ultraos/theme.txt");
    p.accent=loadInt(AccentFile,0,0,5);p.iconAlternate=loadLightTheme(IconFile);
    p.volume=loadInt(VolumeFile,70,0,100);p.sync=loadInt(VolumeSyncFile,1,0,1)!=0;
    if(stop.load())return;
    p.animations=loadInt(MotionFile,1,0,1)!=0;p.fast=loadInt(PerformanceFile,1,0,1)!=0;p.descending=loadInt(SortFile,0,0,1)!=0;
    p.startGames=loadInt(StartupFile,0,0,1)!=0;p.clock24=loadInt(ClockFile,1,0,1)!=0;
    p.resume=loadInt(ResumeEnabledFile,1,0,1)!=0;p.musicMode=loadInt(AutoNextFile,0,0,3);
    p.artwork=loadInt(ArtworkFile,1,0,1)!=0;p.list=loadInt(LayoutFile,0,0,1)!=0;
    if(stop.load())return;
    p.favorites=loadKeys(FavesFile);p.recent=loadKeys(RecentFile);
    if(!stop.load()){
        osTickCounterUpdate(&prefsClock);
        std::snprintf(timing,sizeof timing,"Background startup reads: %lu ms",static_cast<unsigned long>(std::max(0.0,static_cast<double>(osTickCounterRead(&prefsClock)))));
        bootLog(timing);
    }
}
struct StandardBatterySample{int level=-1;bool charging=false;};
void readStandardBattery(StandardBatterySample& p,const std::atomic<bool>& stop){
    srvSetBlockingPolicy(false);
    if(stop.load()||!serviceAvailable("ptm:u")||R_FAILED(ptmuInit()))return;
    u8 n=0,c=0;
    if(!stop.load()&&R_SUCCEEDED(PTMU_GetBatteryLevel(&n)))p.level=batteryEstimate(n);
    if(!stop.load()&&R_SUCCEEDED(PTMU_GetBatteryChargeState(&c)))p.charging=c!=0;
    ptmuExit();
}
constexpr const char* GameTabs[]={"Installed","Apps","Faves","Recent"};
constexpr const char* MusicModes[]={"Stop at end","Play next","Repeat track","Shuffle"};
constexpr const char* AccentNames[]={"Mint","Azure","Amber","Plum","Aurora","Solar"};
constexpr int Visible = 4;
constexpr std::array<const char*,4> Pages={"Home","Games","Media","Settings"};
constexpr std::array<const char*,3> MediaNames={"Movies","Music","Photos"};
constexpr std::array<const char*,3> MediaDirs={"sdmc:/ultraos/media/movies","sdmc:/ultraos/media/music","sdmc:/ultraos/media/photos"};

u32 rgb(unsigned r,unsigned g,unsigned b,unsigned a=255) { return C2D_Color32(r,g,b,a); }
struct Palette {
    u32 bg,panel,raised,ink,muted,accent,accentInk,border,hero,heroInk,good;
};
Palette basePalette(bool light) {
    // Neutral porcelain / graphite with a focused accent, consistent
    // contrast across library, controls, media and tools.
    if(light) return {rgb(243,245,248),rgb(255,255,255),rgb(229,234,242),rgb(25,31,43),rgb(83,95,113),rgb(20,113,99),rgb(255,255,255),rgb(218,225,235),rgb(215,237,231),rgb(25,31,43),rgb(20,113,99)};
    return {rgb(17,20,27),rgb(31,36,47),rgb(44,51,65),rgb(246,248,255),rgb(167,178,197),rgb(126,224,202),rgb(12,39,34),rgb(54,63,79),rgb(30,67,65),rgb(246,248,255),rgb(126,224,202)};
}
Palette palette(bool light,int accent=0) {
    auto p=basePalette(light);
    if(accent==1) {p.accent=light?rgb(32,94,152):rgb(142,196,255);p.hero=light?rgb(192,219,241):rgb(36,59,80);}
    if(accent==2) {p.accent=light?rgb(131,78,23):rgb(255,196,113);p.hero=light?rgb(240,219,179):rgb(78,57,38);}
    if(accent==3) {p.accent=light?rgb(125,69,137):rgb(224,169,231);p.hero=light?rgb(231,210,234):rgb(66,47,75);}
    if(accent==4) {p.accent=light?rgb(71,73,158):rgb(183,180,255);p.hero=light?rgb(220,219,246):rgb(54,52,84);}
    if(accent==5) {p.accent=light?rgb(151,75,37):rgb(250,176,132);p.hero=light?rgb(245,214,188):rgb(81,52,40);}
    if(light)p.accentInk=rgb(255,255,255);
    return p;
}
std::string gameKey(const Entry& e) {return e.titleId ? "I:"+std::to_string(e.mediaType)+":"+e.path : "H:"+e.path;}
bool readInstalledMetadata(FS_MediaType media,u64 id,std::string& name,std::vector<std::uint16_t>& iconData) {
    // Filesystem binary paths for a title's read-only ExeFS icon. No contents or saves are written.
    std::array<u32,4> titlePath={static_cast<u32>(id),static_cast<u32>(id>>32),static_cast<u32>(media),0};
    std::array<u32,5> iconPath={0,0,2,0x6e6f6369,0};
    FS_Path archive={PATH_BINARY,sizeof(titlePath),titlePath.data()}, file={PATH_BINARY,sizeof(iconPath),iconPath.data()};
    Handle h=0;if(R_FAILED(FSUSER_OpenFileDirectly(&h,ARCHIVE_SAVEDATA_AND_CONTENT,archive,file,FS_OPEN_READ,0)))return false;
    std::vector<unsigned char> data(SmdhBytes);u32 bytes=0;
    bool ok=R_SUCCEEDED(FSFILE_Read(h,&bytes,0,data.data(),data.size()))&&bytes==data.size()&&parseSmdh(data.data(),data.size(),name,iconData);
    FSFILE_Close(h);return ok;
}
struct GpuImage {
    C3D_Tex tex{}; Tex3DS_SubTexture sub{}; bool ready=false;
    bool init(unsigned tw,unsigned th,unsigned w,unsigned h) {
        if(ready)return true;
        if(!C3D_TexInit(&tex,tw,th,GPU_RGB565))return false;
        C3D_TexSetFilter(&tex,GPU_LINEAR,GPU_LINEAR);C3D_TexSetWrap(&tex,GPU_CLAMP_TO_EDGE,GPU_CLAMP_TO_EDGE);
        sub={static_cast<u16>(w),static_cast<u16>(h),0.f,1.f,float(w)/tw,1.f-float(h)/th};ready=true;return true;
    }
    void upload(const void* data){if(ready){C3D_TexUpload(&tex,data);C3D_TexFlush(&tex);}}
    void draw(float x,float y,float w,float h){if(ready)C2D_DrawImageAt({&tex,&sub},x,y,0.5f,nullptr,w/sub.width,h/sub.height);}
    void release(){if(ready){C3D_TexDelete(&tex);ready=false;}}
};
struct Catalog { std::vector<Entry> installed, homebrew; bool am=false, partial=false, sd=false; };
std::map<std::string,std::string> aliases() {
    std::map<std::string,std::string> result;
    FILE* f=std::fopen(AliasFile,"rb"); if(!f) return result;
    char line[256];
    unsigned lines=0;
    while (lines++<1024 && result.size()<MAX_FILES && std::fgets(line,sizeof line,f)) {
        char* sep=std::strchr(line,'\t'); if (!sep) continue;
        *sep++='\0';
        if(std::strlen(line)!=16 || std::strspn(line,"0123456789ABCDEFabcdef")!=16) continue;
        sep[std::strcspn(sep,"\r\n")]='\0'; if(!*sep) continue;
        std::string id=line; for(char& c:id) if(c>='a'&&c<='f') c=static_cast<char>(c-'a'+'A');
        result[id]=uiText(sep,100);
    }
    std::fclose(f); return result;
}
// The scan state machine is executed exclusively by the installed worker.
class InstalledScanJob {
    enum class Phase{Idle,Open,Count,List,Metadata};
    Phase phase_=Phase::Idle;
    bool opened_=false,forceMetadata_=false,cacheReady_=false;
    Catalog result_;
    unsigned cacheHits_=0;
    std::map<std::string,std::string> names_;
    std::vector<u64> ids_;
    std::vector<Entry> updates_;
    bool idUpdate_=false;
    std::size_t next_=0;
    unsigned mediaIndex_=0;u32 count_=0;
    FS_MediaType media()const{return mediaIndex_==0?MEDIATYPE_SD:MEDIATYPE_NAND;}
    void finish(){if(opened_){amExit();opened_=false;}sortEntries(result_.installed);phase_=Phase::Idle;}
    void advanceMedia(){ids_.clear();if(++mediaIndex_>=2){next_=0;phase_=Phase::Metadata;}else phase_=Phase::Count;}
public:
    ~InstalledScanJob(){cancel();}
    bool active()const{return phase_!=Phase::Idle;}
    void cancel(){if(opened_){amExit();opened_=false;}phase_=Phase::Idle;ids_.clear();names_.clear();updates_.clear();}
    void start(bool fullRefresh=false){cancel();result_={};next_=0;mediaIndex_=0;count_=0;cacheHits_=0;forceMetadata_=fullRefresh;cacheReady_=false;phase_=Phase::Open;}
    const Catalog& result()const{return result_;}
    unsigned cacheHits()const{return cacheHits_;}
    std::string progress()const{
        if(phase_==Phase::Metadata)return "Artwork and names "+std::to_string(next_)+"/"+std::to_string(result_.installed.size());
        if(phase_==Phase::Open)return "Connecting to title service";
        return mediaIndex_==0?"Checking SD titles":"Checking system titles";
    }
    std::vector<Entry> takeUpdates(bool& ids){ids=idUpdate_;idUpdate_=false;std::vector<Entry> out;out.swap(updates_);return out;}
    bool pump(){
        if(!active())return false;
        if(phase_==Phase::Open){
            // Do not wait for service registration. An unavailable port is a
            // recoverable catalog problem, never a reason to block the UI.
            if(!serviceAvailable("am:net")&&!serviceAvailable("am:u")&&!serviceAvailable("am:sys")){result_.partial=true;finish();return false;}
            srvSetBlockingPolicy(false);
            if(R_FAILED(amInit())){result_.partial=true;finish();return false;}
            opened_=true;names_=aliases();cacheReady_=ensureDirectory(TitleCacheDir);phase_=Phase::Count;return true;
        }
        if(phase_==Phase::Count){
            count_=0;if(R_FAILED(AM_GetTitleCount(media(),&count_))){result_.partial=true;advanceMedia();return active();}
            if(count_>2048){count_=2048;result_.partial=true;}
            if(!count_){result_.am=true;advanceMedia();return active();}
            phase_=Phase::List;return true;
        }
        if(phase_==Phase::List){
            ids_.resize(count_);u32 received=0;
            if(R_FAILED(AM_GetTitleList(&received,media(),count_,ids_.data()))){result_.partial=true;advanceMedia();return active();}
            ids_.resize(std::min(count_,received));
            std::sort(ids_.begin(),ids_.end());ids_.erase(std::unique(ids_.begin(),ids_.end()),ids_.end());
            for(auto id:ids_){
                if(isSolisTitle(id)||!validInstalledKey(id,static_cast<unsigned>(media())))continue;
                if(result_.installed.size()>=MAX_FILES){result_.partial=true;break;}
                auto e=makeInstalledEntry(id,static_cast<unsigned>(media()),"");
                auto name=names_.find(e.path);if(name!=names_.end())e.name=name->second;
                result_.installed.push_back(e);updates_.push_back(std::move(e));
            }
            idUpdate_=true;result_.am=true;advanceMedia();return true;
        }
        if(next_>=result_.installed.size()){finish();return false;}
        auto& e=result_.installed[next_++];auto m=static_cast<FS_MediaType>(e.mediaType);
        const auto id=e.titleId;auto it=names_.find(e.path);std::string metadataName;
        if((id>>32)==0x00040000){
            auto cache=titleCachePath(TitleCacheDir,e.mediaType,id);
            if(cacheReady_&&!forceMetadata_&&loadTitleMetadata(cache,metadataName,e.icon))++cacheHits_;
            else if(readInstalledMetadata(m,id,metadataName,e.icon)&&cacheReady_&&!metadataName.empty())saveTitleMetadata(cache,metadataName,e.icon);
        }
        char product[17]{};
        if(it==names_.end()&&metadataName.empty()&&R_FAILED(AM_GetTitleProductCode(m,id,product)))product[0]='\0';
        product[16]='\0';
        e.name=it!=names_.end()?it->second:!metadataName.empty()?metadataName:(product[0]?uiText(product,16):e.name);
        updates_.push_back(e);return true;
    }
    Catalog take(){cancel();return std::move(result_);}
};

// Packets have no native handles or UI pointers. The worker owns AM/FS calls,
// and transfers only immutable/moved data through a bounded SPSC mailbox.
struct InstalledPacket {
    enum Kind{Snapshot,Ids,Metadata,Progress,Finished} kind=Progress;
    std::vector<Entry> entries;
    std::string progress;
    bool am=false,partial=false;
    unsigned hits=0;
};
class InstalledWorker {
    struct State {
        std::atomic<bool> stop{false};
        std::atomic<bool> done{false};
        ScanMailbox<InstalledPacket,8> mailbox;
        bool force=false;
    };
    State* state_=nullptr;
    Thread thread_=nullptr;
    static bool send(State& state,InstalledPacket packet){
        while(!state.stop.load(std::memory_order_acquire)){
            if(state.mailbox.push(packet))return true;
            svcSleepThread(2*1000*1000LL);
        }
        return false;
    }
    static void migrateSavedView(State& state){
        // 1.1 had individual .slt cache files. They are useful for browsing,
        // but explicitly do not establish that a title is still installed.
        DIR* dir=opendir(TitleCacheDir);if(!dir)return;
        unsigned inspected=0,accepted=0;InstalledPacket packet;packet.kind=InstalledPacket::Snapshot;
        while(!state.stop.load(std::memory_order_acquire)&&inspected++<1024&&accepted<MAX_FILES){
            auto* item=readdir(dir);if(!item)break;
            std::string leaf=item->d_name;
            if(leaf.size()!=22||(leaf[0]!='0'&&leaf[0]!='1')||leaf[1]!='-'||leaf.substr(18)!=".slt"||std::strspn(leaf.c_str()+2,"0123456789ABCDEFabcdef")!=16)continue;
            unsigned media=leaf[0]-'0';std::uint64_t id=std::strtoull(leaf.substr(2,16).c_str(),nullptr,16);
            if(isSolisTitle(id)||!validInstalledKey(id,media))continue;
            std::string name;std::vector<std::uint16_t> icon;
            if(!loadTitleMetadata(std::string(TitleCacheDir)+"/"+leaf,name,icon))continue;
            auto e=makeInstalledEntry(id,media,name);e.icon=std::move(icon);packet.entries.push_back(std::move(e));++accepted;
            if(accepted==1||packet.entries.size()>=8){
                if(!send(state,std::move(packet)))break;
                packet={};packet.kind=InstalledPacket::Snapshot;
            }
        }
        closedir(dir);
        if(!packet.entries.empty())send(state,std::move(packet));
    }
    static void run(void* data){
        auto& state=*static_cast<State*>(data);
        std::vector<Entry> saved;
        if(!state.force){
            if(loadInstalledSnapshot(SnapshotFile,saved)){
                if(!saved.empty()){InstalledPacket p;p.kind=InstalledPacket::Snapshot;p.entries=std::move(saved);send(state,std::move(p));}
            }else migrateSavedView(state);
        }
        InstalledScanJob job;
        if(!state.stop.load(std::memory_order_acquire)){
            job.start(state.force);
            InstalledPacket start;start.progress=job.progress();send(state,std::move(start));
            while(job.active()&&!state.stop.load(std::memory_order_acquire)){
                job.pump();bool ids=false;auto entries=job.takeUpdates(ids);
                if(!entries.empty()){
                    InstalledPacket p;p.kind=ids?InstalledPacket::Ids:InstalledPacket::Metadata;p.entries=std::move(entries);p.progress=job.progress();
                    if(!send(state,std::move(p)))break;
                }else if(job.active()){
                    InstalledPacket p;p.progress=job.progress();if(!send(state,std::move(p)))break;
                }
                // Cooperate with the low-clock original 2DS and audio thread.
                svcSleepThread(1*1000*1000LL);
            }
            if(!state.stop.load(std::memory_order_acquire)){
                auto hits=job.cacheHits();auto result=job.take();
                // Saved view is never authoritative for launch. Write only a
                // complete successful enumeration, and do so off the UI thread.
                InstalledPacket finish;finish.kind=InstalledPacket::Finished;finish.am=result.am;finish.partial=result.partial;finish.hits=hits;
                if(send(state,std::move(finish))&&!state.stop.load(std::memory_order_acquire)&&result.am&&!result.partial)
                    saveInstalledSnapshot(SnapshotFile,result.installed);
            }
        }
        job.cancel();state.done.store(true,std::memory_order_release);
    }
public:
    bool busy()const{return thread_!=nullptr;}
    bool begin(bool force){
        if(thread_)return false;
        state_=new(std::nothrow) State;if(!state_)return false;state_->force=force;
        thread_=threadCreate(run,state_,64*1024,0x32,-2,false);
        if(!thread_){delete state_;state_=nullptr;return false;}return true;
    }
    bool pop(InstalledPacket& out){return state_&&state_->mailbox.pop(out);}
    void cancel(){if(state_)state_->stop.store(true,std::memory_order_release);}
    bool finished()const{return state_&&state_->done.load(std::memory_order_acquire);}
    bool reap(){
        if(!thread_||!finished()||R_FAILED(threadJoin(thread_,0)))return false;
        threadFree(thread_);thread_=nullptr;delete state_;state_=nullptr;return true;
    }
    bool shutdown(){
        if(!thread_)return true;
        cancel();
        bool stopped=R_SUCCEEDED(threadJoin(thread_,150*1000*1000LL));
        if(stopped){threadFree(thread_);delete state_;}
        else {
            // A native IPC may be stuck. Do not free its state or wait forever.
            // Detached state lives until process termination, never touches App.
            threadDetach(thread_);
        }
        thread_=nullptr;state_=nullptr;return stopped;
    }
    ~InstalledWorker(){shutdown();}
};

class App {
    C3D_RenderTarget* top_=nullptr;
    C3D_RenderTarget* bottom_=nullptr;
    C2D_TextBuf text_=nullptr;
    C2D_Font modernFont_=nullptr;bool useModernFont_=false;
    C2D_TextBuf fontPreviewText_=nullptr;C2D_Text fontPreviewSample_{};
    bool fontTrial_=false,fontTrialSubmitted_=false,fontApplyPending_=false;
    struct CachedText { C2D_Text text{}; float width=0,height=0; };
    std::map<std::string,CachedText> textCache_;
    std::size_t cachedGlyphs_=0;
    bool dirty_=true, topDirty_=false, bottomDirty_=false;
    bool gamesLoaded_=false,appsLoaded_=false,forceTitleRefresh_=false,discardInstalled_=false;
    std::size_t publishedApps_=0;
    std::set<std::string> verifiedTitles_;
    std::string installedProgress_="Ready to check titles";
    bool installedViewDirty_=false,recentDirty_=false,favoritesDirty_=false;
    double installedElapsed_=0;
    unsigned lastCacheHits_=0;
    InstalledWorker installedWorker_;HomebrewScanJob appsScan_;
    std::array<DirectoryScanJob,3> mediaScanJobs_;
    unsigned startedScans_=0,scanProgressTick_=0;
    std::array<bool,3> mediaLoaded_{};
    // Bit 0 = installed titles; bits 1..3 = media; bit 4 = homebrew apps.
    unsigned pendingScans_=0;
    aptHookCookie hook_{};
    Palette p_=palette(false,0);
    Page page_=Page::Home;
    int home_=0, gameTab_=0, mediaTab_=0, settings_=0, accent_=0;
    bool light_=false, running_=true, iconAlternate_=false;
    bool lcd_=false,batteryExact_=false,animations_=true,artwork_=true;
    int batteryPoll_=0,exactLevel_=-1,exactAge_=0,standardPoll_=0,statusTicks_=0,standardLevel_=-1,standardAge_=0;
    bool standardCharging_=false;
    AsyncJob<StandardBatterySample> standardBattery_;
    AsyncJob<ExactBatterySample> exactBattery_;
    AsyncJob<StartupPreferences> startup_;
    bool startupPending_=true,userInputSeen_=false;
    bool safeMode_=false,listLayout_=false,tools_=false,lowPower_=true;int scanWait_=-1,toolTab_=ToolHub;
    int toolWait_=-2,hubSelection_=0,transferRefresh_=0,transferWait_=-2;bool toolLoading_=false;
    std::vector<ToolItem> toolItems_;Cursor toolCursor_;
    std::string filePath_,fileRoot_,toolMessage_,toolConfirm_,retroRom_,retroSystem_,retroEmulator_,retroRestorePath_;
    FileNode clipboard_;bool clipboardSet_=false;
    CopyJob transfer_;bool transferWasStore_=false;
    SessionTimer timerTool_;
    bool sortDescending_=false,clock24_=true,startGames_=false;
    int musicMode_=0;
    int brightness_=0,settingsGroup_=-1;
    MediaVolume volume_;
    DeviceMonitor device_;
    bool volumePolling_=false;
    unsigned volumeRevision_=0;
    double volumeFreshMs_=0;
    int consoleModel_=-2;

    unsigned wifi_=0;
    bool storageKnown_=false;
    std::uint64_t totalStorage_=0,freeStorage_=0;
    std::string search_,heroKey_;
    struct HeroPixels {std::string key,path;std::vector<unsigned char> cover,backdrop;bool legacyAspect=false;unsigned generation=0;};
    std::deque<HeroPixels> heroCache_;
    HeroPixels heroPending_;
    AsyncJob<HeroPixels> heroJob_;
    unsigned heroGeneration_=0;
    bool heroLegacyAspect_=false;
    struct ThumbPixels{std::string key;std::vector<std::uint16_t> pixels;};
    std::deque<ThumbPixels> thumbCache_;
    std::deque<std::pair<std::string,std::string>> thumbJobs_;
    double navigationIdleMs_=0;

    GpuImage coverTexture_,backdropTexture_,wideBackdropTexture_,jpegPhotoTexture_;
    bool coverReady_=false,backdropReady_=false,wideBackdropReady_=false;
    bool jpegPhoto_=false;
    int musicIndex_=-1;unsigned musicSecond_=0;
    GpuImage albumTexture_;bool albumReady_=false;MusicTags musicTags_;
    int battery_=-1; bool charging_=false;
    std::string clock_="--:--", message_;
    std::time_t lastClock_=-1;
    double statusElapsed_=1000;
    Motion homeFocus_, intro_, gamePulse_;
    Catalog games_;
    std::vector<Entry> gameView_;
    std::map<std::string,std::vector<std::uint16_t>> gameIconPixels_;
    std::vector<std::string> favorites_,recent_;
    std::array<GpuImage,GridCount+1> gameTextures_{};
    std::array<std::string,GridCount+1> textureKeys_{};
    std::array<bool,GridCount+1> textureValid_{};
    bool launchPending_=false;
    u64 launchTarget_=0;u8 launchMedia_=0;
    std::string launchKey_;
    int viewer_=0; // 1 movie, 2 photo
    GpuImage mediaTexture_,mp4Texture_,mp4SharpTexture_;
    unsigned viewerSecond_=0;
    MoviePlayer movie_;
    std::vector<unsigned char> photo_;
    bool viewerImageDirty_=false;
    std::string viewerName_,viewerPath_;
    std::array<ScanResult,3> media_{};
    Cursor gamesCursor_, mediaCursor_;
    WavPlayer audio_;
    CameraSession camera_;
    GpuImage cameraTexture_;
    bool cameraOpen_=false,cameraStartPending_=false,cameraFront_=false,cameraGrid_=false,cameraPreferVga_=true;
    bool cameraHaveFrame_=false,cameraImageDirty_=false,cameraSaving_=false,cameraRecovering_=true;
    int cameraDelay_=0;double cameraCountdown_=0;
    unsigned cameraWidth_=0,cameraHeight_=0;
    std::vector<std::uint16_t> cameraPreview_;
    std::string cameraStatus_,cameraLastPath_,cameraGalleryTarget_;
    bool quick_=false,wifiOpen_=false,powerOpen_=false;
    bool wifiConnecting_=false,shutdownRequested_=false,shutdownClean_=false;
    int wifiSelection_=0,powerSelection_=0;
    double wifiRefresh_=0;
    NetworkReport network_;
    AsyncJob<NetworkReport> wifiJob_;
    int quickSelection_=QuickBrightness;
    MovieBookmark movieBookmark_;
    bool resumedMovie_=false,resumeEnabled_=true;



    void rect(float x,float y,float w,float h,u32 c) { if(w>0 && h>0) C2D_DrawRectSolid(x,y,0.5f,w,h,c); }
    void circle(float x,float y,float r,u32 c) { C2D_DrawCircleSolid(x,y,0.5f,r,c); }
    const CachedText* cachedText(const std::string& value) {
        auto key=uiText(value,100);if(key.empty())return nullptr;
        auto it=textCache_.find(key);
        if(it==textCache_.end()){
            if(cachedGlyphs_+key.size()>4096)return nullptr;
            CachedText entry;
            C2D_TextFontParse(&entry.text,useModernFont_?modernFont_:nullptr,text_,key.c_str());
            C2D_TextOptimize(&entry.text);
            C2D_TextGetDimensions(&entry.text,1,1,&entry.width,&entry.height);
            cachedGlyphs_+=key.size();it=textCache_.emplace(std::move(key),entry).first;
        }
        return &it->second;
    }
    void label(float x,float y,const std::string& value,float scale,u32 c,float maxWidth=0){
        auto* entry=cachedText(value);if(!entry)return;
        if(maxWidth>0&&entry->width*scale>maxWidth)scale=maxWidth/entry->width;
        C2D_DrawText(&entry->text,C2D_WithColor,x,y,0.5f,scale,scale,c);
    }
    // Real font measurements, not estimated character counts. Use the same
    // rectangle for rendering and hit-testing all action buttons.
    void centered(float x,float y,float w,float h,const std::string& value,float scale,u32 c,float pad=3.f){
        auto* entry=cachedText(value);if(!entry)return;
        auto place=fitTextInBox(x,y,w,h,entry->width,entry->height,scale,pad);
        if(place.scale>0)C2D_DrawText(&entry->text,C2D_WithColor,place.x,place.y,0.5f,place.scale,place.scale,c);
    }
    void button(float x,float y,float w,float h,const std::string& value,float scale,u32 bg,u32 ink){
        box(x,y,w,h,bg);centered(x,y,w,h,value,scale,ink);
    }
    bool motion()const{return animations_&&!lowPower_;}
    void clearTextCache(){textCache_.clear();C2D_TextBufClear(text_);cachedGlyphs_=0;dirty_=true;}
    void loadModernFont(){
        if(modernFont_)return;
        std::vector<unsigned char> data(FontRawSize);
        uLongf bytes=data.size();
        if(uncompress(data.data(),&bytes,FontCompressed,sizeof FontCompressed)==Z_OK&&bytes==FontRawSize){
            modernFont_=C2D_FontLoadFromMem(data.data(),data.size());
            if(modernFont_){clearTextCache();bootLog("DM Sans candidate loaded");}
        }
    }
    void resetTypeface(bool persist=true) {
        useModernFont_=false;fontTrial_=false;fontTrialSubmitted_=false;fontApplyPending_=false;clearTextCache();
        if(persist)saveInt(FontFile,0);
        message_="System typeface enabled.";
    }
    void toggleTypeface(){
        if(useModernFont_){resetTypeface();return;}
        // Keep all UI text in the known-good system typeface until the
        // user explicitly confirms a separately drawn, readable sample.
        bootGuard("Loading optional DM Sans candidate");
        loadModernFont();
        if(modernFont_&&!fontPreviewText_){
            fontPreviewText_=C2D_TextBufNew(128);
            if(fontPreviewText_){
                C2D_TextFontParse(&fontPreviewSample_,modernFont_,fontPreviewText_,
                    "Solis 0123456789\nHome Games Music\nAbgjpqy RST");
                C2D_TextOptimize(&fontPreviewSample_);
            }
        }
        if(!modernFont_||!fontPreviewText_){resetTypeface();bootComplete("Optional font unavailable");message_="Modern font unavailable; using System.";return;}
        fontTrial_=true;fontTrialSubmitted_=false;dirty_=true;
    }
    void finishFontTrial(bool accept){
        if(!fontTrial_||(!fontTrialSubmitted_&&accept))return;
        if(!accept){resetTypeface();return;}
        bootGuard("Applying confirmed font");fontApplyPending_=true;
        fontTrial_=false;fontTrialSubmitted_=false;useModernFont_=true;clearTextCache();
        message_=saveInt(FontFile,1)?"DM Sans enabled. SELECT + X resets font.":"DM Sans enabled for this session.";
    }
    void topFontTrial(){
        label(14,44,"Typeface preview",0.76f,p_.ink,372);
        box(12,82,376,126,p_.panel);
        label(22,89,"DM Sans candidate",0.44f,p_.muted,350);
        float w=0,h=0;C2D_TextGetDimensions(&fontPreviewSample_,1,1,&w,&h);
        auto place=fitTextInBox(18,109,364,91,w,h,0.68f,3.f);
        if(place.scale>0)C2D_DrawText(&fontPreviewSample_,C2D_WithColor,place.x,place.y,0.5f,place.scale,place.scale,p_.ink);
        label(13,221,"The controls below use the System font.",0.43f,p_.muted,374);
    }
    void bottomFontTrial(){
        centered(8,15,304,33,"Is the sample upright?",0.68f,p_.ink);
        centered(8,57,304,28,"Only enable it if the letters are readable.",0.46f,p_.muted,2.f);
        button(8,103,304,47,"A  Use DM Sans",0.57f,p_.accent,p_.accentInk);
        button(8,157,304,48,"B  Keep System",0.57f,p_.panel,p_.ink);
        centered(8,213,304,20,"Hold X on launch to reset the typeface.",0.39f,p_.muted,1.f);
    }
    void box(float x,float y,float w,float h,u32 c) {
        float r=std::min(5.f,std::min(w,h)/2);
        if(r<2){rect(x,y,w,h,c);return;}
        rect(x+r,y,w-2*r,h,c);rect(x,y+r,w,h-2*r,c);
        rect(x+2,y+2,w-4,h-4,c);
        // Keep GPU object count low while giving cards softened corners.
    }
    void rounded(float x,float y,float w,float h,float r,u32 c){
        r=std::min(r,std::min(w,h)/2);
        if(r<1){rect(x,y,w,h,c);return;}
        rect(x+r,y,w-2*r,h,c);rect(x,y+r,w,h-2*r,c);
        circle(x+r,y+r,r,c);circle(x+w-r,y+r,r,c);
        circle(x+r,y+h-r,r,c);circle(x+w-r,y+h-r,r,c);
    }
    u32 tileShadow()const{return light_?rgb(219,225,235):rgb(11,14,20);}
    u32 categoryColor(int i)const{
        static constexpr unsigned colors[8][3]={{36,130,113},{64,112,186},{181,73,109},{68,79,99},{120,87,190},{168,115,40},{45,125,155},{162,60,67}};
        return rgb(colors[i][0],colors[i][1],colors[i][2]);
    }
    void tile(float x,float y,float w,float h,bool selected,float radius=8){
        rounded(x,y+2,w,h,radius,tileShadow());
        rounded(x,y,w,h,radius,selected?p_.accent:p_.border);
        rounded(x+1.5f,y+1.5f,w-3,h-3,std::max(2.f,radius-1.5f),selected?p_.raised:p_.panel);
    }
    void moon(float x,float y,float size,u32 c,u32 cut){
        circle(x+size*.5f,y+size*.5f,size*.40f,c);
        circle(x+size*.67f,y+size*.34f,size*.38f,cut);
    }
    void pill(float x,float y,float w,float h,u32 bg){
        float r=h/2;rect(x+r,y,w-2*r,h,bg);circle(x+r,y+r,r,bg);circle(x+w-r,y+r,r,bg);
    }
    void gradient(float x,float y,float w,float h,u32 a,u32 b,u32 c,u32 d){C2D_DrawRectangle(x,y,0.5f,w,h,a,b,c,d);}
    void sun(float x,float y,float size,u32 c){
        circle(x+size/2,y+size/2,size*.31f,c);
        for(int i=0;i<8;i++){float angle=i*0.785398163f;float rx=x+size/2+std::cos(angle)*size*.47f,ry=y+size/2+std::sin(angle)*size*.47f;circle(rx,ry,size*.055f,c);}
    }
    void icon(int kind,float x,float y,float s,u32 c,u32 cut) {
        (void)cut;
        // A consistent stroke-based icon set: matching optical size and weight.
        auto l=[&](float a,float b,float d,float e){C2D_DrawLine(x+a*s,y+b*s,c,x+d*s,y+e*s,c,std::max(1.2f,s*.068f),0.5f);};
        auto o=[&](float a,float b,float r){circle(x+a*s,y+b*s,r*s,c);};
        auto outline=[&](float a,float b,float w,float h){l(a,b,a+w,b);l(a+w,b,a+w,b+h);l(a+w,b+h,a,b+h);l(a,b+h,a,b);};
        if(kind==0){l(.08f,.43f,.50f,.10f);l(.50f,.10f,.92f,.43f);l(.20f,.34f,.20f,.85f);l(.80f,.34f,.80f,.85f);l(.20f,.85f,.42f,.85f);l(.58f,.85f,.80f,.85f);l(.42f,.85f,.42f,.58f);l(.42f,.58f,.58f,.58f);l(.58f,.58f,.58f,.85f);}
        else if(kind==1){for(int iy=0;iy<2;iy++)for(int ix=0;ix<2;ix++)outline(.13f+ix*.45f,.13f+iy*.45f,.29f,.29f);}
        else if(kind==2){outline(.10f,.17f,.80f,.66f);l(.40f,.32f,.68f,.50f);l(.68f,.50f,.40f,.68f);l(.40f,.68f,.40f,.32f);}
        else if(kind==4){l(.43f,.69f,.43f,.18f);l(.43f,.18f,.79f,.10f);l(.79f,.10f,.79f,.62f);o(.31f,.71f,.14f);o(.67f,.64f,.14f);}
        else if(kind==5){outline(.10f,.29f,.80f,.58f);l(.23f,.29f,.36f,.15f);l(.36f,.15f,.64f,.15f);l(.64f,.15f,.77f,.29f);o(.50f,.58f,.19f);circle(x+.50f*s,y+.58f*s,.115f*s,cut);o(.77f,.42f,.035f);}
        else if(kind==6){outline(.12f,.12f,.76f,.76f);o(.73f,.32f,.09f);l(.14f,.70f,.39f,.39f);l(.39f,.39f,.59f,.64f);l(.59f,.64f,.74f,.51f);l(.74f,.51f,.87f,.67f);}
        else if(kind==7){l(.08f,.31f,.29f,.19f);l(.29f,.19f,.50f,.15f);l(.50f,.15f,.71f,.19f);l(.71f,.19f,.92f,.31f);l(.24f,.49f,.50f,.37f);l(.50f,.37f,.76f,.49f);l(.38f,.64f,.50f,.58f);l(.50f,.58f,.62f,.64f);o(.50f,.80f,.065f);}
        else if(kind==8){l(.50f,.08f,.50f,.50f);for(int i=0;i<12;++i){float a=(.92f+i*.37f)-1.5708f,b=a+.37f;l(.50f+.37f*std::cos(a),.53f+.37f*std::sin(a),.50f+.37f*std::cos(b),.53f+.37f*std::sin(b));}}
        else {for(int i=0;i<3;i++){float yy=.20f+i*.30f;l(.11f,yy,.89f,yy);o(i==1?.68f:.35f,yy,.105f);}}
    }
    void status(const std::string& collection=""){
        // Compact opaque plates stay readable on every game image, in both
        // appearances. The left plate carries context, not a fictional profile.
        if(collection.empty()){
            rounded(9,8,105,25,8,p_.panel);
            sun(16,13,15,p_.accent);
            label(37,9,"solis",0.58f,p_.ink,67);
        }else{
            rounded(9,8,104,25,8,p_.panel);
            centered(9,8,104,25,collection,0.46f,p_.ink,3.f);
        }
        if(timerTool_.running()||timerTool_.finished()){
            rounded(119,8,95,25,8,p_.panel);
            centered(119,8,95,25,timerTool_.finished()?"TIMER DONE":"TIMER",0.40f,p_.accent);
        }
        rounded(226,8,165,25,8,p_.panel);
        centered(229,8,74,25,clock_,0.46f,p_.ink,1.f);
        for(unsigned i=0;i<3;i++)rect(305+i*4,25-(i+1)*4,3,(i+1)*4,i<wifi_?p_.ink:p_.border);
        // Keep the percentage inside the battery and the four segments visible.
        auto pct=battery_<0?std::string("--%"):std::string(batteryExact_?"":"~")+std::to_string(battery_)+"%";
        rounded(325,12,57,18,4,p_.muted);rounded(326,13,55,16,3,p_.panel);rect(382,17,3,7,p_.muted);
        centered(326,11,55,15,pct,0.43f,p_.ink,1.f);
        int sections=batterySections(battery_);
        for(int i=0;i<4;i++)rect(329+i*12,26,10,2,i<sections?(battery_<=20?rgb(226,104,87):p_.good):p_.border);
        if(charging_)circle(321,13,2,p_.good);
    }
    int mediaVisible()const{return mediaTab_==1?3:Visible;}
    int gameVisible()const{return listLayout_?Visible:GridCount;}
    const std::vector<Entry>& gameEntries() const { return gameView_; }
    const std::vector<Entry>& mediaEntries() const { return media_[mediaTab_].entries; }
    void rebuildGames(bool keepSelection=false) {
        std::string selectedKey;
        if(keepSelection&&!gameView_.empty()&&gamesCursor_.selected>=0&&gamesCursor_.selected<static_cast<int>(gameView_.size()))selectedKey=gameKey(gameView_[gamesCursor_.selected]);
        gameView_.clear();
        if(gameTab_==0)gameView_=games_.installed;
        else if(gameTab_==1)gameView_=games_.homebrew;
        else {
            const auto& keys=gameTab_==2?favorites_:recent_;
            for(const auto& key:keys) {
                for(const auto* items:{&games_.installed,&games_.homebrew}) {
                    auto i=std::find_if(items->begin(),items->end(),[&](const Entry& e){return gameKey(e)==key;});
                    if(i!=items->end()){gameView_.push_back(*i);break;}
                }
            }
        }
        if(!search_.empty())gameView_.erase(std::remove_if(gameView_.begin(),gameView_.end(),[&](const Entry& e){return !matchesSearch(e.name,e.path,search_);}),gameView_.end());
        if(gameTab_<2&&sortDescending_)std::reverse(gameView_.begin(),gameView_.end());
        if(!selectedKey.empty()){
            auto it=std::find_if(gameView_.begin(),gameView_.end(),[&](const Entry& e){return gameKey(e)==selectedKey;});
            if(it!=gameView_.end())gamesCursor_.select(static_cast<int>(it-gameView_.begin()),static_cast<int>(gameView_.size()),gameVisible());
        }
        gamesCursor_.clamp(static_cast<int>(gameView_.size()),gameVisible());
        if(launchPending_&&(gameView_.empty()||gameKey(gameView_[gamesCursor_.selected])!=launchKey_))launchPending_=false;
    }
    void publishAppsPartial(){
        const auto& src=appsScan_.result().entries;
        const auto available=appsScan_.readyCount();
        if(publishedApps_>=available)return;
        for(;publishedApps_<available;++publishedApps_){
            auto e=src[publishedApps_];auto key=gameKey(e);
            if(e.icon.size()==4096){gameIconPixels_[key]=std::move(e.icon);for(auto& slot:textureKeys_)if(slot==key)slot.clear();}
            games_.homebrew.push_back(std::move(e));
        }
        rebuildGames(true);dirty_=true;
    }
    void beginAppsScan(){
        games_.homebrew.clear();
        for(auto it=gameIconPixels_.begin();it!=gameIconPixels_.end();)if(it->first.rfind("H:",0)==0)it=gameIconPixels_.erase(it);else ++it;
        publishedApps_=0;appsLoaded_=false;textureKeys_={};rebuildGames(true);
    }
    void publishAppsCatalog(){
        for(auto it=gameIconPixels_.begin();it!=gameIconPixels_.end();)if(it->first.rfind("H:",0)==0)it=gameIconPixels_.erase(it);else ++it;
        auto result=appsScan_.take();games_.homebrew=std::move(result.entries);games_.sd=result.available;appsLoaded_=true;
        for(auto& e:games_.homebrew)if(e.icon.size()==4096)gameIconPixels_.emplace(gameKey(e),std::move(e.icon));
        clearArtworkCache();rebuildGames(true);
    }
    bool titleVerified(const Entry& e)const{return !e.titleId||verifiedTitles_.count(gameKey(e))!=0;}
    void applyInstalledPacket(InstalledPacket&& packet){
        if(!packet.progress.empty())installedProgress_=std::move(packet.progress);
        bool changed=false;
        if(packet.kind==InstalledPacket::Snapshot||packet.kind==InstalledPacket::Ids||packet.kind==InstalledPacket::Metadata){
            for(auto& entry:packet.entries){
                if(isSolisTitle(entry.titleId))continue;
                auto key=gameKey(entry);
                if(packet.kind!=InstalledPacket::Snapshot)verifiedTitles_.insert(key);
                auto existing=std::find_if(games_.installed.begin(),games_.installed.end(),[&](const Entry& e){return gameKey(e)==key;});
                // ID packets are authoritative about presence, but preserve
                // already available saved names/icons while metadata is read.
                if(packet.kind==InstalledPacket::Ids&&existing!=games_.installed.end())continue;
                if(packet.kind==InstalledPacket::Metadata&&existing!=games_.installed.end()&&entry.name.rfind("Title ",0)==0&&entry.icon.empty()&&existing->name.rfind("Title ",0)!=0)continue;
                if(entry.icon.size()==4096){gameIconPixels_[key]=std::move(entry.icon);for(auto& slot:textureKeys_)if(slot==key)slot.clear();}
                if(existing!=games_.installed.end())*existing=std::move(entry);
                else {
                    if(games_.installed.size()>=MAX_FILES&&packet.kind!=InstalledPacket::Snapshot){
                        auto stale=std::find_if(games_.installed.begin(),games_.installed.end(),[&](const Entry& e){return !titleVerified(e);});
                        if(stale!=games_.installed.end()){gameIconPixels_.erase(gameKey(*stale));games_.installed.erase(stale);}
                    }
                    if(games_.installed.size()<MAX_FILES)games_.installed.push_back(std::move(entry));
                }
                changed=true;
            }
        }
        if(packet.kind==InstalledPacket::Finished){
            games_.am=packet.am;games_.partial=packet.partial;gamesLoaded_=true;lastCacheHits_=packet.hits;
            // Keep a saved read-only view only if the service could not enumerate
            // any media. Otherwise remove every unverified (possibly deleted) ID.
            if(packet.am){
                for(auto it=games_.installed.begin();it!=games_.installed.end();){
                    if(!titleVerified(*it)){gameIconPixels_.erase(gameKey(*it));it=games_.installed.erase(it);}else ++it;
                }
            }
            sortEntries(games_.installed);textureKeys_={};changed=true;
            pendingScans_&=~1u;startedScans_&=~1u;
            installedProgress_=packet.am?(packet.partial?"Partial results":"Library ready"):"Title service unavailable";
            if(tools_&&toolTab_==ToolBackups)requestToolScan();
            if(page_==Page::Games&&!launchPending_)message_.clear();
        }
        if(changed)installedViewDirty_=true;
        if(page_==Page::Games||(changed&&page_==Page::Home)||tools_)dirty_=true;
    }
    void serviceInstalled(double dt){
        if(installedWorker_.busy()){
            // Read only a bounded number of packets per frame; never join or
            // wait for a title service request from the rendering/input thread.
            InstalledPacket p;unsigned budget=3;
            while(budget--&&installedWorker_.pop(p)){
                if(!discardInstalled_)applyInstalledPacket(std::move(p));
            }
            if(installedWorker_.finished()){
                while(installedWorker_.pop(p)){if(!discardInstalled_)applyInstalledPacket(std::move(p));}
                if(installedWorker_.reap())discardInstalled_=false;
            }
        }
        if(installedViewDirty_){installedViewDirty_=false;rebuildGames(true);}
        if(!startupPending_&&!installedWorker_.busy()&&navigationIdleMs_>=200){
            if(favoritesDirty_){favoritesDirty_=false;if(!saveKeys(FavesFile,favorites_)){message_="Favourite changed for this session; SD save failed.";dirty_=true;}}
            if(recentDirty_){recentDirty_=false;saveKeys(RecentFile,recent_);}
        }
        if((pendingScans_&1u)&&!(startedScans_&1u)&&installedWorker_.busy())installedProgress_="Waiting for previous title request";
        if(!startupPending_&&(pendingScans_&1u)&&!(startedScans_&1u)&&!installedWorker_.busy()&&!viewer_&&!fontTrial_&&!transfer_.active()){
            verifiedTitles_.clear();gamesLoaded_=false;installedElapsed_=0;
            installedProgress_="Reading saved library";
            if(installedWorker_.begin(forceTitleRefresh_)){startedScans_|=1u;forceTitleRefresh_=false;discardInstalled_=false;}
            else{pendingScans_&=~1u;gamesLoaded_=true;games_.partial=true;installedProgress_="Cannot start title worker";message_="Library worker unavailable. X to retry.";}
            dirty_=true;
        }
        if(pendingScans_&1u){
            auto previous=static_cast<int>(installedElapsed_/1000);
            installedElapsed_+=dt;
            if(previous!=static_cast<int>(installedElapsed_/1000)&&page_==Page::Games)topDirty_=true;
        }
    }
    bool favorite(const Entry& e)const{return std::find(favorites_.begin(),favorites_.end(),gameKey(e))!=favorites_.end();}
    void favoriteSelected() {
        if(!preferencesReady())return;
        if(gameEntries().empty())return;
        std::string key=gameKey(gameEntries()[gamesCursor_.selected]);
        bool was=std::find(favorites_.begin(),favorites_.end(),key)!=favorites_.end();
        bool on=toggleKey(favorites_,key);
        if(!on&&!was){message_="Favourite list is full or entry is invalid.";return;}
        bool deferred=installedWorker_.busy();bool saved=!deferred&&saveKeys(FavesFile,favorites_);
        favoritesDirty_=deferred;rebuildGames(true);
        message_=deferred?"Favourite changed. Saving when scan stops.":saved?(on?"Added to favourites.":"Removed from favourites."):"Changed for this session; SD save failed.";dirty_=true;
    }
    void launchSelected() {
        if(!preferencesReady())return;
        if(gameEntries().empty())return;
        const auto& e=gameEntries()[gamesCursor_.selected];
        const auto key=gameKey(e);
        if(launchPending_&&launchKey_!=key)launchPending_=false;
        if(!titleVerified(e)){message_="Saved title: waiting for system verification. Use HOME Menu if needed.";launchPending_=false;dirty_=true;return;}
        if(isSolisTitle(e.titleId)){message_="Solis is already open.";launchPending_=false;return;}
        if(!e.titleId){
            if(!homebrewLaunchContext()){message_="3DSX apps: open Homebrew Launcher first.";launchPending_=false;return;}
            if(!launchPending_){launchPending_=true;launchKey_=key;message_="Press A again to launch homebrew / B cancels.";return;}
            std::string error;
            bool ok=handoffHomebrew(e.path,"",error);
            launchPending_=false;
            if(ok){recordRecent(recent_,gameKey(e));recentDirty_=true;running_=false;}
            else message_=error;
            return;
        }
        u32 flags=envGetSystemRunFlags();
        if((flags&RUNFLAG_APTREINIT)||(flags&RUNFLAG_APTWORKAROUND)) {message_="Launch unsupported in this environment; use HOME Menu.";launchPending_=false;return;}
        if(!launchPending_){launchPending_=true;launchKey_=key;message_="Press A again to launch / B to cancel.";return;}
        if((e.titleId>>32)!=0x00040000&&(e.titleId>>32)!=0x00048004){message_="Not a user application.";launchPending_=false;return;}
        // Normal APT jump on libctru exit. There is no success return from this
        // API, so recents records requested launches, not measured play sessions.
        recordRecent(recent_,gameKey(e));recentDirty_=true;
        launchTarget_=e.titleId;launchMedia_=static_cast<u8>(e.mediaType);running_=false;
    }
    void startMediaScan(int tab){
        // Creating media folders is deferred until the relevant library opens.
        ensureDirectory(MediaDirs[tab]);
        switch(tab){
        case 0:mediaScanJobs_[0].start(MediaDirs[0],{".uvm",".mp4",".mkv",".avi",".m4v",".webm",".mov"},1);break;
        case 1:mediaScanJobs_[1].start(MediaDirs[1],{".wav",".mp3",".ogg",".flac",".m4a",".aac"},1);break;
        case 2:mediaScanJobs_[2].start(MediaDirs[2],{".uim",".jpg",".jpeg",".png",".bmp",".gif"},1);break;
        }
    }
    unsigned gameTabBits()const{return gameTab_==0?1u:gameTab_==1?16u:17u;}
    bool pageScanning()const{
        if(page_==Page::Games)return (pendingScans_&gameTabBits())!=0;
        if(page_==Page::Media)return (pendingScans_&(2u<<mediaTab_))!=0;
        return pendingScans_!=0&&page_==Page::Settings;
    }
    void queueScans(unsigned bits){
        // Repeated refresh taps don't restart a job already in progress.
        auto added=bits&~pendingScans_;pendingScans_|=bits;if(added)scanWait_=-1;dirty_=true;
    }
    void cancelScans(unsigned bits){
        bits&=pendingScans_;if(!bits)return;
        if(bits&1u){installedWorker_.cancel();discardInstalled_=true;forceTitleRefresh_=false;installedProgress_="Indexing stopped";}
        if(bits&16u)appsScan_.cancel();
        for(int i=0;i<3;i++)if(bits&(2u<<i))mediaScanJobs_[i].cancel();
        pendingScans_&=~bits;startedScans_&=~bits;scanWait_=pendingScans_?0:-1;
        message_="Scan cancelled. X to retry.";dirty_=true;
    }
    void requestGames(){launchPending_=false;queueScans(1u);} // backups use installed titles only
    void requestGameView(bool refresh=false){
        launchPending_=false;unsigned bits=gameTabBits();
        if(refresh)clearArtworkCache();
        if(refresh&&(bits&1u)&&!(pendingScans_&1u))forceTitleRefresh_=true;
        if(!refresh){if(gamesLoaded_)bits&=~1u;if(appsLoaded_)bits&=~16u;}
        if(bits)queueScans(bits);
    }
    void requestMedia(int tab){if(tab==1&&!(pendingScans_&4u))stopMusic();queueScans(2u<<tab);}
    void requestAll(){stopMusic();queueScans(31u);message_="Refreshing libraries...";}
    std::string scanProgress()const{
        if(page_==Page::Games){
            if((gameTabBits()&16u)&&(pendingScans_&16u))return (startedScans_&16u)?appsScan_.progress():"Preparing apps...";
            if(pendingScans_&1u)return installedProgress_;
        }
        if(page_==Page::Media)return "Files visited: "+std::to_string(mediaScanJobs_[mediaTab_].visited());
        return "Reading libraries...";
    }
    void scanOne(){
        // Installed-title requests are executed by serviceInstalled's worker.
        // Apps/media remain independent bounded directory jobs.
        const unsigned local=pendingScans_&~1u;if(!local)return;
        unsigned visible=page_==Page::Games?gameTabBits():page_==Page::Media?(2u<<mediaTab_):0;
        if(tools_&&toolTab_==ToolChooseEmulator)visible=16u;
        unsigned wanted=local&visible;
        unsigned bit=(wanted&16u)?16u:(wanted?(wanted&(~wanted+1u)):(local&(~local+1u)));
        if(!(startedScans_&bit)){
            bootPending(bit==16u?"Scanning homebrew apps":"Scanning media");
            startedScans_|=bit;
            if(bit==16u){beginAppsScan();appsScan_.start("sdmc:/3ds");}
            else for(int i=0;i<3;i++)if(bit==(2u<<i))startMediaScan(i);
        }
        bool active=false;
        if(bit==16u)active=appsScan_.pump();
        else for(int i=0;i<3;i++)if(bit==(2u<<i))active=mediaScanJobs_[i].pump(6);
        if(active){
            if(bit==16u&&(publishedApps_==0||appsScan_.readyCount()>=publishedApps_+4))publishAppsPartial();
            if(++scanProgressTick_>=8){scanProgressTick_=0;topDirty_=true;if(page_==Page::Games||page_==Page::Media)bottomDirty_=true;}return;
        }
        if(bit==16u){
            publishAppsCatalog();
            if(tools_&&toolTab_==ToolChooseEmulator)requestToolScan();
        }else for(int i=0;i<3;i++)if(bit==(2u<<i)){
            if(i==1&&audio_.active())stopMusic();
            media_[i]=mediaScanJobs_[i].take();mediaLoaded_[i]=true;
            if(i==2&&!cameraGalleryTarget_.empty()){
                auto it=std::find_if(media_[2].entries.begin(),media_[2].entries.end(),[&](const Entry& e){return e.path==cameraGalleryTarget_;});
                if(it!=media_[2].entries.end()&&mediaTab_==2)mediaCursor_.select(static_cast<int>(it-media_[2].entries.begin()),static_cast<int>(media_[2].entries.size()),mediaVisible());
                cameraGalleryTarget_.clear();
            }
            if(i==mediaTab_)mediaCursor_.clamp(static_cast<int>(mediaEntries().size()),mediaVisible());
        }
        pendingScans_&=~bit;startedScans_&=~bit;scanWait_=pendingScans_?0:-1;dirty_=true;
        bootComplete(bit==16u?"Homebrew catalog ready":"Media catalog ready");
        if(page_==Page::Settings&&!pendingScans_)message_="Libraries refreshed.";
        else if((visible&bit)!=0)message_.clear();
    }
    void switchPage(Page page) {
        if(page==page_) return;
        
        launchPending_=false; page_=page; intro_.snap(motion()?1.f:0.f); intro_.retarget(0.f); message_.clear(); dirty_=true;
        if(page==Page::Games) requestGameView();
        if(page==Page::Media && !mediaLoaded_[mediaTab_]) requestMedia(mediaTab_);
        if(page==Page::Settings){settingsGroup_=-1;settings_=0;}
    }
    void setGameTab(int index) { if(gameTab_!=index) { gameTab_=index; gamesCursor_={}; launchPending_=false; gamePulse_.snap(0);gamePulse_.retarget(1);rebuildGames(); requestGameView(); message_.clear(); dirty_=true; } }
    void setMediaTab(int index) {
        if(mediaTab_!=index) {
            mediaTab_=index; mediaCursor_={}; message_.clear(); dirty_=true;
            if(mediaTab_==1&&audio_.active()&&musicIndex_>=0)mediaCursor_.select(musicIndex_,media_[1].entries.size(),mediaVisible());
            if(!mediaLoaded_[mediaTab_]) requestMedia(mediaTab_);
        }
    }
#include "quick_controls_ui.inc"
#include "network_power_ui.inc"
    bool preferencesReady(){
        if(!startupPending_)return true;
        message_="Reading saved settings. Navigation is ready.";dirty_=true;return false;
    }
    void setTheme(bool light) {
        if(!preferencesReady())return;
        light_=light; p_=palette(light_,accent_);dirty_=true;
        message_=saveLightTheme(ThemeFile,light_)?"Theme saved to SD card.":"Theme changed; could not save.";
    }
    void nextAccent(){
        accent_=(accent_+1)%6;p_=palette(light_,accent_);
        bool ok=saveInt(AccentFile,accent_);
        message_=std::string(AccentNames[accent_])+(ok?" accent saved.":" accent / SD save failed.");
    }
    void toggleIconOrientation(){
        iconAlternate_=!iconAlternate_;textureKeys_={};
        bool saved=saveLightTheme(IconFile,iconAlternate_);
        message_=std::string(iconAlternate_?"Alternate icon orientation":"Corrected icon orientation")+(saved?" / saved":" / SD save failed");
    }
    void setBrightness(int level,bool persist=true){
        if(!preferencesReady())return;
        level=std::clamp(level,1,5);
        if(level==brightness_&&lcd_)return;
        if(!lcd_){
            if(!serviceAvailable("gsp::Lcd")){message_="Brightness service not registered.";dirty_=true;return;}
            bootPending("Opening brightness service");
            srvSetBlockingPolicy(false);lcd_=R_SUCCEEDED(gspLcdInit());srvSetBlockingPolicy(false);
            bootComplete(lcd_?"Brightness service opened":"Brightness service denied");
            if(!lcd_){message_="Brightness service unavailable.";dirty_=true;return;}
        }
        bootPending("Applying brightness");
        Result top=GSPLCD_SetBrightness(GSPLCD_SCREEN_TOP,level);
        Result bottom=GSPLCD_SetBrightness(GSPLCD_SCREEN_BOTTOM,level);
        bootComplete("Brightness request returned");
        if(R_FAILED(top)||R_FAILED(bottom)){message_="Brightness change unavailable in this launch context.";dirty_=true;return;}
        brightness_=level;
        if(persist)message_=saveInt(BrightnessFile,level)?"Brightness saved.":"Applied; SD save failed.";
        dirty_=true;
    }
    void refreshBattery(){
        batteryPoll_=standardPoll_=0;statusElapsed_=1000;
        message_="Automatic battery reading requested.";dirty_=true;
    }
    void refreshStorage(){
        bootPending("Checking SD capacity");
        FS_ArchiveResource res{};
        storageKnown_=R_SUCCEEDED(FSUSER_GetSdmcArchiveResource(&res))&&res.clusterSize&&res.freeClusters<=res.totalClusters;
        if(storageKnown_){totalStorage_=std::uint64_t(res.clusterSize)*res.totalClusters;freeStorage_=std::uint64_t(res.clusterSize)*res.freeClusters;}
        bootComplete("Storage check returned");
    }
    void searchGames(){
        if(!preferencesReady())return;
        SwkbdState keyboard{};char query[65]{};
        swkbdInit(&keyboard,SWKBD_TYPE_NORMAL,2,64);
        swkbdSetHintText(&keyboard,"Search games or title ID");
        swkbdSetInitialText(&keyboard,search_.c_str());
        if(swkbdInputText(&keyboard,query,sizeof query)==SWKBD_BUTTON_CONFIRM){
            search_=query;gamesCursor_={};rebuildGames();
        }
        dirty_=true;
    }
    static void readHero(HeroPixels& out,const std::atomic<bool>& stop){
        // Read only user-supplied local images named by an installed title ID.
        if(stop.load()||out.path.size()!=16||out.path.find_first_not_of("0123456789ABCDEFabcdef")!=std::string::npos)return;
        std::string base="sdmc:/solis/backdrops/"+out.path,error;
        if(readPreparedBackdrop(base+".sib",out.backdrop)){out.legacyAspect=true;return;}
        if(stop.load())return;
        if(readJpegImage(base+".jpg",out.backdrop,error,400,240,BackdropWidth,BackdropHeight,true))return;
        if(stop.load())return;
        if(readJpegImage(base+".jpeg",out.backdrop,error,400,240,BackdropWidth,BackdropHeight,true))return;
        if(stop.load())return;
        readJpegImage("sdmc:/solis/covers/"+out.path+".jpg",out.cover,error);
    }
    void clearArtworkCache(){
        ++heroGeneration_;heroKey_.clear();heroCache_.clear();heroPending_={};
        coverReady_=backdropReady_=wideBackdropReady_=false;
        thumbCache_.clear();thumbJobs_.clear();textureKeys_={};
    }
    void updateHero(const Entry& e){
        const auto key=gameKey(e);
        if(heroKey_==key)return;
        coverReady_=backdropReady_=wideBackdropReady_=false;heroLegacyAspect_=false;
        heroKey_=key;
        if(!artwork_||!e.titleId){heroPending_={};return;}
        auto found=std::find_if(heroCache_.begin(),heroCache_.end(),[&](const HeroPixels& cached){return cached.key==key;});
        if(found==heroCache_.end()){
            heroPending_={};heroPending_.key=key;heroPending_.path=e.path;heroPending_.generation=heroGeneration_;
            return;
        }
        heroPending_={};
        HeroPixels cached=std::move(*found);heroCache_.erase(found);heroCache_.push_front(std::move(cached));
        const auto& data=heroCache_.front();
        if(data.backdrop.size()==BackdropBytes&&wideBackdropTexture_.init(BackdropWidth,BackdropHeight,BackdropWidth,BackdropHeight)){
            wideBackdropTexture_.upload(data.backdrop.data());wideBackdropReady_=true;heroLegacyAspect_=data.legacyAspect;
        }else if(data.cover.size()==ArtBytes&&coverTexture_.init(ArtSize,ArtSize,ArtSize,ArtSize)){
            coverTexture_.upload(data.cover.data());coverReady_=true;
        }
    }
    void serviceHero(){
        HeroPixels result;
        if(!heroJob_.take(result))return;
        if(result.generation!=heroGeneration_)return;
        if(heroPending_.key==result.key)heroPending_={};
        // Old selections stay cached, but never replace the currently selected title.
        if(heroKey_==result.key){heroKey_.clear();topDirty_=true;}
        heroCache_.push_front(std::move(result));if(heroCache_.size()>2)heroCache_.pop_back();
    }
    void pumpArtwork(){
        if(!artwork_||page_!=Page::Games||tools_||viewer_||fontTrial_||transfer_.active()||navigationIdleMs_<120)return;
        if(audio_.active()&&!audio_.paused())return;
        if(!heroPending_.key.empty()&&navigationIdleMs_>=200&&!heroJob_.busy()){
            if(gameEntries().empty()||gameKey(gameEntries()[gamesCursor_.selected])!=heroPending_.key){heroPending_={};return;}
            if(heroJob_.begin(readHero,heroPending_,64*1024))heroPending_={};
            return;
        }
        if(pendingScans_||installedWorker_.busy()||heroJob_.busy())return;
        if(lowPower_)return;
        while(!thumbJobs_.empty()){
            auto job=std::move(thumbJobs_.front());thumbJobs_.pop_front();
            if(std::find(textureKeys_.begin(),textureKeys_.end(),job.first)==textureKeys_.end())continue;
            ThumbPixels result;result.key=job.first;
            FILE* f=std::fopen(("sdmc:/solis/thumbs/"+job.second+".sit").c_str(),"rb");
            if(f){
                char magic[4]{};result.pixels.resize(4096);
                if(std::fread(magic,1,4,f)!=4||std::memcmp(magic,"SIT1",4)||std::fread(result.pixels.data(),2,4096,f)!=4096||std::fgetc(f)!=EOF)result.pixels.clear();
                std::fclose(f);
            }
            if(!result.pixels.empty()){for(auto& key:textureKeys_)if(key==job.first)key.clear();dirty_=true;}
            thumbCache_.push_front(std::move(result));if(thumbCache_.size()>48)thumbCache_.pop_back();return;
        }
    }
    void rememberMovie(){
        if(!resumeEnabled_||safeMode_||viewer_!=1||!movie_.isMp4()||movieBookmark_.path!=viewerPath_||!movieBookmark_.size)return;
        movieBookmark_.frame=movie_.ended()?0:movie_.frame();
        movieBookmark_.total=movie_.total();movieBookmark_.fps=movie_.fps();
        if(movieBookmark_.frame>=movieBookmark_.total)movieBookmark_.frame=0;
        saveMovieBookmark(ResumeFile,movieBookmark_);
    }
    void openViewer(const Entry& e){
        auto ext=extension(e.path);
        bool mp4=mediaTab_==0&&(ext==".mp4"||ext==".m4v"),jpeg=mediaTab_==2&&(ext==".jpg"||ext==".jpeg");
        if(!jpeg&&!mp4&&!mediaTexture_.init(VideoWidth,VideoHeight,VideoWidth,VideoHeight)){message_="Not enough texture memory.";dirty_=true;return;}
        if(mediaTab_==0){
            audio_.stop();musicIndex_=-1;movie_.setVolume(volume_.gain());
            if(!movie_.open(e.path,message_)){dirty_=true;return;}
            if(mp4){bool ready=movie_.sharpMp4()?mp4SharpTexture_.init(Mp4SharpTexWidth,Mp4SharpTexHeight,Mp4SharpWidth,Mp4SharpHeight):mp4Texture_.init(Mp4TexWidth,Mp4TexHeight,Mp4Width,Mp4Height);
                if(!ready){movie_.close();message_="Not enough movie texture memory.";dirty_=true;return;}}
            viewer_=1;movieBookmark_={};resumedMovie_=false;
            if(resumeEnabled_&&!safeMode_&&mp4&&movieIdentity(e.path,movieBookmark_)){
                movieBookmark_.total=movie_.total();movieBookmark_.fps=movie_.fps();
                MovieBookmark saved;
                if(loadMovieBookmark(ResumeFile,saved)){
                    auto frame=resumeFrame(saved,movieBookmark_);
                    if(frame){
                        if(movie_.seek(frame))resumedMovie_=true;
                        else if(!movie_.open(e.path,message_)){viewer_=0;movieBookmark_={};dirty_=true;return;}
                    }
                }
            }
        }else{
            std::vector<unsigned char> data;
            if(jpeg){
                if(!jpegPhotoTexture_.init(ArtSize,ArtSize,ArtSize,ArtSize)){message_="Not enough texture memory.";dirty_=true;return;}
                if(!readJpegImage(e.path,data,message_,5,3)){dirty_=true;return;}
            }else if(!readPhoto(e.path,data,message_)){dirty_=true;return;}
            photo_.swap(data);viewer_=2;
        }
        jpegPhoto_=jpeg;viewerName_=e.name;viewerPath_=e.path;message_.clear();
        viewerSecond_=viewer_==1&&movie_.fps()?movie_.frame()/movie_.fps():0;viewerImageDirty_=true;dirty_=true;
    }
    void stepPhoto(int delta){
        if(viewer_!=2||delta==0)return;
        const auto& entries=mediaEntries();
        for(int i=mediaCursor_.selected+delta;i>=0&&i<static_cast<int>(entries.size());i+=delta){
            auto ext=extension(entries[i].path);
            if(ext!=".jpg"&&ext!=".jpeg"&&ext!=".uim")continue;
            openViewer(entries[i]);if(viewerPath_==entries[i].path)mediaCursor_.select(i,entries.size(),Visible);return;
        }
        message_="No more compatible photos.";dirty_=true;
    }
    void closeViewer(){rememberMovie();movie_.close();photo_.clear();jpegPhoto_=false;viewer_=0;message_.clear();dirty_=true;}
    void viewerAction(){
        if(viewer_==1){
            if(movie_.ended()){resumedMovie_=false;std::string err;if(!movie_.open(viewerPath_,err)){closeViewer();message_=err;return;}viewerImageDirty_=true;}
            else movie_.togglePause();
            dirty_=true;
        }
    }
    bool showMediaVolume()const{
        if(cameraOpen_||fontTrial_||tools_||wifiOpen_||powerOpen_)return false;
        return quick_||viewer_==1||(page_==Page::Media&&mediaTab_==1&&!viewer_)||
            (page_==Page::Settings&&(settingsGroup_==3||(settingsGroup_<0&&settings_==3)));
    }
    bool showConsoleModel()const{
        return !cameraOpen_&&!fontTrial_&&!quick_&&!viewer_&&!wifiOpen_&&!powerOpen_&&
            ((tools_&&toolTab_==ToolDiagnostics)||(!tools_&&page_==Page::Settings&&
            (settingsGroup_==4||(settingsGroup_<0&&settings_==4))));
    }
    std::string volumeValue()const{
        int percent=volume_.displayPercent();
        return percent<0?"--%":std::to_string(percent)+"%";
    }
    std::string volumeSummary()const{
        if(volume_.hardware()&&volume_.displayPercent()<0)return "Console slider --";
        return std::string(volume_.hardware()?"Console ":"Trim ")+volumeValue();
    }
    void markVolumeDirty(){
        if(quick_||viewer_==1)bottomDirty_=true;
        else if(page_==Page::Media&&mediaTab_==1)topDirty_=true;
        else if(page_==Page::Settings){topDirty_=true;if(settingsGroup_==3)bottomDirty_=true;}
    }
    void invalidateVolumeRead(){
        device_.setVolumeActive(false);
        volumePolling_=false;volume_.observeRaw(-1);volumeFreshMs_=0;
    }
    void serviceDevice(double dt){
        const bool showingVolume=showMediaVolume();
        const bool wantVolume=!startupPending_&&!safeMode_&&volume_.hardware()&&showingVolume;
        const bool wantModel=!startupPending_&&!safeMode_&&showConsoleModel();
        if((wantVolume||wantModel)&&device_.start()){
            if(wantModel)device_.requestModel();
            if(wantVolume!=volumePolling_){
                volumeRevision_=device_.revision();volumeFreshMs_=0;
                volume_.observeRaw(-1);volumePolling_=wantVolume;
                device_.setVolumeActive(wantVolume);
                if(showingVolume)markVolumeDirty();
            }
            if(wantVolume){
                auto revision=device_.revision();
                if(revision!=volumeRevision_){
                    volumeRevision_=revision;volumeFreshMs_=0;
                    if(volume_.observeRaw(device_.rawVolume()))markVolumeDirty();
                }else {
                    volumeFreshMs_+=dt;
                    if(volumeFreshMs_>2000&&volume_.observeRaw(-1))markVolumeDirty();
                }
            }
            int model=device_.model();
            if(model!=consoleModel_){consoleModel_=model;if(wantModel)topDirty_=true;}
        }else{
            if(volumePolling_)invalidateVolumeRead();
            if(wantModel&&consoleModel_!=-1){consoleModel_=-1;topDirty_=true;}
        }
    }
    void activity(double dt) {
        statusElapsed_+=dt;
        if(statusElapsed_<1000) return;
        statusElapsed_=0;
        auto now=std::time(nullptr);
        if(now!=lastClock_) {
            lastClock_=now; char b[16]{}; auto* tm=std::localtime(&now);
            if(tm&&std::strftime(b,sizeof b,clock24_?"%H:%M":"%I:%M%p",tm) && clock_!=b) { clock_=b; topDirty_=true; }
        }
        ++statusTicks_;
        // A slow/denied PTM request cannot stall navigation or camera.
        StandardBatterySample sample;
        if(standardBattery_.take(sample)){standardLevel_=sample.level;standardCharging_=sample.charging;standardPoll_=5;standardAge_=0;}
        else if(++standardAge_>15){standardLevel_=-1;standardCharging_=false;}
        if(standardPoll_>0)--standardPoll_;
        if(!startupPending_&&!safeMode_&&statusTicks_>=2&&standardPoll_<=0&&!standardBattery_.busy()){
            standardPoll_=5;
            standardBattery_.begin(readStandardBattery);
        }
        int level=-1;bool exact=false;
        // Exact MCU percentage is automatic, never a startup prerequisite.
        ExactBatterySample measured;
        if(exactBattery_.take(measured)){exactLevel_=measured.level;exactAge_=0;batteryPoll_=15;}
        else if(++exactAge_>30)exactLevel_=-1;
        if(batteryPoll_>0)--batteryPoll_;
        if(!startupPending_&&!safeMode_&&statusTicks_>=2){
            if(batteryPoll_<=0&&!exactBattery_.busy()){
                batteryPoll_=15;exactBattery_.begin(readExactBattery);
            }
            if(exactLevel_>=0){level=exactLevel_;exact=true;}
        }
        if(!exact)level=standardLevel_;
        bool charging=standardCharging_;
        unsigned wifi=std::min(3u,static_cast<unsigned>(osGetWifiStrength()));
        if(level!=battery_||exact!=batteryExact_||charging!=charging_||wifi!=wifi_){
            battery_=level;batteryExact_=exact;charging_=charging;wifi_=wifi;topDirty_=true;
        }
    }
    static void lifecycle(APT_HookType type, void* param) {
        if(type==APTHOOK_ONSUSPEND || type==APTHOOK_ONSLEEP){App* self=static_cast<App*>(param);self->invalidateVolumeRead();if(self->viewer_==1&&!self->movie_.paused()&&!self->movie_.ended())self->movie_.togglePause();if(self->audio_.active()&&!self->audio_.paused())self->audio_.togglePause();self->timerTool_.pause();if(self->cameraOpen_)self->closeCamera();}
        if(type==APTHOOK_ONRESTORE || type==APTHOOK_ONWAKEUP) {
            App* self=static_cast<App*>(param);
            self->invalidateVolumeRead();self->dirty_=true; self->statusElapsed_=1000;self->batteryPoll_=self->standardPoll_=0;self->wifiRefresh_=15000; if(self->viewer_)self->viewerImageDirty_=true; self->textureKeys_={};self->heroKey_.clear();
        }
    }
    void shellBackdrop(){
        rect(0,0,400,240,p_.bg);
        // Restrained horizontal wash instead of oversized decorative shapes.
        gradient(0,0,400,240,p_.bg,p_.hero,p_.bg,p_.bg);
    }
    void clearCameraPreview(){
        cameraHaveFrame_=false;cameraImageDirty_=false;cameraRecovering_=true;cameraWidth_=cameraHeight_=0;
        cameraPreview_.clear();cameraCountdown_=0;cameraSaving_=false;
    }
    void openCamera(){
        if(safeMode_){message_="Exit recovery and reopen before using camera.";dirty_=true;return;}
        stopMusic();cancelScans(pendingScans_);
        cameraOpen_=true;cameraStartPending_=true;cameraFront_=false;clearCameraPreview();
        cameraStatus_="Opening rear camera";dirty_=true;
    }
    void closeCamera(){
        cameraOpen_=false;cameraStartPending_=false;camera_.requestStop();clearCameraPreview();
        cameraStatus_.clear();dirty_=true;
    }
    void switchCamera(){
        if(cameraSaving_)return;
        camera_.requestStop();cameraFront_=!cameraFront_;cameraStartPending_=true;
        clearCameraPreview();cameraStatus_=cameraFront_?"Opening front camera":"Opening rear camera";dirty_=true;
    }
    void cameraGallery(){
        cameraGalleryTarget_=cameraLastPath_;closeCamera();
        setMediaTab(2);switchPage(Page::Media);mediaLoaded_[2]=false;requestMedia(2);
    }
    void cameraCaptureNow(){
        if(!cameraHaveFrame_||cameraSaving_||cameraStartPending_)return;
        if(camera_.requestPhoto()){cameraSaving_=true;cameraStatus_="Saving photo...";}
        else cameraStatus_="Camera not ready. Try switching cameras.";
        dirty_=true;
    }
    void cameraShutter(){
        if(!cameraHaveFrame_&&!cameraStartPending_&&!camera_.busy()){
            cameraStartPending_=true;cameraStatus_="Retrying camera...";dirty_=true;return;
        }
        if(cameraCountdown_>0){cameraCountdown_=0;cameraStatus_="Timer cancelled";dirty_=true;return;}
        if(!cameraHaveFrame_||cameraSaving_||cameraStartPending_)return;
        if(cameraDelay_){cameraCountdown_=cameraDelay_*1000.0;cameraStatus_="Hold still";dirty_=true;}
        else cameraCaptureNow();
    }
    void cameraAction(CameraAction action){
        switch(action){
            case CameraAction::Back:closeCamera();break;
            case CameraAction::Grid:cameraGrid_=!cameraGrid_;break;
            case CameraAction::Quality:
                if(!cameraSaving_){cameraPreferVga_=!cameraPreferVga_;camera_.requestStop();cameraStartPending_=true;clearCameraPreview();cameraStatus_=cameraPreferVga_?"Opening 640x480":"Opening 320x240";}break;
            case CameraAction::Timer:
                if(!cameraSaving_){cameraDelay_=cameraDelay_==0?3:cameraDelay_==3?10:0;cameraCountdown_=0;cameraStatus_=cameraHaveFrame_?"Ready to capture":cameraStatus_;}break;
            case CameraAction::Gallery:cameraGallery();break;
            case CameraAction::Flip:switchCamera();break;
            case CameraAction::Shutter:cameraShutter();break;
            default:return;
        }
        dirty_=true;
    }
    void inputCamera(u32 down){
        if(down&KEY_B){cameraAction(CameraAction::Back);return;}
        if(down&KEY_X){cameraAction(CameraAction::Flip);return;}
        if(down&KEY_Y){cameraAction(CameraAction::Grid);return;}
        if(down&KEY_DUP){cameraAction(CameraAction::Quality);return;}
        if(down&KEY_L){cameraAction(CameraAction::Timer);return;}
        if(down&KEY_SELECT){cameraAction(CameraAction::Gallery);return;}
        if(down&(KEY_A|KEY_R)){cameraAction(CameraAction::Shutter);return;}
        if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);cameraAction(cameraHit(t.px,t.py));}
    }
    void serviceCamera(double dt){
        CameraNotice notice;
        for(int i=0;i<8&&camera_.popNotice(notice);++i){
            if(notice.kind==CameraNotice::Saved){cameraLastPath_=notice.path;mediaLoaded_[2]=false;
                if(page_==Page::Media&&mediaTab_==2)requestMedia(2);}
            if(!cameraOpen_||cameraStartPending_)continue;
            cameraStatus_=notice.text;bottomDirty_=true;
            if(notice.kind==CameraNotice::Recovering){clearCameraPreview();topDirty_=true;}
            if(notice.kind==CameraNotice::Ready){cameraRecovering_=false;cameraWidth_=notice.width;cameraHeight_=notice.height;topDirty_=true;}
            if(notice.kind==CameraNotice::Saved||notice.kind==CameraNotice::SaveFailed)cameraSaving_=false;
            if(notice.kind==CameraNotice::Failed){clearCameraPreview();cameraRecovering_=false;cameraCountdown_=0;topDirty_=true;}
        }
        CameraFrame frame;
        for(int i=0;i<2&&camera_.popFrame(frame);++i){
            if(!cameraOpen_||cameraStartPending_||cameraRecovering_||camera_.finished())continue;
            if(!cameraHaveFrame_){bottomDirty_=true;cameraStatus_="Ready to capture";}
            cameraWidth_=frame.width;cameraHeight_=frame.height;
            cameraPreview_=std::move(frame.texture);cameraHaveFrame_=true;cameraImageDirty_=true;topDirty_=true;
        }
        if(camera_.finished()){
            if(cameraOpen_&&!cameraStartPending_){if(cameraHaveFrame_||cameraRecovering_){clearCameraPreview();cameraStatus_="Camera stopped. Press A to retry.";dirty_=true;}}
            camera_.reap();
        }
        if(cameraOpen_&&cameraStartPending_&&!camera_.busy()){
            cameraStartPending_=false;
            if(!camera_.begin(cameraFront_,cameraPreferVga_))cameraStatus_="Could not start camera. Press A to retry.";
            dirty_=true;
        }
        if(cameraOpen_&&cameraCountdown_>0){
            int before=static_cast<int>(std::ceil(cameraCountdown_/1000.0));
            cameraCountdown_=std::max(0.0,cameraCountdown_-dt);
            if(cameraCountdown_<=0)cameraCaptureNow();
            else if(before!=static_cast<int>(std::ceil(cameraCountdown_/1000.0)))topDirty_=true;
        }
    }
    void topCamera(){
        const u32 black=rgb(15,18,19),white=rgb(248,249,247);
        rect(0,0,400,240,black);
        if(cameraHaveFrame_&&cameraTexture_.init(CameraTexWidth,CameraTexHeight,CameraViewWidth,CameraViewHeight)){
            if(cameraImageDirty_&&cameraPreview_.size()==CameraTexPixels){cameraTexture_.upload(cameraPreview_.data());cameraImageDirty_=false;}
            cameraTexture_.draw(40,0,320,240);
            if(cameraGrid_){for(int i=1;i<3;i++){rect(40+320.f*i/3,0,1,240,rgb(255,255,255,110));rect(40,80*i,320,1,rgb(255,255,255,110));}}
            pill(48,8,105,23,rgb(18,23,24,230));circle(59,19.5f,3.5f,rgb(131,220,155));
            centered(67,8,84,23,cameraFront_?"Front":"Rear",0.48f,white);
            pill(262,8,90,23,rgb(18,23,24,230));
            centered(262,8,90,23,std::to_string(cameraWidth_)+" x "+std::to_string(cameraHeight_),0.42f,white);
            if(cameraCountdown_>0){circle(200,120,34,rgb(12,15,16,215));centered(168,88,64,64,std::to_string(static_cast<int>(std::ceil(cameraCountdown_/1000.0))),1.3f,white);}
        }else{
            icon(5,178,54,44,white,black);
            centered(12,107,376,30,"Camera",0.82f,white);
            centered(12,143,376,27,cameraHaveFrame_?"Viewfinder memory unavailable":cameraStatus_,0.43f,rgb(183,195,193),4);
            centered(12,178,376,22,"B  Back     A  Retry     X  Switch",0.40f,rgb(183,195,193));
        }
    }
    void bottomCamera(){
        const u32 bg=light_?rgb(242,243,240):rgb(19,23,24);
        const u32 panel=light_?rgb(255,255,255):rgb(40,46,46);
        const u32 ink=light_?rgb(24,30,30):rgb(245,248,245);
        const u32 soft=light_?rgb(96,108,105):rgb(171,183,181);
        rect(0,0,320,240,bg);
        label(12,9,"Camera",0.66f,ink);
        rounded(238,5,74,27,9,panel);centered(238,5,74,27,"B  Back",0.46f,ink);
        rect(12,36,296,1,p_.border);
        rounded(8,43,92,28,10,panel);centered(8,43,92,28,cameraGrid_?"Grid on":"Grid off",0.43f,cameraGrid_?p_.accent:ink);
        rounded(105,43,110,28,10,panel);centered(105,43,110,28,cameraPreferVga_?"VGA 640x480":"Fast 320x240",0.41f,p_.accent,2.f);
        rounded(220,43,92,28,10,panel);centered(220,43,92,28,cameraDelay_?"Timer "+std::to_string(cameraDelay_)+"s":"Timer off",0.43f,ink);
        centered(10,78,300,21,cameraStatus_,0.43f,soft);
        rounded(18,111,72,56,12,panel);icon(6,43,118,22,ink,panel);centered(18,144,72,20,"Photos",0.44f,ink);
        rounded(230,111,72,56,12,panel);icon(5,255,118,22,ink,panel);centered(230,144,72,20,"Flip",0.44f,ink);
        const bool available=cameraHaveFrame_&&!cameraSaving_&&!cameraStartPending_;
        const u32 shutter=available?(light_?rgb(35,42,40):rgb(249,250,247)):soft;
        circle(160,139,36,shutter);circle(160,139,32,bg);circle(160,139,27,shutter);
        if(cameraCountdown_>0){rounded(148,127,24,24,5,bg);}
        centered(100,181,120,22,cameraCountdown_>0?"Cancel timer":cameraSaving_?"Saving": "A / R  Shutter",0.43f,ink);
        centered(8,208,304,22,"X Flip   Y Grid   L Timer   Up Quality",0.40f,soft);
    }
    void topHome() {
        static constexpr const char* headings[]={"Games","Cinema","Music","Camera","Photos","Tools","Wi-Fi","Power"};
        static constexpr const char* captions[]={"Your installed titles","Movies from your SD card","Local music library","Capture photos","Your photo library","Files, backups and more","Saved networks","Power options"};
        static constexpr int symbols[]={1,2,4,5,6,3,7,8};
        shellBackdrop();status();
        gradient(0,42,400,154,p_.bg,p_.hero,p_.bg,p_.bg);
        circle(309,113,66,p_.raised);circle(309,113,57,p_.panel);
        rounded(266,70,86,86,21,categoryColor(home_));
        icon(symbols[home_],284,88,50,rgb(255,255,255),categoryColor(home_));
        label(19,63,headings[home_],1.03f,p_.ink,238);
        std::string detail=captions[home_];
        if(audio_.active()&&musicIndex_>=0&&musicIndex_<static_cast<int>(media_[1].entries.size())&&home_==2)detail=musicTags_.title.empty()?media_[1].entries[musicIndex_].name:musicTags_.title;
        label(20,113,detail,0.50f,p_.muted,230);
        rounded(20,143,84,29,8,p_.accent);centered(20,143,84,29,"A  Open",0.49f,p_.accentInk);
        if(home_==0)label(20,180,std::to_string(favorites_.size())+" favourites  /  "+std::to_string(recent_.size())+" recent",0.43f,p_.muted,255);
        label(12,219,startupPending_?"Reading saved settings":safeMode_?"Recovery mode":!message_.empty()?message_:"SELECT  Recent     START  Exit",0.40f,p_.muted,376);
    }
    void drawGameIcon(const Entry& e,int slot,float x,float y,float size,u32 background) {
        auto& image=gameTextures_[slot];auto key=gameKey(e);
        if(textureKeys_[slot]!=key){
            textureKeys_[slot]=key;textureValid_[slot]=false;
            std::vector<std::uint16_t> art;
            const std::uint16_t* pixels=nullptr;
            if(artwork_&&!lowPower_&&e.titleId){
                auto thumb=std::find_if(thumbCache_.begin(),thumbCache_.end(),[&](const ThumbPixels& p){return p.key==key;});
                if(thumb!=thumbCache_.end()&&thumb->pixels.size()==4096)pixels=thumb->pixels.data();
                else if(thumb==thumbCache_.end()&&thumbJobs_.size()<48&&
                    std::none_of(thumbJobs_.begin(),thumbJobs_.end(),[&](const auto& job){return job.first==key;}))
                    thumbJobs_.emplace_back(key,e.path);
            }
            auto it=gameIconPixels_.find(key);
            if(!pixels&&it!=gameIconPixels_.end()){
                if(iconAlternate_){art=it->second;flipGameIcon(art);pixels=art.data();}
                else pixels=it->second.data();
            }
            if(pixels&&image.init(64,64,64,64)){image.upload(pixels);textureValid_[slot]=true;}
        }
        if(textureValid_[slot])image.draw(x,y,size,size);
        else{box(x,y,size,size,background);icon(1,x+size*.22f,y+size*.22f,size*.56f,p_.muted,background);}
    }
    void topGames(){
        const auto& list=gameEntries();
        if(list.empty()){
            shellBackdrop();status(GameTabs[gameTab_]);
            label(15,57,pageScanning()?"Finding titles...":gameTab_==0&&!games_.am?"Installed titles unavailable":search_.empty()?"No titles here":"No matching titles",0.72f,p_.ink,370);
            label(15,95,pageScanning()?scanProgress():gameTab_==0&&!games_.am?(homebrewLaunchContext()?"Use Apps to open local .3dsx files.":"Open installed games from HOME Menu."):gameTab_==1&&search_.empty()?"Put .3dsx files under SD:/3ds/":search_.empty()?"Y  Change category     X  Refresh":"Tap search to change the filter.",0.48f,p_.muted,365);
            if(pageScanning()){
                label(15,187,"B  Cancel scan     Y  Apps",0.46f,p_.accent,370);
                if(pendingScans_&1u)label(15,211,"Elapsed "+std::to_string(static_cast<unsigned>(installedElapsed_/1000))+" s",0.43f,p_.muted,370);
            }
            return;
        }
        const auto& e=list[gamesCursor_.selected];updateHero(e);
        // A selected title gets the entire upper screen, with compact
        // overlay controls rather than a large UI card obscuring the art.
        if(wideBackdropReady_){
            if(heroLegacyAspect_){const auto frame=coverPlacement(400,205,400,240);wideBackdropTexture_.draw(frame.x,frame.y,frame.w,frame.h);}
            else wideBackdropTexture_.draw(0,0,400,240);
        }else{
            // Original Solis cover treatment for titles without local art:
            // a native icon on a neutral, title-specific accent background.
            shellBackdrop();
            unsigned tint=static_cast<unsigned>(e.titleId^(e.titleId>>32));
            u32 tintA=light_?rgb(216+(tint%20),222,232):rgb(24+(tint%32),38,56);
            gradient(0,0,400,240,tintA,p_.bg,p_.hero,p_.bg);
            circle(214,107,82,p_.panel);circle(214,107,74,p_.raised);
            if(coverReady_)coverTexture_.draw(144,37,140,140);
            else drawGameIcon(e,GridCount,148,41,132,p_.raised);
            if(!coverReady_&&e.titleId)centered(10,177,380,15,"Artwork ID: "+e.path,0.38f,p_.muted,2.f);
        }
        const bool verified=titleVerified(e),canOpen=verified&&(e.titleId||homebrewLaunchContext());
        // Small, opaque plates keep type readable on light and dark imagery.
        rounded(8,195,292,37,8,p_.panel);
        label(16,196,uiText(e.name,70),0.60f,p_.ink,276);
        std::string detail=message_.empty()?(!verified?"Not yet verified":e.titleId?(favorite(e)?"Favourite  /  L R pages":"L R  Pages"):(homebrewLaunchContext()?"Homebrew app":"Open in Homebrew Launcher")):message_;
        label(16,215,detail,0.37f,p_.muted,276);
        rounded(307,195,85,37,8,canOpen?p_.accent:p_.panel);
        centered(307,195,85,37,canOpen?(launchPending_?"Confirm":"A  Open"):verified?"Use HBL":"Checking",0.48f,canOpen?p_.accentInk:p_.muted,3.f);
        status(GameTabs[gameTab_]);
    }
    void topViewer(){
        // Draw the full prepared image within the native 400x240 top screen.
        rect(0,0,400,240,rgb(0,0,0));
        bool mp4=viewer_==1&&movie_.isMp4(),sharp=mp4&&movie_.sharpMp4();auto& tex=jpegPhoto_?jpegPhotoTexture_:sharp?mp4SharpTexture_:mp4?mp4Texture_:mediaTexture_;
        if(viewerImageDirty_){const auto& data=viewer_==1?movie_.image():photo_;if(data.size()==(jpegPhoto_?ArtBytes:sharp?Mp4SharpTextureBytes:mp4?Mp4TextureBytes:TextureBytes)){tex.upload(data.data());viewerImageDirty_=false;}}
        if(jpegPhoto_)tex.draw(0,0,400,240);else if(sharp)tex.draw(0,8,400,224);else if(mp4)tex.draw(0,7.5f,400,225);else tex.draw(0,20,400,200);
    }
    std::string elapsedText(unsigned frames)const{unsigned seconds=frames/movie_.fps();char b[32];std::snprintf(b,sizeof b,"%u:%02u",seconds/60,seconds%60);return b;}
    void bottomViewer(){
        label(12,9,viewer_==1?"SOLIS CINEMA":"SOLIS PHOTOS",0.53f,p_.accent);
        label(12,39,uiText(viewerName_,44),0.70f,p_.ink,296);
        if(viewer_==1){
            label(12,77,resumedMovie_?"Resumed  /  "+movie_.status():movie_.status(),0.53f,p_.muted,296);
            label(12,96,std::string(movie_.isMp4()?"MJPEG":"UVM")+" / "+std::to_string(movie_.width())+"x"+std::to_string(movie_.height())+" / "+std::to_string(movie_.fps())+" FPS",0.38f,p_.accent,296);
            box(12,112,296,8,p_.raised);rect(12,112,296.f*float(movie_.frame()+1)/std::max(1u,movie_.total()),8,p_.accent);
            label(12,127,elapsedText(movie_.frame())+" / "+elapsedText(movie_.total()),0.47f,p_.ink,152);
            centered(170,124,138,23,volumeSummary(),0.42f,p_.muted,1.f);
            button(12,158,142,42,movie_.ended()?"A: Replay":movie_.paused()?"A: Resume":"A: Pause",0.58f,p_.accent,p_.accentInk);
        } else{label(12,83,message_.empty()?"Local image":message_,0.52f,p_.muted,296);label(12,115,"Left / Right: Previous or next photo",0.43f,p_.muted,296);}
        button(166,158,142,42,"B: Back",0.58f,p_.panel,p_.ink);
        label(12,218,viewer_==1&&movie_.isMp4()?"X Restart  /  Left-Right seek":"START: Exit Solis",0.43f,p_.muted,296);
    }
    void topMusic(){
        const auto& list=media_[1].entries;
        label(14+intro_.value*8,43,"Music",0.76f,p_.ink);
        centered(134,42,152,24,volumeSummary(),0.43f,p_.muted,1.f);
        label(300,47,std::to_string(list.size())+" tracks",0.45f,p_.muted,87);
        if(pageScanning()){label(14,86,"Reading music library...",0.61f,p_.ink);return;}
        if(list.empty()){label(15,86,"No music yet",0.68f,p_.ink);label(15,122,"Copy MP3 or WAV files to this SD folder:",0.48f,p_.muted,367);label(15,146,MediaDirs[1],0.45f,p_.accent,367);return;}
        bool playing=audio_.active()&&musicIndex_>=0&&musicIndex_<static_cast<int>(list.size());
        const auto& e=list[playing?musicIndex_:mediaCursor_.selected];
        rounded(12,80,376,125,10,p_.panel);
        if(playing&&albumReady_)albumTexture_.draw(278,91,99,99);
        else{
            box(278,91,99,99,p_.raised);
            icon(4,306,117,43,p_.accent,p_.raised);
        }
        label(24,87,playing?(audio_.paused()?"PAUSED":"NOW PLAYING"):"SELECTED TRACK",0.42f,p_.muted,240);
        label(24,108,uiText(playing&&!musicTags_.title.empty()?musicTags_.title:e.name,48),0.70f,p_.ink,241);
        label(24,136,playing&&!musicTags_.artist.empty()?musicTags_.artist:extension(e.path)==".mp3"?"MP3 audio":extension(e.path)==".wav"?"PCM audio":"Unsupported format",0.45f,p_.muted,241);
        if(playing){
            unsigned total=audio_.duration();
            rect(24,164,236,4,p_.border);
            if(total)rect(24,164,236.f*std::min(1.f,float(musicSecond_)/total),4,p_.accent);
            label(24,175,songTime(musicSecond_),0.44f,p_.ink);
            if(total)label(203,175,songTime(total),0.44f,p_.muted,57);
            else label(174,175,"Duration --",0.40f,p_.muted,86);
        }else label(24,169,"A  Play",0.48f,p_.accent);
        label(14,216,message_.empty()?(playing?MusicModes[musicMode_]:"MP3 / WAV  |  SELECT: playback mode"):message_,0.43f,p_.muted,374);
    }
    void topLibrary(bool mediaMode) {
        if(mediaMode&&mediaTab_==1){topMusic();return;}
        const auto& list=mediaMode?mediaEntries():gameEntries();
        const Cursor& cursor=mediaMode?mediaCursor_:gamesCursor_;
        const std::string title=mediaMode?MediaNames[mediaTab_]:(gameTab_==0?"Installed titles":"Homebrew apps");
        label(14+intro_.value*12,46,title,0.78f,p_.ink,260);
        label(295,51,std::to_string(list.size())+" items",0.45f,p_.muted,91);
        rounded(14,88,372,106,10,p_.panel);
        if(pageScanning()) {
            label(25,99,"Scanning library...",0.64f,p_.ink);
            label(25,130,"Reading local titles and files",0.48f,p_.muted);
            label(25,151,"Results are kept until you refresh.",0.48f,p_.accent);
        } else if(list.empty()) {
            label(25,99,"Nothing to show",0.64f,p_.ink);
            if(mediaMode) { label(25,130,mediaTab_==0?"Add prepared .mp4 / .uvm movies:":mediaTab_==2?"Add JPEG or UIM images:":"Add MP3 or PCM16 WAV music to:",0.48f,p_.muted,348); label(25,151,MediaDirs[mediaTab_],0.44f,p_.accent,347); }
            else if(gameTab_==0&&!games_.am) { label(25,130,"Installed-title service not available.",0.48f,p_.muted); label(25,151,"Switch to Homebrew with Y.",0.48f,p_.accent); }
            else { label(25,130,gameTab_==0?"No user titles returned.":"Add .3dsx files to sdmc:/3ds/",0.48f,p_.muted,347); }
        } else {
            const auto& e=list[cursor.selected];
            label(25,99,uiText(e.name,40),0.68f,p_.ink,347);
            label(25,133,e.detail,0.48f,p_.muted,347);
            if(mediaMode) {
                label(25,156,uiText(e.path,58),0.42f,p_.accent,347);
                if(audio_.active()) label(25,174,audio_.status(),0.42f,p_.good,347);
            } else label(25,158,gameTab_==0?"Read-only catalog / title ID above":"Read-only catalog / launch from Homebrew Launcher",0.42f,p_.accent,347);
        }
        std::string msg=message_;
        if(msg.empty()) {
            if(mediaMode) {
                if(audio_.active() || audio_.status()=="Playback finished" || audio_.status()=="SD read error") msg=audio_.status();
                else msg=mediaTab_==1?"MP3 and PCM16 WAV playback":mediaTab_==0?"A: Play prepared MP4 / UVM films":"A: open JPEG or UIM image";
            } else msg=games_.partial&&gameTab_==0?"Partial catalog / some title queries failed.":"A: details   X: refresh   Y: change category";
        }
        // Status is always visible outside the detail card.
        label(14,204,uiText(msg,76),0.47f,p_.muted,372);
        label(14,222,mediaMode?"B: Home    START: Exit":"B: Home   START: Exit",0.39f,p_.muted,372);
    }
    int groupRows()const{
        static constexpr int rows[]={2,5,5,3,4};
        return settingsGroup_<0?6:rows[settingsGroup_];
    }
    const char* groupName(int index)const{
        static const char* names[]={"Display","Appearance","Library","Media","About & storage","Quick controls"};
        return names[std::clamp(index,0,5)];
    }
    u32 groupColor(int index)const{
        static const std::array<u32,6> colors={rgb(232,164,72),rgb(137,113,220),rgb(53,150,185),rgb(203,94,144),rgb(93,155,125),rgb(71,142,146)};
        return colors[std::clamp(index,0,5)];
    }
    std::string settingName(int i)const{
        if(settingsGroup_<0)return groupName(i);
        if(settingsGroup_==0)return i==0?"Brightness":"Clock format";
        if(settingsGroup_==1)return i==0?"Colour mode":i==1?"Accent colour":i==2?"Motion effects":i==3?"Typeface":"Performance profile";
        if(settingsGroup_==2)return i==0?"Icon orientation":i==1?"Title sorting":i==2?"Startup page":i==3?"Local artwork":"Library layout";
        if(settingsGroup_==3)return i==0?(volume_.hardware()?"Console volume":"Media trim"):i==1?"Playback mode":"Resume movies";
        return i==0?"Refresh libraries":i==1?"Refresh storage":i==2?"Battery reading":"Device tools";
    }
    std::string settingValue(int i)const{
        if(settingsGroup_<0){static const char* text[]={"Brightness, clock","Theme, accent, motion","Sorting, artwork","Volume, music","Device, SD card","Brightness, volume, Wi-Fi"};return text[i];}
        if(settingsGroup_==0)return i==0?(brightness_?std::to_string(brightness_)+"/5":"System"):(clock24_?"24-hour":"12-hour");
        if(settingsGroup_==1)return i==0?(light_?"Light":"Dark"):i==1?AccentNames[accent_]:i==2?(animations_?"On":"Off"):i==3?(useModernFont_&&modernFont_?"DM Sans":"System"):(lowPower_?"Fast":"Balanced");
        if(settingsGroup_==2)return i==0?(iconAlternate_?"Flipped":"Corrected"):i==1?(sortDescending_?"Z to A":"A to Z"):i==2?(startGames_?"Games":"Home"):i==3?(artwork_?"On":"Off"):(listLayout_?"List":"Grid");
        if(settingsGroup_==3)return i==0?volumeValue():i==1?MusicModes[musicMode_]:resumeEnabled_?"On":"Off";
        return i==0?"Scan again":i==1?"Check SD":i==2?(batteryExact_?"Measured":"Automatic"):"Open";
    }
    void topSettings() {
        int g=settingsGroup_<0?settings_:settingsGroup_;
        label(13+intro_.value*8,43,settingsGroup_<0?"Settings":groupName(g),0.79f,p_.ink,355);
        rounded(12,82,376,118,10,p_.panel);
        if(g==0){
            label(25,92,"Display & clock",0.67f,p_.ink);
            sun(320,96,44,groupColor(0));
            label(25,125,"Brightness: "+(brightness_?std::to_string(brightness_)+"/5":"System default"),0.54f,p_.muted,285);
            for(int i=1;i<=5;i++){u32 c=brightness_>=i?p_.accent:p_.raised;box(25+(i-1)*59,158,51,14,c);}
            label(25,178,lcd_?"Both screens / standard console levels":"Tap a level to request hardware control.",0.40f,p_.muted,346);
        }else if(g==1){
            label(25,92,"Make it yours",0.67f,p_.ink);
            label(25,124,"Current appearance: "+std::string(light_?"Light":"Dark"),0.48f,p_.muted,346);
            label(25,144,useModernFont_?"Typeface: DM Sans / SELECT + X resets":"Typeface: System / tap Typeface to preview DM Sans",0.39f,p_.muted,345);
            for(int i=0;i<6;i++){u32 color=palette(light_,i).accent;circle(43+i*48,170,13,i==accent_?p_.ink:p_.raised);circle(43+i*48,170,9,color);}
        }else if(g==2){
            label(25,92,"Game library",0.67f,p_.ink);
            label(25,125,std::to_string(games_.installed.size())+" installed  /  "+std::to_string(games_.homebrew.size())+" homebrew",0.49f,p_.muted,345);
            label(25,158,"Full-size icon textures. Local artwork optional.",0.43f,p_.muted,345);
            label(25,178,"Sort and choose your startup view.",0.42f,p_.muted,345);
        }else if(g==3){
            label(25,92,"Cinema & music",0.67f,p_.ink);
            label(25,124,volumeSummary(),0.51f,p_.muted,345);
            int v=volume_.displayPercent();box(25,158,320,10,p_.raised);if(v>0)box(25,158,320.f*v/100,10,p_.accent);
            label(25,178,volume_.hardware()?"Physical slider / A switches mode":"Software trim / A switches mode",0.41f,p_.muted,345);
        }else if(g==5){
            label(25,92,"Quick controls",0.67f,p_.ink);
            label(25,125,"Brightness, volume, Wi-Fi and power.",0.49f,p_.muted,346);
            label(25,158,"Open to access frequently used settings.",0.46f,p_.muted,346);
        }else{
            label(25,91,"Solis " SOLIS_VERSION,0.67f,p_.ink);
            label(25,122,std::string(consoleModelName(consoleModel_))+(envIsHomebrew()?"  |  Homebrew mode":"  |  Installed mode"),0.47f,p_.muted,346);
            label(25,149,storageKnown_?formatSize(freeStorage_)+" free of "+formatSize(totalStorage_):"SD capacity: check manually",0.50f,p_.ink,344);
            box(25,178,320,8,p_.raised);
            if(storageKnown_&&totalStorage_){float used=320.f*static_cast<double>(totalStorage_-freeStorage_)/totalStorage_;if(used>0)box(25,178,used,8,p_.accent);}
        }
        label(13,216,message_.empty()?(settingsGroup_<0?"Choose a settings category":"A: Change    B: Back"):message_,0.41f,p_.muted,375);
    }
    void cycleTimer(){
        unsigned sec=timerTool_.preset();timerTool_.setMode(sec==0?60:sec==60?300:sec==300?600:0);dirty_=true;
    }
#include "tools_ui.inc"
    void navigation() {
        // A single shell-wide dock. Four equal touch segments are unchanged.
        rounded(7,207,306,30,12,p_.panel);
        for(int i=0;i<4;i++){
            const float x=i*80;const bool selected=static_cast<int>(page_)==i;
            if(selected)rounded(x+8,210,64,24,7,p_.raised);
            icon(i,x+13,215,14,selected?p_.accent:p_.muted,selected?p_.raised:p_.panel);
            centered(x+29,209,46,26,Pages[i],0.40f,selected?p_.ink:p_.muted,1.f);
        }
    }
    void bottomHome() {
        label(10,6,"Home",0.62f,p_.ink);
        rounded(238,3,74,26,8,p_.panel);
        if(light_)sun(245,9,13,p_.accent);else moon(245,9,13,p_.accent,p_.panel);
        centered(261,3,48,26,light_?"Light":"Dark",0.45f,p_.ink,1.f);
        static const char* names[]={"Games","Cinema","Music","Camera","Photos","Tools","Wi-Fi","Power"};
        static const int symbols[]={1,2,4,5,6,3,7,8};
        for(int i=0;i<HomeCount;i++){
            float x=8+(i%HomeCols)*78,y=32+(i/HomeCols)*83;
            bool sel=i==home_;
            if(sel)rounded(x,y,70,74,10,p_.raised);
            rounded(x+12,y+4,46,46,11,sel?p_.accent:categoryColor(i));
            rounded(x+14,y+6,42,42,9,categoryColor(i));
            icon(symbols[i],x+23,y+15,24,rgb(255,255,255),categoryColor(i));
            centered(x,y+53,70,19,names[i],0.50f,p_.ink,2.f);
        }
    }
    void bottomGames(){
        rounded(7,4,306,20,7,p_.panel);
        for(int i=0;i<4;i++){
            int x=GameTabX+i*GameTabPitch;bool selected=i==gameTab_;
            if(selected)rounded(x+1,GameTabY,72,GameTabHeight-1,6,p_.raised);
            centered(x+1,GameTabY,72,GameTabHeight-1,GameTabs[i],0.43f,selected?p_.accent:p_.muted,1.f);
        }
        rounded(7,25,306,15,5,p_.panel);
        circle(17,31,3,p_.muted);circle(17,31,2,p_.panel);
        C2D_DrawLine(19,33,p_.muted,22,36,p_.muted,1.3f,0.5f);
        label(28,25,search_.empty()?"Search titles":"Search: "+uiText(search_,36),0.40f,p_.muted,252);
        if(pageScanning()&&gameEntries().empty()){label(12,65,"Checking library",0.61f,p_.ink);label(12,103,scanProgress(),0.44f,p_.muted,295);label(12,133,"You can switch tabs or return Home.",0.40f,p_.muted,295);return;}
        const auto& entries=gameEntries();
        if(entries.empty()){label(12,67,"No titles found",0.62f,p_.ink);label(12,98,"Try another filter or search.",0.45f,p_.muted);return;}
        if(listLayout_){
            for(int r=0;r<Visible&&gamesCursor_.first+r<static_cast<int>(entries.size());++r){
                int index=gamesCursor_.first+r;const auto& e=entries[index];bool selected=index==gamesCursor_.selected;
                float y=42+r*39;box(7,y,306,36,selected?p_.raised:p_.panel);
                if(selected)rect(7,y+3,3,30,p_.accent);
                drawGameIcon(e,r,13,y+3,30,p_.raised);
                label(51,y+3,e.name,0.52f,p_.ink,230);label(51,y+20,e.detail,0.36f,p_.muted,246);
                if(favorite(e))circle(303,y+8,2.4f,p_.accent);
            }
            return;
        }
        int first=gridPageStart(gamesCursor_.selected,static_cast<int>(entries.size()));
        for(int i=0;i<GridCount&&first+i<static_cast<int>(entries.size());++i){
            int index=first+i;const auto& e=entries[index];bool selected=index==gamesCursor_.selected;
            float x=7+(i%4)*78,y=42+(i/4)*53;
            // The icon itself is framed by a clean, tactile tile. The
            // selected outline and original icon are independent of theme.
            rounded(x+8,y,60,51,8,selected?p_.accent:p_.panel);
            rounded(x+10,y+2,56,47,7,p_.panel);
            drawGameIcon(e,i,x+14,y+2,47,p_.panel);
            if(favorite(e))circle(x+62,y+5,3,p_.accent);
            else if(!titleVerified(e))circle(x+62,y+5,2.2f,p_.muted);
        }
        int pages=(static_cast<int>(entries.size())+GridCount-1)/GridCount;
        int idx=first/GridCount;if(pages>1){rect(315,44,2,151,p_.border);
        float h=std::max(7.f,151.f/pages);rect(315,44+(151-h)*idx/std::max(1,pages-1),2,h,p_.accent);}
    }
    void bottomList(bool mediaMode) {
        const auto& entries=mediaMode?mediaEntries():gameEntries();
        const auto& cursor=mediaMode?mediaCursor_:gamesCursor_;
        const int tabs=mediaMode?3:4, active=mediaMode?mediaTab_:gameTab_;
        const int tabW=mediaMode?101:76;
        for(int i=0;i<tabs;i++) {
            int x=8+i*tabW;
            const char* name=mediaMode?MediaNames[i]:GameTabs[i];
            button(x,7,tabW-4,28,name,0.5f,i==active?p_.accent:p_.panel,i==active?p_.accentInk:p_.muted);
        }
        if(pageScanning()) { label(12,65,"Loading...",0.61f,p_.ink); return; }
        if(entries.empty()) { label(12,65,"No entries",0.61f,p_.ink); label(12,96,"X to refresh / Y to change tab",0.43f,p_.muted,294); }
        const int visible=mediaMode?mediaVisible():Visible;
        for(int r=0;r<visible && cursor.first+r<static_cast<int>(entries.size());r++) {
            int ix=cursor.first+r; float y=42+r*39;
            bool sel=ix==cursor.selected;
            box(8,y,304,35,sel?p_.raised:p_.panel);
            if(sel) rect(8,y+3,3,29,p_.accent);
            if(mediaMode&&mediaTab_==1){
                icon(4,17,y+8,19,ix==musicIndex_&&audio_.active()?p_.accent:p_.muted,sel?p_.raised:p_.panel);
                label(43,y+2,uiText(entries[ix].name,44),0.51f,p_.ink,247);
                label(43,y+19,ix==musicIndex_&&audio_.active()?audio_.status():entries[ix].detail,0.36f,p_.muted,246);
            }else{
                label(18,y+3,uiText(entries[ix].name,40),0.53f,p_.ink,250);
                label(18,y+19,entries[ix].detail,0.37f,p_.muted,273);
            }
            if(!mediaMode&&favorite(entries[ix]))label(281,y+3,"*",0.55f,p_.accent);
        }
        if(entries.size()>static_cast<std::size_t>(visible)) {
            float height=39*visible-4;float h=std::max(9.0f,height*visible/static_cast<float>(entries.size()));
            float pos=42+(height-h)*cursor.first/static_cast<float>(entries.size()-visible);
            rect(315,42,2,height,p_.border); rect(315,pos,2,h,p_.accent);
        }
        if(mediaMode&&mediaTab_==1){
            const char* modeTitles[]={"End","Next up","Repeat","Shuffle"};
            const char* controls[]={"Prev",audio_.active()&&!audio_.paused()?"Pause":"Play","Stop","Next",modeTitles[musicMode_]};
            for(int i=0;i<5;i++){
                float x=8+i*61;button(x,164,58,34,controls[i],0.44f,i==1?p_.accent:p_.panel,i==1?p_.accentInk:p_.ink);
            }
        }
    }
    void bottomSettings() {
        label(10,6,settingsGroup_<0?"Preferences":"<  "+std::string(groupName(settingsGroup_)),0.58f,p_.ink,266);
        if(settingsGroup_<0){
            // Distinct grouped rows, coloured square symbols and secondary summaries.
            rounded(7,29,306,168,10,p_.panel);
            for(int i=0;i<6;i++){
                float y=29+i*28;
                if(settings_==i)box(8,y+1,304,26,p_.raised);
                rounded(14,y+3,22,22,5,groupColor(i));icon(i==0?3:i==1?0:i==2?1:i==3?4:i==5?3:2,18,y+7,14,rgb(255,255,255),groupColor(i));
                label(44,y+2,settingName(i),0.49f,p_.ink,235);
                label(44,y+15,settingValue(i),0.35f,p_.muted,240);
                label(294,y+4,">",0.52f,p_.muted,12);
                if(i<5)rect(44,y+27,257,1,p_.border);
            }
            return;
        }
        if(settingsGroup_==0||settingsGroup_==3){
            // Dedicated slider controls; touch positions correspond to the same geometry used for input.
            bool bright=settingsGroup_==0;int value=bright?brightness_:volume_.displayPercent();
            box(7,34,306,93,settings_==0?p_.raised:p_.panel);
            label(19,43,settingName(0),0.55f,p_.ink,175);
            if(bright)label(246,44,settingValue(0),0.48f,p_.accent,57);
            else {rounded(211,41,90,25,7,p_.panel);centered(211,41,90,25,volume_.hardware()?"Console":"Manual",0.44f,p_.accent);label(19,66,volumeValue(),0.43f,p_.muted);}
            rect(48,85,224,4,p_.border);
            if(bright){for(int i=0;i<5;i++){circle(48+i*56,87,6,value==i+1?p_.accent:p_.muted);centered(37+i*56,96,22,18,std::to_string(i+1),0.40f,p_.muted,1.f);}}
            else {
                if(value>=0){if(value)rect(48,85,224.f*value/100,4,p_.accent);circle(48+224.f*value/100,87,7,p_.accent);}
                centered(9,99,302,23,volume_.hardware()?"Move physical slider  /  A: mode":"Touch to adjust trim  /  A: mode",0.38f,p_.muted,1.f);
            }
            if(bright){
                box(7,138,306,49,settings_==1?p_.raised:p_.panel);
                label(18,150,settingName(1),0.55f,p_.ink,200);label(225,151,settingValue(1),0.49f,p_.accent,72);
            }else for(int i=1;i<=2;++i){
                int y=133+(i-1)*35;rounded(7,y,306,32,8,settings_==i?p_.raised:p_.panel);
                label(18,y+6,settingName(i),0.50f,p_.ink,196);
                centered(215,y,90,32,settingValue(i),0.45f,p_.accent,1.f);
            }
            return;
        }
        int rows=groupRows();
        int rowH=rows==5?32:38;
        rounded(7,35,306,rows*rowH,10,p_.panel);
        for(int i=0;i<rows;i++){
            float y=35+i*rowH;
            if(settings_==i)box(8,y+1,304,rowH-2,p_.raised);
            label(18,y+6,settingName(i),0.54f,p_.ink,192);
            label(218,y+7,settingValue(i),0.47f,p_.accent,78);
            if(i<rows-1)rect(18,y+rowH-1,282,1,p_.border);
        }
    }
    void saveToggle(const char* path,bool state){message_=saveInt(path,state?1:0)?"Preference saved.":"Changed; SD save failed.";}
    void applyMediaGain(){audio_.setVolume(volume_.gain());movie_.setVolume(volume_.gain());}
    void toggleVolumeMode(){
        if(!preferencesReady())return;
        if(safeMode_){message_="Console sync unavailable in recovery.";dirty_=true;return;}
        volume_.setHardware(!volume_.hardware());invalidateVolumeRead();applyMediaGain();
        bool saved=saveInt(VolumeSyncFile,volume_.hardware()?1:0);
        message_=volume_.hardware()?"Console slider mode.":"Manual software trim.";
        if(!saved)message_+=" SD save failed.";
        dirty_=true;
    }
    void changeVolume(int v){
        if(!preferencesReady())return;
        if(volume_.hardware()){message_="Move the physical volume slider. A switches mode.";dirty_=true;return;}
        if(!volume_.setManual(v))return;
        applyMediaGain();
        message_=saveInt(VolumeFile,volume_.manual())?"Media trim saved.":"Applied; SD save failed.";dirty_=true;
    }
    void activateSetting(){
        if(settingsGroup_<0){if(settings_==5){openQuick();return;}settingsGroup_=settings_;settings_=0;message_.clear();dirty_=true;return;}
        if(!preferencesReady())return;
        switch(settingsGroup_){
            case 0: if(settings_==0)setBrightness(brightness_>=5?1:brightness_+1);else{clock24_=!clock24_;lastClock_=-1;statusElapsed_=1000;saveToggle(ClockFile,clock24_);} break;
            case 1: if(settings_==0)setTheme(!light_);else if(settings_==1)nextAccent();else if(settings_==3)toggleTypeface();else if(settings_==4){togglePerformance();}else{animations_=!animations_;if(!animations_){intro_.snap(0);gamePulse_.snap(1);homeFocus_.snap(home_);}saveToggle(MotionFile,animations_);}break;
            case 2: if(settings_==0)toggleIconOrientation();else if(settings_==1){sortDescending_=!sortDescending_;gamesCursor_={};rebuildGames();saveToggle(SortFile,sortDescending_);}else if(settings_==2){startGames_=!startGames_;saveToggle(StartupFile,startGames_);}else if(settings_==3){artwork_=!artwork_;clearArtworkCache();saveToggle(ArtworkFile,artwork_);}else{listLayout_=!listLayout_;gamesCursor_.clamp(gameEntries().size(),gameVisible());saveToggle(LayoutFile,listLayout_);}break;
            case 3: if(settings_==0)toggleVolumeMode();else if(settings_==1)cycleMusicMode();else {
                resumeEnabled_=!resumeEnabled_;saveToggle(ResumeEnabledFile,resumeEnabled_);
                if(!resumeEnabled_){std::remove(ResumeFile);std::remove((std::string(ResumeFile)+".tmp").c_str());std::remove((std::string(ResumeFile)+".old").c_str());}
            }break;
            case 4: if(settings_==0)requestAll();else if(settings_==1){refreshStorage();message_=storageKnown_?"SD capacity refreshed.":"SD capacity unavailable.";}else if(settings_==2)refreshBattery();else {openTool(ToolDiagnostics);}break;
        }
        dirty_=true;
    }
    void backSettings(){settings_=settingsGroup_;settingsGroup_=-1;message_.clear();dirty_=true;}
    void cycleMusicMode(){
        if(!preferencesReady())return;
        musicMode_=(musicMode_+1)%4;saveInt(AutoNextFile,musicMode_);
        dirty_=true;
    }
    void stopMusic(){audio_.stop();musicIndex_=-1;musicSecond_=0;albumReady_=false;dirty_=true;}
    void playMusic(int index){
        auto& entries=media_[1].entries;
        if(index<0||index>=static_cast<int>(entries.size())||!musicFile(entries[index].path))return;
        if(page_==Page::Media&&mediaTab_==1)mediaCursor_.select(index,entries.size(),mediaVisible());
        musicIndex_=index;musicSecond_=0;albumReady_=false;musicTags_={};
        audio_.setVolume(volume_.gain());std::string status;
        if(audio_.play(entries[index].path,status)){
            message_.clear();
            if(extension(entries[index].path)==".mp3")musicTags_=readMusicTags(entries[index].path);
            std::string art=entries[index].path;art.resize(art.size()-extension(art).size());art+=".jpg";
            std::vector<unsigned char> data;std::string err;
            if(artwork_&&!lowPower_&&readJpegImage(art,data,err)&&albumTexture_.init(ArtSize,ArtSize,ArtSize,ArtSize)){
                albumTexture_.upload(data.data());albumReady_=true;
            }
        }else{message_=status;musicIndex_=-1;}
        dirty_=true;
    }
    void nextMusic(int delta){
        if(pendingScans_&4u){message_="Music library is refreshing.";dirty_=true;return;}
        int n=static_cast<int>(media_[1].entries.size());
        int from=musicIndex_>=0?musicIndex_:mediaTab_==1?mediaCursor_.selected:(delta>0?-1:n);
        for(int i=from+delta;i>=0&&i<n;i+=delta)if(musicFile(media_[1].entries[i].path)){playMusic(i);return;}
        message_="End of music library.";dirty_=true;
    }
    void finishMusic(){
        if(audio_.status()!="Playback finished"){message_=audio_.status();musicIndex_=-1;return;}
        if(musicMode_==1)nextMusic(1);
        else if(musicMode_==2&&musicIndex_>=0)playMusic(musicIndex_);
        else if(musicMode_==3){
            std::vector<int> choices;
            for(int i=0;i<static_cast<int>(media_[1].entries.size());++i) if(i!=musicIndex_&&musicFile(media_[1].entries[i].path))choices.push_back(i);
            if(!choices.empty())playMusic(choices[std::rand()%choices.size()]);
            else if(musicIndex_>=0)playMusic(musicIndex_);
        }
    }
    void musicAction(){
        if(pendingScans_&4u){message_="Music library is refreshing.";dirty_=true;return;}
        if(audio_.active())audio_.togglePause();
        else if(!media_[1].entries.empty()){if(musicFile(media_[1].entries[mediaCursor_.selected].path))playMusic(mediaCursor_.selected);else message_="Choose an MP3 or WAV track."; }
        dirty_=true;
    }
    void activate() {
        if(pageScanning() && page_==Page::Media) return;
        switch(page_) {
            case Page::Home: if(home_==0)switchPage(Page::Games);else if(home_==3)openCamera();else if(home_==5){if(preferencesReady())openTool(ToolHub);}else if(home_==6)openWifi();else if(home_==7)openPower();else {setMediaTab(home_==4?2:home_-1);switchPage(Page::Media);} break;
            case Page::Games:
                launchSelected();
                break;
            case Page::Media:
                if(!mediaEntries().empty()) {
                    const auto& e=mediaEntries()[mediaCursor_.selected];
                    if(mediaTab_==1 && musicFile(e.path)) {
                        if(audio_.active()&&audio_.path()==e.path) { audio_.togglePause(); message_.clear(); }
                        else playMusic(mediaCursor_.selected);
                    } else if((mediaTab_==0&&(extension(e.path)==".uvm"||extension(e.path)==".mp4"||extension(e.path)==".m4v"))||(mediaTab_==2&&(extension(e.path)==".uim"||extension(e.path)==".jpg"||extension(e.path)==".jpeg")))openViewer(e);
                    else { message_=mediaTab_==0?"Use tools/prepare_media.py mp4 to convert movies.":mediaTab_==2?"Use tools/prepare_media.py photo to convert to .uim.":"Supported music: MP3 and PCM16 WAV."; }
                }
                break;
            case Page::Settings:
                activateSetting();
                break;
        }
    }
    void move(int delta) {
        launchPending_=false;message_.clear();
        if(page_==Page::Home) home_=std::clamp(home_+delta,0,HomeCount-1);
        else if(page_==Page::Games) {int old=gamesCursor_.selected;gamesCursor_.move(delta,static_cast<int>(gameEntries().size()),gameVisible());if(old!=gamesCursor_.selected){gamePulse_.snap(0);gamePulse_.retarget(1);}}
        else if(page_==Page::Media) mediaCursor_.move(delta,static_cast<int>(mediaEntries().size()),mediaVisible());
        else settings_=std::clamp(settings_+delta,0,groupRows()-1);
    }
    void touch(const touchPosition& t) {
        int x=t.px,y=t.py;
        if(y>=205) { switchPage(static_cast<Page>(std::clamp(x/80,0,3))); return; }
        if(page_==Page::Home){
            if(homeThemeHit(x,y)){setTheme(!light_);return;}
            
            int hit=homeTileHit(x,y);if(hit<0)return;
            home_=hit;activate();return;
        }
        if(page_==Page::Settings){
            if(settingsGroup_>=0&&y<28){backSettings();return;}
            if(x<7||x>=313)return;
            if(settingsGroup_<0){int item=settingsCategoryHit(x,y);if(item>=0){settings_=item;activateSetting();}return;}
            if(settingsGroup_==0||settingsGroup_==3){
                if(y>=34&&y<127){settings_=0;
                    if(settingsGroup_==3&&x>=211&&x<301&&y>=41&&y<66){toggleVolumeMode();return;}
                    if(y>=66&&y<=119){if(settingsGroup_==0)setBrightness(brightnessFromTouch(x));else changeVolume((std::clamp(x,48,272)-48)*100/224);}return;}
                if(settingsGroup_==0&&y>=138&&y<187){settings_=1;activateSetting();}
                if(settingsGroup_==3&&y>=133&&y<200&&(y-133)%35<32){settings_=1+(y-133)/35;activateSetting();}return;
            }
            int rowH=groupRows()==5?32:38;if(y>=35&&y<35+groupRows()*rowH){settings_=(y-35)/rowH;activateSetting();}
            return;
        }
        if(page_==Page::Games){
            if(y>=GameTabY&&y<GameTabY+GameTabHeight&&x>=GameTabX&&x<319){setGameTab(std::min(3,(x-GameTabX)/GameTabPitch));return;}
            if(y>=25&&y<40&&x>=7&&x<313){searchGames();return;}
            if(gameEntries().empty())return;
            int n=static_cast<int>(gameEntries().size());
            int i=listLayout_?listHit(x,y,gamesCursor_.first,n):gridHit(x,y,gridPageStart(gamesCursor_.selected,n),n);
            if(i<0)return;
            if(i==gamesCursor_.selected)activate();
            else {gamesCursor_.select(i,n,gameVisible());gamePulse_.snap(0);gamePulse_.retarget(1);launchPending_=false;message_.clear();}
            return;
        }
        if(y>=7&&y<35&&x>=8&&x<312){setMediaTab(std::min(2,(x-8)/101));return;}
        if(mediaTab_==1&&y>=164&&y<202&&x>=8&&x<313){
            switch(std::min(4,(x-8)/61)){case 0:nextMusic(-1);break;case 1:musicAction();break;case 2:stopMusic();break;case 3:nextMusic(1);break;case 4:cycleMusicMode();break;}return;
        }
        if(y<42||y>=42+39*mediaVisible()||x<8||x>=312||(y-42)%39>=35)return;
        int n=static_cast<int>(mediaEntries().size()),i=mediaCursor_.first+(y-42)/39;
        if(i>=n)return;
        if(mediaCursor_.selected==i)activate();else{mediaCursor_.select(i,n,mediaVisible());message_.clear();}
    }
    void input() {
        hidScanInput(); u32 down=hidKeysDown(), rep=hidKeysDownRepeat();
        constexpr u32 actionKeys=KEY_A|KEY_B|KEY_X|KEY_Y|KEY_L|KEY_R|KEY_SELECT|KEY_TOUCH|KEY_DUP|KEY_DDOWN|KEY_DLEFT|KEY_DRIGHT|KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_CPAD_LEFT|KEY_CPAD_RIGHT;
        if(down&actionKeys)userInputSeen_=true;
        if((down & actionKeys) || (rep & (KEY_DUP|KEY_DDOWN|KEY_CPAD_UP|KEY_CPAD_DOWN|KEY_DLEFT|KEY_DRIGHT|KEY_CPAD_LEFT|KEY_CPAD_RIGHT))){dirty_=true;navigationIdleMs_=0;}
        if(down&KEY_START) { if(transfer_.active()){transfer_.cancel();bootComplete("Transfer cancelled");toolMessage_=transfer_.message();dirty_=true;return;}running_=false; return; }
        if(powerOpen_){inputPower(down);return;}
        if(wifiOpen_){inputWifi(down);return;}
        if(cameraOpen_){inputCamera(down);return;}
        if(fontTrial_){
            if(down&KEY_B)finishFontTrial(false);
            else if(down&KEY_A)finishFontTrial(true);
            else if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);
                if(t.px>=8&&t.px<312&&t.py>=103&&t.py<150)finishFontTrial(true);
                else if(t.px>=8&&t.px<312&&t.py>=157&&t.py<205)finishFontTrial(false);
            }return;
        }
        if(useModernFont_&&(hidKeysHeld()&(KEY_SELECT|KEY_X))==(KEY_SELECT|KEY_X)&&(down&(KEY_SELECT|KEY_X))){
            resetTypeface();return;
        }
        if(quick_){inputQuick(down,rep);return;}
        if(tools_){inputTools(down,rep);return;}
        if(viewer_){
            if(down&KEY_B){closeViewer();return;}else if(down&KEY_A){viewerAction();return;}
            if(viewer_==2){if(down&KEY_DLEFT)stepPhoto(-1);else if(down&KEY_DRIGHT)stepPhoto(1);}
            if(viewer_==1&&movie_.isMp4()){
                if(down&KEY_X){if(!movie_.seek(0))message_="Restart failed";resumedMovie_=false;viewerImageDirty_=true;dirty_=true;return;}
                int delta=(down&KEY_DRIGHT?10:0)-(down&KEY_DLEFT?10:0);
                if(delta){int frame=std::clamp(static_cast<int>(movie_.frame())+delta*static_cast<int>(movie_.fps()),0,static_cast<int>(movie_.total())-1);movie_.seek(frame);viewerImageDirty_=true;dirty_=true;}
            }
            if(down&KEY_TOUCH){touchPosition t;hidTouchRead(&t);
                if(t.py>=105&&t.py<126&&t.px>=12&&t.px<=308&&viewer_==1&&movie_.isMp4()){movie_.seek(static_cast<unsigned>((t.px-12)*static_cast<double>(movie_.total()-1)/296));viewerImageDirty_=true;dirty_=true;}
                else if(t.py>=158&&t.py<201){if(t.px>=166)closeViewer();else if(t.px>=12)viewerAction();}
            }
            return;
        }
        if((down&KEY_B)&&!launchPending_&&pageScanning()&&(page_==Page::Games||page_==Page::Media)){cancelScans(page_==Page::Games?gameTabBits():(2u<<mediaTab_));return;}
        if((down&KEY_B)&&launchPending_){launchPending_=false;message_.clear();return;}
        // Dock tabs are touch-only; shoulder buttons page through the active collection.
        if(down&KEY_B){if(page_==Page::Settings&&settingsGroup_>=0)backSettings();return;}
        if(page_==Page::Games&&(down&(KEY_L|KEY_R))){
            int delta=(down&KEY_R?1:0)-(down&KEY_L?1:0);
            if(delta)move(delta*gameVisible());
            return;
        }
        if(down&KEY_Y) { if(page_==Page::Games) setGameTab((gameTab_+1)%4); if(page_==Page::Media) setMediaTab((mediaTab_+1)%3); }
        if(down&KEY_X) { if(page_==Page::Home){return;}else if(page_==Page::Media) requestMedia(mediaTab_); else if(page_==Page::Games) requestGameView(true); else requestAll(); }
        if((down&KEY_SELECT)&&page_==Page::Home){openCollection(3);return;}
        if((down&KEY_SELECT)&&page_==Page::Games){launchPending_=false;favoriteSelected();return;}
        if(page_==Page::Games||page_==Page::Home){if((down|rep)&(KEY_DLEFT|KEY_CPAD_LEFT))move(-1);if((down|rep)&(KEY_DRIGHT|KEY_CPAD_RIGHT))move(1);}
        if((down|rep)&(KEY_DUP|KEY_CPAD_UP)) move(page_==Page::Home?-HomeCols:page_==Page::Games?(listLayout_?-1:-GridCols):-1);
        if((down|rep)&(KEY_DDOWN|KEY_CPAD_DOWN)) move(page_==Page::Home?HomeCols:page_==Page::Games?(listLayout_?1:GridCols):1);
        if(page_==Page::Settings&&settings_==0&&(settingsGroup_==0||settingsGroup_==3)){
            int delta=((down|rep)&(KEY_DRIGHT|KEY_CPAD_RIGHT)?1:0)-((down|rep)&(KEY_DLEFT|KEY_CPAD_LEFT)?1:0);
            if(delta){if(settingsGroup_==0)setBrightness(std::clamp((brightness_?brightness_:3)+delta,1,5));else changeVolume(volume_.manual()+delta*5);}
        }
        if(page_==Page::Media&&mediaTab_==1){if(down&KEY_DLEFT)nextMusic(-1);else if(down&KEY_DRIGHT)nextMusic(1);if(down&KEY_SELECT)cycleMusicMode();}
        if(down&KEY_A) activate();
        if(down&KEY_TOUCH) { touchPosition t; hidTouchRead(&t); touch(t); }
        else if((hidKeysHeld()&KEY_TOUCH)&&page_==Page::Settings&&settings_==0&&(settingsGroup_==0||settingsGroup_==3)){
            touchPosition t;hidTouchRead(&t);
            if(t.py>=69&&t.py<=105&&t.px>=40&&t.px<=280){
                if(settingsGroup_==0&&lcd_){int v=brightnessFromTouch(t.px);if(v!=brightness_)setBrightness(v);}
                else if(settingsGroup_==3&&!volume_.hardware()){int v=std::clamp(((std::clamp<int>(t.px,48,272)-48)*20/224)*5,0,100);if(v!=volume_.manual())changeVolume(v);}
            }
        }
    }
    bool beginFrame(bool initial){
        if(!initial)return C3D_FrameBegin(C3D_FRAME_NONBLOCK);
        // Initial render gets a bounded retry window; no separate splash frame.
        for(int i=0;i<120;i++){if(C3D_FrameBegin(C3D_FRAME_NONBLOCK))return true;gspWaitForVBlank();}
        return false;
    }
    bool render(bool first=false) {
        // VBlank is already paced in the main loop. Never wait here for a busy GPU.
        if(!beginFrame(first)) return false;
        // Reserve >1500 glyphs for a single screen pair before adding new strings.
        if(cachedGlyphs_>2500) { textCache_.clear(); C2D_TextBufClear(text_); cachedGlyphs_=0; }
        // Each screen has its own target. Transfer only the screen that changed.
        if(dirty_ || topDirty_) {
            C2D_TargetClear(top_,p_.bg); C2D_SceneBegin(top_);
            if(powerOpen_)topPower();else if(wifiOpen_)topWifi();else if(cameraOpen_)topCamera();else if(quick_)topQuick();else if(fontTrial_){status();topFontTrial();}else if(viewer_)topViewer();else if(tools_){status();topTools();}else {switch(page_) { case Page::Home: topHome(); break; case Page::Games: topGames(); break; case Page::Media: status();topLibrary(true); break; case Page::Settings: status();topSettings(); break; }}
        }
        if(dirty_ || bottomDirty_) {
            C2D_TargetClear(bottom_,p_.bg); C2D_SceneBegin(bottom_);
            if(powerOpen_)bottomPower();else if(wifiOpen_)bottomWifi();else if(cameraOpen_)bottomCamera();else if(quick_)bottomQuick();else if(fontTrial_)bottomFontTrial();else if(viewer_)bottomViewer();else if(tools_)bottomTools();else {switch(page_) { case Page::Home: bottomHome(); break; case Page::Games: bottomGames(); break; case Page::Media: bottomList(true); break; case Page::Settings: bottomSettings(); break; }navigation();}
        }
        C3D_FrameEnd(0); if(fontTrial_&&!fontTrialSubmitted_){fontTrialSubmitted_=true;bootComplete("Optional font preview submitted");}if(fontApplyPending_){fontApplyPending_=false;bootComplete("Confirmed font frame submitted");}dirty_=topDirty_=bottomDirty_=false; return true;
    }
    void serviceStartup(){
        if(!startupPending_)return;
        StartupPreferences p;
        if(!startup_.take(p))return;
        startupPending_=false;
        if(p.recovery){
            if(cameraOpen_)closeCamera();
            safeMode_=true;lowPower_=true;animations_=false;artwork_=false;resumeEnabled_=false;volume_.setHardware(false);
        }else{
            light_=p.light;accent_=p.accent;p_=palette(light_,accent_);
            iconAlternate_=p.iconAlternate;volume_.setManual(p.volume);volume_.setHardware(p.sync);
            animations_=p.animations;lowPower_=p.fast;sortDescending_=p.descending;startGames_=p.startGames;clock24_=p.clock24;
            resumeEnabled_=p.resume;musicMode_=p.musicMode;artwork_=p.artwork;listLayout_=p.list;
            favorites_=std::move(p.favorites);recent_=std::move(p.recent);
        }
        // Never load the optional font automatically. Explicit preview remains
        // available, so a saved font cannot hold the first interactive frame.
        useModernFont_=false;lastClock_=-1;statusElapsed_=1000;gamePulse_.snap(1);
        rebuildGames();dirty_=true;
        if(startGames_&&!safeMode_&&!userInputSeen_&&page_==Page::Home&&!quick_)switchPage(Page::Games);
    }
public:
    u64 launchTarget()const{return launchTarget_;}
    u8 launchMedia()const{return launchMedia_;}
    bool shutdownRequested()const{return shutdownRequested_;}
    bool shutdownClean()const{return shutdownClean_;}
    bool run(bool recovering,bool forceSystemFont) {
        (void)forceSystemFont; // System font is always used at cold start.
        safeMode_=recovering;
        // First GPU frame uses only simple shapes and the system font: no SD catalogs,
        // media textures or optional hardware services have been initialized yet.
        bootLog("Creating render targets");
        top_=C2D_CreateScreenTarget(GFX_TOP,GFX_LEFT);bottom_=C2D_CreateScreenTarget(GFX_BOTTOM,GFX_LEFT);
        text_=C2D_TextBufNew(4096);
        if(!top_||!bottom_||!text_){bootLog("Render target or text buffer allocation failed");if(text_)C2D_TextBufDelete(text_);return false;}
        bootLog("Submitting first GPU Home frame");
        page_=Page::Home;dirty_=true;
        if(!render(true)){C2D_TextBufDelete(text_);bootLog("First GPU frame could not begin");return false;}
        gspWaitForVBlank();gspWaitForVBlank();
        bootLog("First GPU frame submitted");
        osTickCounterUpdate(&launchClock);
        firstHomeMs.store(static_cast<unsigned>(std::max(0.0,static_cast<double>(osTickCounterRead(&launchClock)))));
        // Start input immediately after the first Home frame. All startup SD
        // reads (including recovery marker and log rotation) are background.
        if(recovering){startupPending_=false;lowPower_=true;animations_=false;artwork_=false;resumeEnabled_=false;volume_.setHardware(false);}
        else if(!startup_.begin(readStartupPreferences)){
            startupPending_=false;safeMode_=true;animations_=false;artwork_=false;resumeEnabled_=false;volume_.setHardware(false);
            message_="Startup worker unavailable. Safe defaults.";
        }
        std::srand(static_cast<unsigned>(svcGetSystemTick()));
        hidSetRepeatParameters(16,4);
        aptHook(&hook_,lifecycle,this);
        // No automatic title scan on Home. Only explicit library access queues one.
        TickCounter timer{};osTickCounterStart(&timer);
        while(aptMainLoop()&&running_){
            gspWaitForVBlank();
            osTickCounterUpdate(&timer);
            double dt=std::clamp(osTickCounterRead(&timer),0.0,1000.0);
            serviceStartup();
            input();if(!running_)break;
            navigationIdleMs_=std::min(1000.0,navigationIdleMs_+std::min(dt,33.0));
            serviceDevice(dt);serviceWifi(dt);
            if(!cameraOpen_)activity(dt);
            serviceInstalled(dt);
            serviceHero();serviceCamera(dt);
            if(timerTool_.advance(dt)){if(tools_&&toolTab_==ToolTimer)topDirty_=true;if(timerTool_.finished()){message_="Timer finished.";topDirty_=true;}}
            if(viewer_==1&&movie_.tick(dt)){viewerImageDirty_=true;topDirty_=true;unsigned sec=movie_.frame()/movie_.fps();if(sec!=viewerSecond_||movie_.ended()){viewerSecond_=sec;bottomDirty_=true;}}
            if(audio_.active()){
                audio_.pump();
                if(!audio_.active()){dirty_=true;finishMusic();}
                else {unsigned second=audio_.seconds();if(second!=musicSecond_){musicSecond_=second;if(page_==Page::Media&&mediaTab_==1)topDirty_=true;}}
            }
            if(motion())homeFocus_.retarget(static_cast<float>(home_));else homeFocus_.snap(static_cast<float>(home_));
            bool moved=homeFocus_.advance(static_cast<float>(dt)),entered=intro_.advance(static_cast<float>(dt));gamePulse_.advance(static_cast<float>(dt));
            if(page_==Page::Home&&moved&&motion())bottomDirty_=true;
            if(motion()&&entered)topDirty_=true;
            if(tools_&&toolWait_>0)--toolWait_;
            if(tools_&&toolWait_==0){toolWait_=-2;scanTool();}
            if(transfer_.active()&&transferWait_>0)--transferWait_;
            if(transfer_.active()&&transferWait_==0){
                transfer_.pump();
                if(!transfer_.active()){bootComplete("Transfer ended");toolMessage_=transfer_.message();dirty_=true;if(transfer_.state()==CopyJob::State::Complete){if(transferWasStore_){cancelScans(16u);appsLoaded_=false;}requestToolScan();}}
                else if(++transferRefresh_>=8){transferRefresh_=0;topDirty_=true;}
            }
            // A loading message gets at least two VBlanks after its submitted frame.
            if(scanWait_>0)--scanWait_;
            if(!startupPending_&&!quick_&&!cameraOpen_&&!camera_.busy()&&!wifiOpen_&&!powerOpen_&&scanWait_==0&&(pendingScans_&~1u)&&!viewer_&&!fontTrial_&&!transfer_.active()&&(navigationIdleMs_>=30||((page_==Page::Games)&&gameEntries().empty())))scanOne();
            else if(!startupPending_&&!quick_&&!cameraOpen_&&!camera_.busy()&&!wifiOpen_&&!powerOpen_)pumpArtwork();
            if((dirty_||topDirty_||bottomDirty_)&&render()){
                if(pendingScans_&&!viewer_&&scanWait_<0)scanWait_=2;
                if(tools_&&toolWait_==-1)toolWait_=2;
                if(transfer_.active()&&transferWait_==-1)transferWait_=2;
            }
        }
        aptUnhook(&hook_);bool startupStopped=startup_.shutdown();bool standardStopped=standardBattery_.shutdown();bool exactStopped=exactBattery_.shutdown();bool wifiStopped=wifiJob_.shutdown();bool deviceStopped=device_.shutdown();bool cameraStopped=camera_.shutdown();bool titleWorkerStopped=installedWorker_.shutdown();bool heroStopped=heroJob_.shutdown();appsScan_.cancel();for(auto& job:mediaScanJobs_)job.cancel();transfer_.cancel();audio_.stop();rememberMovie();movie_.close();
        if(lcd_)gspLcdExit();
        if(C3D_FrameBegin(0)){for(auto& t:gameTextures_)t.release();mediaTexture_.release();mp4Texture_.release();mp4SharpTexture_.release();coverTexture_.release();backdropTexture_.release();wideBackdropTexture_.release();jpegPhotoTexture_.release();albumTexture_.release();cameraTexture_.release();C3D_FrameEnd(0);}
        C2D_TextBufDelete(text_);if(fontPreviewText_)C2D_TextBufDelete(fontPreviewText_);if(modernFont_)C2D_FontFree(modernFont_);if(startupStopped&&!startupPending_&&titleWorkerStopped){
            bool savedRecent=!recentDirty_||saveKeys(RecentFile,recent_);
            bool savedFaves=!favoritesDirty_||saveKeys(FavesFile,favorites_);
            bootComplete("Clean exit");
            shutdownClean_=savedRecent&&savedFaves&&standardStopped&&exactStopped&&wifiStopped&&deviceStopped&&cameraStopped&&heroStopped;
        }return true;
    }
};
}
int main(){
    osTickCounterStart(&launchClock);
    gfxInitDefault();gfxSet3D(false);gfxSetWide(false);
    hidScanInput();
    if(hidKeysHeld()&KEY_L){ultra::recoveryConsole("L held during startup");gfxExit();return 0;}
    bool forceSystemFont=(hidKeysHeld()&KEY_X)!=0;
    bool recovering=(hidKeysHeld()&KEY_Y)!=0;
    if(recovering)forceSystemFont=true;
    ultra::bootLog("Initializing Citro3D");
    if(!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE)){ultra::bootLog("Citro3D init failed");ultra::recoveryConsole("Graphics initialization failed");gfxExit();return 1;}
    ultra::bootLog("Initializing Citro2D");
    if(!C2D_Init(C2D_DEFAULT_MAX_OBJECTS)){ultra::bootLog("Citro2D init failed");C3D_Fini();ultra::recoveryConsole("2D initialization failed");gfxExit();return 1;}
    C2D_Prepare();
    bool ok=false,power=false,clean=false;u64 target=0;u8 media=0;{App app;ok=app.run(recovering,forceSystemFont);power=app.shutdownRequested();clean=app.shutdownClean();target=app.launchTarget();media=app.launchMedia();}
    C2D_Fini();C3D_Fini();
    if(target&&!power){
        // Installable launcher uses the normal application-jump path, only
        // after Solis has closed media and all background work safely.
        bool homeRegistered=false;
        if(clean&&!ultra::isSolisTitle(target)&&R_SUCCEEDED(APT_IsRegistered(aptGetMenuAppID(),&homeRegistered))&&homeRegistered){
            aptSetChainloader(target,media);
        }else{
            consoleInit(GFX_BOTTOM,nullptr);
            std::printf("Solis has closed.\n\nGame handoff unavailable.\nOpen the game from HOME Menu.\n\nB / START: return to launcher.\n");
            while(aptMainLoop()){hidScanInput();if(hidKeysDown()&(KEY_B|KEY_START))break;gspWaitForVBlank();}
        }
    }
    if(power){
        // No forced shutdown or firmware hooks. Request only after clean exit.
        srvSetBlockingPolicy(false);
        bool requested=false;
        if(clean&&ultra::serviceAvailable("ptm:sysm")&&R_SUCCEEDED(ptmSysmInit())){
            requested=R_SUCCEEDED(PTMSYSM_ShutdownAsync(3ULL*1000*1000*1000));
            ptmSysmExit();
        }
        if(!requested){
            consoleInit(GFX_BOTTOM,nullptr);
            std::printf("Solis has closed.\n\nPower-off request unavailable.\nPress the physical POWER button\nand choose Power Off.\n\nB / START: return to launcher.\n");
            while(aptMainLoop()){hidScanInput();if(hidKeysDown()&(KEY_B|KEY_START))break;gspWaitForVBlank();}
        }
    }
    if(!ok)ultra::recoveryConsole("Solis could not create the Home screen");
    gfxExit();return ok?0:1;
}

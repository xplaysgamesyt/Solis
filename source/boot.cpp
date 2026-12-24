#include "boot.hpp"
#include "solis.hpp"
#include <cstdio>
#include <atomic>
#include <cstring>
#include <sys/stat.h>
namespace ultra {
namespace {
constexpr const char* logPath="sdmc:/solis/boot.log";
constexpr const char* prevPath="sdmc:/solis/boot-prev.log";
constexpr const char* pendingPath="sdmc:/solis/render-pending-v11.txt";
bool guarded=false;
std::atomic<bool> logReady{false};
void appendLog(const char* stage){FILE* f=std::fopen(logPath,"ab");if(f){if(std::ftell(f)<16384)std::fprintf(f,"%s\n",stage);std::fclose(f);}}
constexpr const char* safePath="sdmc:/solis/recovery.txt";
// Tiny original 5x7 lettering, rendered before any Citro3D/Citro2D setup.
constexpr unsigned char letters[5][7]={
    {15,16,16,14,1,1,30}, // S
    {14,17,17,17,17,17,14}, // O
    {16,16,16,16,16,16,31}, // L
    {31,4,4,4,4,4,31}, // I
    {15,16,16,14,1,1,30}
};
void pixel(u8* fb,unsigned width,int x,int y,unsigned r,unsigned g,unsigned b){
    if(!fb||x<0||x>=static_cast<int>(width)||y<0||y>=240)return;
    auto off=3u*(static_cast<unsigned>(x)*240+239-static_cast<unsigned>(y));
    fb[off]=static_cast<u8>(b);fb[off+1]=static_cast<u8>(g);fb[off+2]=static_cast<u8>(r);
}
void block(u8* fb,unsigned w,int x,int y,int sx,int sy,unsigned r,unsigned g,unsigned b){
    for(int j=0;j<sy;j++)for(int i=0;i<sx;i++)pixel(fb,w,x+i,y+j,r,g,b);
}
void drawRaw(gfxScreen_t screen,unsigned w){
    u8* fb=gfxGetFramebuffer(screen,GFX_LEFT,nullptr,nullptr);
    if(!fb)return;
    for(unsigned x=0;x<w;x++)for(int y=0;y<240;y++)pixel(fb,w,x,y,17+10*x/w,25+12*y/240,24+9*x/w);
    int scale=5,left=(static_cast<int>(w)-29*scale)/2,top=90;
    for(int n=0;n<5;n++)for(int yy=0;yy<7;yy++)for(int xx=0;xx<5;xx++)
        if(letters[n][yy]&(1u<<(4-xx)))block(fb,w,left+(n*6+xx)*scale,top+yy*scale,scale,scale,244,247,241);
    block(fb,w,static_cast<int>(w)/2-34,147,68,4,145,221,186);
}
void showLog(bool prior=false){
    FILE* f=std::fopen(prior?prevPath:logPath,"rb");
    if(!f){std::printf("No boot log yet.\n");return;}
    // Bounded log display; scroll via console as needed. Never print arbitrary control bytes.
    char line[97];unsigned count=0;
    while(count++<22&&std::fgets(line,sizeof line,f)){
        for(char& c:line){if(c=='\0')break;if(c!='\n'&&(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)>126))c='?';}
        std::printf("%s",line);
    }
    std::fclose(f);
}
}
void drawBootSplash(){
    // gfxInitDefault uses BGR8; this software-rendered splash is independent of GPU setup.
    drawRaw(GFX_TOP,400);drawRaw(GFX_BOTTOM,320);
    gfxFlushBuffers();gfxSwapBuffers();gspWaitForVBlank();gspWaitForVBlank();
}
bool startBootLog(){
    mkdir("sdmc:/solis",0777);
    bool interrupted=loadInt(pendingPath,0,0,1)==1;
    bool recovery=loadInt(safePath,0,0,1)==1;
    // Rotate only our own logs. Keep the previous failed stage for diagnosis.
    std::remove(prevPath);std::rename(logPath,prevPath);
    FILE* f=std::fopen(logPath,"wb");if(f){std::fputs("Solis " SOLIS_VERSION "\nCPU splash displayed\n",f);std::fclose(f);}
    if(interrupted)appendLog("Previous render initialization interrupted: safe Home");
    if(recovery){appendLog("Recovery requested: ignore preferences");saveInt(safePath,0);}
    // Graphics are already initialized in the default safe typeface.
    // Keep recovery for explicitly guarded optional font trials.
    appendLog("First Home frame already submitted; reading preferences");
    if(interrupted)saveInt(pendingPath,0);
    logReady.store(true,std::memory_order_release);
    return interrupted||recovery;
}
void bootLog(const char* stage){if(logReady.load(std::memory_order_acquire))appendLog(stage);}
void bootPending(const char* stage){bootLog(stage);}
void bootGuard(const char* stage){bootLog(stage);guarded=true;saveInt(pendingPath,1);}
void bootComplete(const char* stage){bootLog(stage);if(guarded){guarded=false;saveInt(pendingPath,0);}}
bool serviceAvailable(const char* name){
    // A loader-provided handle also works without a registered system port.
    if(envGetHandle(name))return true;
    bool registered=false;
    return R_SUCCEEDED(srvIsServiceRegistered(&registered,name))&&registered;
}
void recoveryConsole(const char* reason){
    PrintConsole top{},bottom{};
    consoleInit(GFX_TOP,&top);consoleInit(GFX_BOTTOM,&bottom);
    consoleSelect(&top);std::printf("SOLIS " SOLIS_VERSION "  |  RECOVERY\n\n%s\n\nBoot log:\n",reason);showLog();
    consoleSelect(&bottom);
    std::printf("Recovery uses the software console.\nNo 3D GPU or media services.\n\nA: safe Home on next launch\nX: current log  Y: previous log\nSTART / B: return to launcher\n\nCold launch uses System font\nHold Y on launch: safe Home\n\nLogs are in SD:/solis/boot.log\nand boot-prev.log.\nNo games or system files changed.\n");
    while(aptMainLoop()){
        hidScanInput();u32 down=hidKeysDown();
        if(down&(KEY_START|KEY_B))break;
        if(down&KEY_A){mkdir("sdmc:/solis",0777);std::printf(saveInt(safePath,1)?"Safe launch requested. Exit and reopen Solis.\n":"Could not save request.\n");}
        if(down&(KEY_X|KEY_Y)){consoleSelect(&top);consoleClear();bool prior=(down&KEY_Y)!=0;std::printf(prior?"Previous boot log:\n":"Current boot log:\n");showLog(prior);consoleSelect(&bottom);}
        gspWaitForVBlank();
    }
}
}

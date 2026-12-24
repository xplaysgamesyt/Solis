#include "solis.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cmath>
namespace ultra {
TextPlacement fitTextInBox(float x,float y,float w,float h,float textWidth,float textHeight,float scale,float padding){
    if(w<=0||h<=0||textWidth<=0||textHeight<=0||scale<=0)return {x+w/2,y+h/2,0};
    float px=std::min(padding,w/4),py=std::min(padding,h/4);
    scale=std::max(0.f,std::min({scale,(w-2*px)/textWidth,(h-2*py)/textHeight}));
    return {x+(w-textWidth*scale)/2.f,y+(h-textHeight*scale)/2.f,scale};
}

CoverPlacement coverPlacement(float sw,float sh,float w,float h){
    if(sw<=0||sh<=0||w<=0||h<=0)return {};
    float scale=std::max(w/sw,h/sh);
    float dw=sw*scale,dh=sh*scale;
    return {(w-dw)/2,(h-dh)/2,dw,dh};
}
bool homeThemeHit(int x,int y){return x>=238&&x<312&&y>=3&&y<29;}
int settingsCategoryHit(int x,int y){return x>=7&&x<313&&y>=29&&y<197?(y-29)/28:-1;}
QuickTarget quickHit(int x,int y){
    if(x>=238&&x<312&&y>=3&&y<29)return {QuickCount,-1};
    if(x>=8&&x<312&&y>=32&&y<68){
        return {QuickBrightness,x>=156?1+std::clamp((x-156)/30,0,4):-1};
    }
    if(x>=8&&x<312&&y>=72&&y<108){
        return {QuickVolume,x>=156?std::clamp(((x-156)*20+74)/148,0,20)*5:-1};
    }
    if(x<8||x>=312||y<112||y>=240||(x-8)%156>=148||(y-112)%32>=29)return {};
    int row=(y-112)/32,col=(x-8)/156;
    return {QuickTheme+row*2+col,-1};
}
int homeTileHit(int x,int y){
    if(x<8||x>=312||y<32||y>=198||(x-8)%78>=70||(y-32)%83>=74)return -1;
    return HomeCols*((y-32)/83)+(x-8)/78;
}
int wifiHit(int x,int y){
    if(x>=238&&x<312&&y>=3&&y<29)return 3;
    if(x<8||x>=312||y<45||y>=198||(y-45)%51>=46)return -1;
    return (y-45)/51;
}
int powerHit(int x,int y){
    if(y<126||y>=184)return -1;
    if(x>=8&&x<154)return 0;
    if(x>=166&&x<312)return 1;
    return -1;
}
CameraAction cameraHit(int x,int y){
    auto in=[&](int a,int b,int w,int h){return x>=a&&x<a+w&&y>=b&&y<b+h;};
    if(in(238,5,74,27))return CameraAction::Back;
    if(in(8,43,92,28))return CameraAction::Grid;
    if(in(220,43,92,28))return CameraAction::Timer;
    if(in(105,43,110,28))return CameraAction::Quality;
    if(in(18,111,72,56))return CameraAction::Gallery;
    if(in(230,111,72,56))return CameraAction::Flip;
    if(x>=122&&x<=198&&y>=101&&y<=177&&(x-160)*(x-160)+(y-139)*(y-139)<=38*38)return CameraAction::Shutter;
    return CameraAction::None;
}

int gridPageStart(int selected,int count){return count<=0?0:std::clamp(selected,0,count-1)/GridCount*GridCount;}
int gridHit(int x,int y,int first,int count){
    // Renderer uses x=7+78*col, y=42+53*row, 72x51 card.
    if(x<7||x>=319||y<42||y>=201||(x-7)%78>=72||(y-42)%53>=51)return -1;
    int index=first+((y-42)/53)*GridCols+(x-7)/78;
    return index>=0&&index<count?index:-1;
}
int listHit(int x,int y,int first,int count){
    if(x<7||x>=313||y<42||y>=198||(y-42)%39>=36)return -1;
    int i=first+(y-42)/39;return i>=0&&i<count?i:-1;
}
void SessionTimer::setMode(unsigned seconds){preset_=std::min(seconds,3600u);reset();}
void SessionTimer::reset(){elapsed_=0;running_=finished_=false;}
void SessionTimer::toggle(){if(finished_)reset();running_=!running_;}
unsigned SessionTimer::displayedSeconds()const{
    if(preset_)return static_cast<unsigned>(std::ceil(std::max(0.0,preset_*1000.0-elapsed_)/1000));
    return static_cast<unsigned>(elapsed_/1000);
}
bool SessionTimer::advance(double ms){
    if(!running_||!std::isfinite(ms)||ms<=0)return false;
    unsigned old=displayedSeconds();
    double limit=preset_?preset_*1000.0:359999000.0;
    elapsed_=std::min(limit,elapsed_+ms);
    if(elapsed_>=limit){running_=false;finished_=true;}
    return old!=displayedSeconds()||finished_;
}
std::string durationLabel(unsigned seconds){char out[24];std::snprintf(out,sizeof out,"%02u:%02u:%02u",seconds/3600,seconds/60%60,seconds%60);return out;}
int batterySections(int p){return p<0?0:std::clamp((p+24)/25,0,4);}
int batteryEstimate(int l){static const int values[]={0,5,15,40,70,100};return l>=0&&l<=5?values[l]:-1;}
int brightnessFromTouch(int x){return 1+std::clamp((x-48+29)/56,0,4);}
std::string foldSearch(std::string s){for(char& c:s)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return s;}
bool matchesSearch(const std::string& name,const std::string& path,const std::string& query){auto q=foldSearch(query);return q.empty()||foldSearch(name).find(q)!=std::string::npos||foldSearch(path).find(q)!=std::string::npos;}
int loadInt(const std::string& path,int fallback,int lo,int hi){FILE* f=std::fopen(path.c_str(),"rb");if(!f)return fallback;int n;char extra;bool ok=std::fscanf(f,"%d %c",&n,&extra)==1;std::fclose(f);return ok&&n>=lo&&n<=hi?n:fallback;}
bool saveInt(const std::string& path,int v){std::string tmp=path+".tmp";FILE* f=std::fopen(tmp.c_str(),"wb");if(!f)return false;bool ok=std::fprintf(f,"%d\n",v)>0;if(std::fclose(f))ok=false;if(ok&&std::rename(tmp.c_str(),path.c_str())==0)return true;if(ok){f=std::fopen(path.c_str(),"wb");ok=f!=nullptr;if(f){ok=std::fprintf(f,"%d\n",v)>0;if(std::fclose(f))ok=false;}}std::remove(tmp.c_str());return ok;}
}

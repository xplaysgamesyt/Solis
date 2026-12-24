#pragma once
#include <string>
#include <cstdint>
namespace ultra {
struct TextPlacement {float x=0,y=0,scale=0;};
TextPlacement fitTextInBox(float x,float y,float w,float h,float textWidth,float textHeight,float scale,float padding=3.f);
// Shell geometry is shared by the renderer and the input tests.
struct CoverPlacement {float x=0,y=0,w=0,h=0;};
CoverPlacement coverPlacement(float sourceWidth,float sourceHeight,float width,float height);
bool homeThemeHit(int x,int y);
int settingsCategoryHit(int x,int y);
enum QuickItem {QuickBrightness,QuickVolume,QuickTheme,QuickPerformance,QuickFaves,QuickRecent,QuickStorage,QuickMusic,QuickWifi,QuickPower,QuickCount};
struct QuickTarget {int item=-1,value=-1;};
QuickTarget quickHit(int x,int y); // back = QuickCount

constexpr int HomeCols=4,HomeCount=8;
int wifiHit(int x,int y); // 0..2 actions, 3 back
int powerHit(int x,int y); // 0 cancel, 1 confirm, -1 no action
int homeTileHit(int x,int y);
enum class CameraAction {None,Back,Grid,Timer,Gallery,Flip,Shutter,Quality};
CameraAction cameraHit(int x,int y);
constexpr int GameTabX=7,GameTabPitch=78,GameTabY=5,GameTabHeight=19;
constexpr int GridCols=4,GridRows=3,GridCount=GridCols*GridRows;
int gridPageStart(int selected,int count);
int gridHit(int x,int y,int first,int count);
int listHit(int x,int y,int first,int count);
class SessionTimer {
public:
    void setMode(unsigned seconds); // zero = stopwatch, otherwise countdown
    void toggle();
    void reset();
    void pause(){running_=false;}
    bool advance(double milliseconds);
    unsigned displayedSeconds()const;
    unsigned preset()const{return preset_;}
    bool running()const{return running_;}
    bool finished()const{return finished_;}
private:
    double elapsed_=0;
    unsigned preset_=0;
    bool running_=false,finished_=false;
};
std::string durationLabel(unsigned seconds);
int batterySections(int percentage);
int batteryEstimate(int level);
int brightnessFromTouch(int x);
std::string foldSearch(std::string s);
bool matchesSearch(const std::string& name,const std::string& path,const std::string& query);
int loadInt(const std::string& path,int fallback,int lo,int hi);
bool saveInt(const std::string& path,int value);
}

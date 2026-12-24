#include "ultra_core.hpp"
#include "media_format.hpp"
#include "mp4_reader.hpp"
#include "jpeg_image.hpp"
#include "solis.hpp"
#include <zlib.h>
#include <algorithm>
#include <set>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
using namespace ultra;
namespace fs=std::filesystem;
static void write(const fs::path& path,const std::string& data) { std::ofstream f(path,std::ios::binary); f<<data; }
static void u16(std::vector<unsigned char>& b,unsigned n) { b.push_back(n&255); b.push_back((n>>8)&255); }
static void u32(std::vector<unsigned char>& b,unsigned n) { u16(b,n&65535); u16(b,n>>16); }
static void tag(std::vector<unsigned char>& b,const char* s) { b.insert(b.end(),s,s+4); }
static std::vector<unsigned char> wav(unsigned bits=16,unsigned channels=2,unsigned rate=22050) {
    std::vector<unsigned char> b;
    tag(b,"RIFF"); u32(b,48); tag(b,"WAVE");
    tag(b,"fmt "); u32(b,16); u16(b,1); u16(b,channels); u32(b,rate); u32(b,rate*channels*bits/8); u16(b,channels*bits/8); u16(b,bits);
    // Odd-sized ancillary chunk tests RIFF chunk padding.
    tag(b,"JUNK"); u32(b,1); b.push_back(7); b.push_back(0);
    tag(b,"data"); u32(b,2*channels); for(unsigned i=0;i<2*channels;i++) b.push_back(0);
    unsigned n=static_cast<unsigned>(b.size()-8); for(int i=0;i<4;i++) b[4+i]=(n>>(i*8))&255;
    return b;
}
static bool parse(const std::vector<unsigned char>& b,WavInfo& info,std::string& err) {
    FILE* f=std::tmpfile(); assert(f); assert(std::fwrite(b.data(),1,b.size(),f)==b.size());
    bool ok=readWavInfo(f,info,err); if(ok) assert(std::ftell(f)==static_cast<long>(info.offset));
    std::fclose(f); return ok;
}
int main() {
    assert(extension("folder/A.MP4")==".mp4"); assert(extension("a.b/test").empty());
    assert(formatSize(1024)=="1.0 KiB"); assert(formatSize(1024*1024)=="1.0 MiB");
    assert(uiText("abcdef",4)=="a..."); assert(uiText("abc\n") == "abc?");
    Motion motion; motion.retarget(2); assert(motion.advance(35)); assert(motion.value>0&&motion.value<2);
    float before=motion.value; motion.retarget(1); assert(motion.value==before); assert(!motion.advance(-5));
    assert(motion.advance(140)&&motion.value==1); assert(!motion.advance(16));
    Motion fast, slow; fast.retarget(2); slow.retarget(2);
    for(int i=0;i<8;i++) fast.advance(10);
    for(int i=0;i<4;i++) slow.advance(20);
    assert(fast.value==slow.value); fast.snap(0); assert(fast.value==0&&!fast.advance(16));
    Cursor c; c.move(100,10,4); assert(c.selected==9&&c.first==6);
    c.move(-20,10,4); assert(c.selected==0&&c.first==0);
    c.select(5,10,4); assert(c.selected==5&&c.first==2);
    c.clamp(1,4); assert(c.selected==0&&c.first==0); c.clamp(0,4); assert(c.selected==0);
    char temp[]="/tmp/ultraos-tests-XXXXXX"; assert(mkdtemp(temp)); fs::path dir=temp;
    fs::create_directories(dir/"sub"/"deeper");
    write(dir/"z.WAV","test"); write(dir/"A.wav","test2"); write(dir/"sub"/"b.wav","x"); write(dir/"sub"/"deeper"/"c.wav","x"); write(dir/".hidden.wav","x"); write(dir/"not.wav.bak","x");
    auto s=scanFiles(dir.string(),{".wav"}); assert(s.available&&!s.capped&&s.entries.size()==3); assert(s.entries[0].name=="A"&&s.entries[1].name=="b"&&s.entries[2].name=="z"); assert(s.entries[0].size==5);
    assert(scanFiles((dir/"missing").string(),{".wav"}).available==false);
    auto theme=(dir/"theme.txt").string(); assert(!loadLightTheme(theme)); assert(saveLightTheme(theme,true)); assert(loadLightTheme(theme)); assert(saveLightTheme(theme,false)); assert(!loadLightTheme(theme));
    for(unsigned i=0;i<MAX_FILES+5;i++) write(dir/(std::to_string(i)+".mp4"),"x");
    auto cap=scanFiles(dir.string(),{".mp4"}); assert(cap.capped&&cap.entries.size()==MAX_FILES);
    WavInfo info; std::string err; auto b=wav(); assert(parse(b,info,err)); assert(info.channels==2&&info.rate==22050&&info.frames()==1&&info.bits==16);
    assert(parse(wav(16,1,48000),info,err)&&info.frames()==1);
    assert(!parse(wav(8),info,err)&&!err.empty()); assert(!parse(wav(16,3),info,err)); assert(!parse(wav(16,2,96000),info,err));
    b.pop_back(); assert(!parse(b,info,err)); assert(!parse({0,1,2},info,err));
    // Tiled RGB565 addresses form an exact permutation.
    std::set<std::size_t> indices;
    for(unsigned y=0;y<VideoHeight;y++)for(unsigned x=0;x<VideoWidth;x++)indices.insert(tiledIndex(x,y,VideoWidth));
    assert(indices.size()==VideoWidth*VideoHeight&&*indices.begin()==0&&*indices.rbegin()==VideoWidth*VideoHeight-1);
    assert(tiledIndex(1,0,64)==1&&tiledIndex(0,1,64)==2&&tiledIndex(8,0,64)==64);
    std::vector<unsigned char> smdh(SmdhBytes);smdh[0]='S';smdh[1]='M';smdh[2]='D';smdh[3]='H';
    std::string expected="Test application";
    for(unsigned i=0;i<expected.size();i++)smdh[0x208+i*2]=expected[i];
    // Asymmetric test pixel: corrected SMDH orientation and reversible toggle.
    smdh[0x24c0]=0x34;smdh[0x24c1]=0x12;
    std::string name;std::vector<std::uint16_t> icon;
    assert(parseSmdh(smdh.data(),smdh.size(),name,icon)&&name==expected&&icon.size()==4096&&icon[tiledIndex(0,0,64)]==0x1234);
    auto corrected=icon;flipGameIcon(icon);assert(icon[tiledIndex(0,63,64)]==0x1234);flipGameIcon(icon);assert(icon==corrected);
    // Full 64x64 texture has no zero padding when source is nonzero.
    for(unsigned y=0;y<48;y++)for(unsigned x=0;x<48;x++){auto p=0x24c0+2*tiledIndex(x,y,48);smdh[p]=static_cast<unsigned char>(1+y);smdh[p+1]=1;}
    assert(parseSmdh(smdh.data(),smdh.size(),name,icon));
    for(unsigned y=0;y<64;y++)for(unsigned x=0;x<64;x++)assert(icon[tiledIndex(x,y,64)]!=0);
    assert(icon[tiledIndex(0,0,64)]==0x0101&&icon[tiledIndex(63,63,64)]==0x0130);
    // A black/white edge must produce intermediate colour, not nearest-neighbour stepping.
    for(unsigned y=0;y<48;y++)for(unsigned x=0;x<48;x++){auto p=0x24c0+2*tiledIndex(x,y,48);smdh[p]=smdh[p+1]=x<24?0:255;}
    assert(parseSmdh(smdh.data(),smdh.size(),name,icon));
    assert(icon[tiledIndex(0,0,64)]==0&&icon[tiledIndex(63,0,64)]==0xffff);
    assert(icon[tiledIndex(31,0,64)]>0&&icon[tiledIndex(32,0,64)]<0xffff);
    corrected=icon;flipGameIcon(icon);assert(icon[tiledIndex(0,0,64)]==corrected[tiledIndex(0,63,64)]);flipGameIcon(icon);assert(icon==corrected);
    assert(!parseSmdh(smdh.data(),20,name,icon));
    std::vector<unsigned char> hb(44);hb[0]='3';hb[1]='D';hb[2]='S';hb[3]='X';hb[4]=44;hb[32]=44;hb[36]=SmdhBytes&255;hb[37]=SmdhBytes>>8;
    hb.insert(hb.end(),smdh.begin(),smdh.end());write(dir/"metadata.3dsx",std::string(hb.begin(),hb.end()));
    assert(readHomebrewSmdh((dir/"metadata.3dsx").string(),name,icon)&&name==expected);
    std::vector<std::string> keys;assert(toggleKey(keys,"a"));assert(toggleKey(keys,"b"));assert(!toggleKey(keys,"a"));recordRecent(keys,"c");recordRecent(keys,"b");assert(keys.size()==2&&keys[0]=="b"&&keys[1]=="c");
    auto keysFile=(dir/"keys.txt").string();assert(saveKeys(keysFile,keys)&&loadKeys(keysFile)==keys);
    std::vector<unsigned char> raw(TextureBytes);for(unsigned i=0;i<raw.size();i++)raw[i]=i%251;
    uLongf packedSize=compressBound(raw.size());std::vector<unsigned char> packed(packedSize);assert(compress2(packed.data(),&packedSize,raw.data(),raw.size(),3)==Z_OK);packed.resize(packedSize);
    std::vector<unsigned char> movie;tag(movie,"UVM1");u16(movie,1);u16(movie,VideoWidth);u16(movie,VideoHeight);u16(movie,VideoFps);u32(movie,VideoRate);u32(movie,1);u32(movie,1);u32(movie,0);u32(movie,0);assert(movie.size()==32);
    u32(movie,packed.size());movie.insert(movie.end(),packed.begin(),packed.end());movie.insert(movie.end(),AudioBytes,0);
    FILE* mf=std::tmpfile();assert(mf);assert(std::fwrite(movie.data(),1,movie.size(),mf)==movie.size());std::rewind(mf);
    MovieHeader mh;std::vector<unsigned char> frame,pcm(AudioBytes);assert(readMovieHeader(mf,mh,err)&&mh.frames==1&&mh.audio&&readMovieFrame(mf,frame,pcm.data(),err)&&frame==raw);assert(!readMovieFrame(mf,frame,pcm.data(),err));std::fclose(mf);
    std::vector<unsigned char> photo;tag(photo,"UIM1");u16(photo,VideoWidth);u16(photo,VideoHeight);u32(photo,packed.size());photo.insert(photo.end(),packed.begin(),packed.end());
    write(dir/"photo.uim",std::string(photo.begin(),photo.end()));assert(readPhoto((dir/"photo.uim").string(),frame,err)&&frame==raw);
    photo.pop_back();write(dir/"truncated.uim",std::string(photo.begin(),photo.end()));assert(!readPhoto((dir/"truncated.uim").string(),frame,err));
    FILE* demo=std::fopen("sd-card/ultraos/media/movies/UltraOS demo.uvm","rb");assert(demo);
    assert(readMovieHeader(demo,mh,err)&&mh.frames==36&&mh.audio);
    bool nonzeroAudio=false;for(unsigned i=0;i<mh.frames;i++){assert(readMovieFrame(demo,frame,pcm.data(),err));nonzeroAudio|=std::any_of(pcm.begin(),pcm.end(),[](auto n){return n!=0;});}
    assert(nonzeroAudio&&std::fgetc(demo)==EOF);std::fclose(demo);
    assert(readPhoto("sd-card/ultraos/media/photos/UltraOS demo.uim",frame,err)&&frame.size()==TextureBytes);
    FILE* mp4=std::fopen("sd-card/ultraos/media/movies/UltraOS 30fps.mp4","rb");assert(mp4);
    Mp4Reader reader;bool opened=reader.open(mp4,mh,err);if(!opened)std::cerr<<err<<"\n";assert(opened&&mh.frames==60&&mh.fps==30&&mh.audio&&mh.audioBytes()==1600);
    nonzeroAudio=false;
    for(unsigned i=0;i<mh.frames;i++){bool ok=reader.read(mp4,i,frame,pcm.data(),err);if(!ok)std::cerr<<err<<"\n";assert(ok&&frame.size()==Mp4TextureBytes);nonzeroAudio|=std::any_of(pcm.begin(),pcm.begin()+mh.audioBytes(),[](auto n){return n!=0;});}
    assert(nonzeroAudio&&!reader.read(mp4,mh.frames,frame,pcm.data(),err));
    assert(reader.read(mp4,45,frame,pcm.data(),err));auto seekFrame=frame;
    assert(reader.read(mp4,3,frame,pcm.data(),err));assert(reader.read(mp4,45,frame,pcm.data(),err)&&frame==seekFrame);std::fclose(mp4);
    FILE* sharp=std::fopen("tests/fixtures/sharp.mp4","rb");assert(sharp);
    assert(reader.open(sharp,mh,err)&&reader.sharp()&&reader.width()==400&&reader.height()==224&&mh.fps==20&&mh.frames==4&&!mh.audio);
    for(unsigned i=0;i<mh.frames;++i)assert(reader.read(sharp,i,frame,pcm.data(),err)&&frame.size()==Mp4SharpTextureBytes);
    assert(reader.read(sharp,0,frame,pcm.data(),err));auto sharpFirst=frame;
    assert(reader.read(sharp,3,frame,pcm.data(),err)&&reader.read(sharp,0,frame,pcm.data(),err)&&frame==sharpFirst);std::fclose(sharp);
    FILE* bad=std::tmpfile();assert(bad);assert(std::fwrite("not a movie",1,11,bad)==11);assert(!reader.open(bad,mh,err));std::fclose(bad);
    for(int count=1;count<257;count++)for(int selection=0;selection<count;selection++){
        int first=gridPageStart(selection,count);assert(first%GridCount==0&&selection>=first&&selection<first+GridCount);
        int i=selection-first;assert(gridHit(8+(i%4)*78,44+(i/4)*53,first,count)==selection);
    }
    assert(gridHit(0,0,0,12)==-1&&gridHit(80,43,0,12)==-1&&gridHit(8,97,0,1)==-1);
    for(int count=1;count<257;count++)for(int selection=0;selection<count;selection++){
        int first=selection/4*4;assert(listHit(20,46+(selection-first)*39,first,count)==selection);
    }
    assert(listHit(0,0,0,4)==-1&&listHit(20,83,0,1)==-1);
    SessionTimer timer;assert(timer.displayedSeconds()==0&&!timer.running());timer.toggle();
    assert(!timer.advance(500));assert(timer.advance(500)&&timer.displayedSeconds()==1);
    timer.pause();assert(!timer.advance(5000)&&timer.displayedSeconds()==1);
    timer.setMode(60);assert(timer.displayedSeconds()==60);timer.toggle();assert(timer.advance(1000)&&timer.displayedSeconds()==59);
    assert(timer.advance(59001)&&timer.displayedSeconds()==0&&timer.finished()&&!timer.running());
    timer.toggle();assert(timer.running()&&!timer.finished()&&timer.displayedSeconds()==60);
    timer.reset();assert(!timer.running()&&timer.displayedSeconds()==60);
    assert(durationLabel(3661)=="01:01:01");
    assert(batterySections(0)==0&&batterySections(1)==1&&batterySections(25)==1&&batterySections(26)==2&&batterySections(74)==3&&batterySections(100)==4&&batterySections(-1)==0);
    assert(brightnessFromTouch(48)==1&&brightnessFromTouch(104)==2&&brightnessFromTouch(160)==3&&brightnessFromTouch(216)==4&&brightnessFromTouch(272)==5);
    assert(matchesSearch("Animal Crossing","00040000","cROSS")&&!matchesSearch("Animal Crossing","00040000","Zelda"));
    auto pref=(dir/"pref.txt").string();assert(loadInt(pref,4,0,5)==4);assert(saveInt(pref,3)&&loadInt(pref,4,0,5)==3);write(pref,"99");assert(loadInt(pref,4,0,5)==4);write(pref,"1 invalid");assert(loadInt(pref,4,0,5)==4);
    assert(readJpegImage("sd-card/ultraos/media/photos/Solis demo.jpg",frame,err,5,3)&&frame.size()==ArtBytes);
    assert(readJpegImage("sd-card/ultraos/media/photos/Solis demo.jpg",frame,err,400,240,512,256,true)&&frame.size()==512*256*2);
    write(dir/"bad.jpg","a bad jpeg");assert(!readJpegImage((dir/"bad.jpg").string(),frame,err));
    fs::remove_all(dir);
    std::cout<<"PASS: stopwatch/countdown, list hit tests, full icon textures, grid hit tests, battery/brightness mappings, preferences, JPEG, 60 MJPEG/PCM MP4 frames at 30 FPS, invalid MP4 rejection, SMDH, favourites, RGB565 tiling, compressed movie/photo packets, time-based animation, extension, size formatting, text, cursor, local scan, scan cap, settings, valid/invalid WAV metadata.\n";
}

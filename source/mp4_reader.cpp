#include "mp4_reader.hpp"
#include <algorithm>
#include <array>
#include <csetjmp>
#include <cstring>
#include <limits>
#include <memory>
#include <jpeglib.h>
namespace ultra {
namespace {
using U8=unsigned char;using U32=std::uint32_t;using U64=std::uint64_t;
constexpr U32 MaxFile=1950000000U, MaxMoov=8*1024*1024, MaxFrames=216000, MaxJpeg=262144;
U32 be32(const U8* p){return (U32(p[0])<<24)|(U32(p[1])<<16)|(U32(p[2])<<8)|p[3];}
unsigned be16(const U8* p){return (unsigned(p[0])<<8)|p[1];}
U64 be64(const U8* p){return (U64(be32(p))<<32)|be32(p+4);}
U32 code(const char* x){return (U32(U8(x[0]))<<24)|(U32(U8(x[1]))<<16)|(U32(U8(x[2]))<<8)|U8(x[3]);}
struct Span {const U8* p=nullptr;std::size_t n=0;bool has(std::size_t off,std::size_t len)const{return off<=n&&len<=n-off;}U32 u32(std::size_t off)const{return has(off,4)?be32(p+off):0;}Span sub(std::size_t pos,std::size_t len)const{return has(pos,len)?Span{p+pos,len}:Span{};}};
struct Box{U32 type=0;Span full{},data{};};
bool nextBox(Span s,std::size_t& at,Box& b){
    if(!s.has(at,8))return false;
    U64 size=s.u32(at);std::size_t header=8;U32 t=s.u32(at+4);
    if(size==1){if(!s.has(at,16))return false;size=be64(s.p+at+8);header=16;}
    else if(size==0)size=s.n-at;
    if(size<header||size>s.n-at)return false;
    b={t,s.sub(at,static_cast<std::size_t>(size)),s.sub(at+header,static_cast<std::size_t>(size)-header)};at+=static_cast<std::size_t>(size);return true;
}
Span child(Span s,const char* type){std::size_t at=0;Box b;while(nextBox(s,at,b))if(b.type==code(type))return b.data;return {};}
struct Range{U32 begin,end;};
bool contains(const std::vector<Range>& mdat,U64 off,U64 bytes){if(!bytes)return false;for(auto r:mdat)if(off>=r.begin&&off<=r.end&&bytes<=r.end-off)return true;return false;}
bool seekRead(std::FILE* f,U64 offset,void* data,std::size_t bytes){return f&&offset<=MaxFile&&std::fseek(f,static_cast<long>(offset),SEEK_SET)==0&&std::fread(data,1,bytes,f)==bytes;}
struct Track{Span stsd,stts,stsc,stsz,stco;bool co64=false;U32 timescale=0,type=0;};
bool trackInfo(Span trak,Track& t){
    Span mdia=child(trak,"mdia"),hdlr=child(mdia,"hdlr"),mdhd=child(mdia,"mdhd"),stbl=child(child(mdia,"minf"),"stbl");
    if(!hdlr.has(8,4)||!mdhd.has(0,20)||!stbl.p)return false;
    t.type=hdlr.u32(8);unsigned v=mdhd.p[0];if(v>1||!mdhd.has(v?20:12,4))return false;t.timescale=mdhd.u32(v?20:12);
    t.stsd=child(stbl,"stsd");t.stts=child(stbl,"stts");t.stsc=child(stbl,"stsc");t.stsz=child(stbl,"stsz");t.stco=child(stbl,"stco");
    if(!t.stco.p){t.stco=child(stbl,"co64");t.co64=true;}
    // Profile is constant-rate, unfragmented, and does not use composition differences.
    if(child(stbl,"ctts").p)return false;
    return t.timescale&&t.stsd.has(0,16)&&t.stts.has(0,8)&&t.stsc.has(0,8)&&t.stsz.has(0,12)&&t.stco.has(0,8);
}
bool duration(const Track& t,U32 count,U32& delta){
    U32 n=t.stts.u32(4);if(!n||n>MaxFrames||!t.stts.has(8,std::size_t(n)*8))return false;
    U64 total=0;delta=t.stts.u32(12);if(!delta)return false;
    for(U32 i=0;i<n;++i){auto c=t.stts.u32(8+i*8),d=t.stts.u32(12+i*8);if(!c||d!=delta)return false;total+=c;}
    return total==count;
}
// Visit each chunk in sample order; samples in a chunk are stored contiguously.
template<class Visitor>bool chunks(const Track& t,U32 expected,Visitor visit){
    U32 n=t.stco.u32(4),map=t.stsc.u32(4),stride=t.co64?8:4;
    if(!n||n>MaxFrames||!map||map>n||!t.stco.has(8,std::size_t(n)*stride)||!t.stsc.has(8,std::size_t(map)*12))return false;
    U32 first=0;for(U32 i=0;i<map;i++){U32 c=t.stsc.u32(8+i*12),count=t.stsc.u32(12+i*12),desc=t.stsc.u32(16+i*12);if(!c||c>n||c<=first||(!i&&c!=1)||!count||desc!=1)return false;first=c;}
    U32 mi=0,sample=0;
    for(U32 i=0;i<n;i++){
        if(mi+1<map&&t.stsc.u32(8+(mi+1)*12)==i+1)++mi;
        U32 count=t.stsc.u32(12+mi*12);auto p=t.stco.p+8+std::size_t(i)*stride;U64 off=t.co64?be64(p):be32(p);
        if(off>MaxFile||count>expected-sample||!visit(off,sample,count))return false;
        sample+=count;
    }
    return sample==expected;
}
struct JpegError{jpeg_error_mgr base;std::jmp_buf jump;};
void onJpegError(j_common_ptr c){auto* e=reinterpret_cast<JpegError*>(c->err);std::longjmp(e->jump,1);}
void onJpegMessage(j_common_ptr c,int level){if(level<0)onJpegError(c);}
bool decodeJpeg(const U8* data,std::size_t size,unsigned w,unsigned h,std::vector<U8>& out){
    // All nontrivial C++ objects are constructed before setjmp. libjpeg errors
    // return here without terminating the 2DS process.
    if(size<4||data[0]!=0xff||data[1]!=0xd8||!mp4Dimensions(w,h))return false;
    bool sharp=mp4Sharp(w,h);
    unsigned canvasW=sharp?Mp4SharpWidth:Mp4Width,canvasH=sharp?Mp4SharpHeight:Mp4Height;
    out.assign(sharp?Mp4SharpTextureBytes:Mp4TextureBytes,0);
    static std::array<U32,Mp4Width*Mp4Height> mapping{};
    static const bool mapped=[](){for(unsigned y=0;y<Mp4Height;y++)for(unsigned x=0;x<Mp4Width;x++)mapping[y*Mp4Width+x]=static_cast<U32>(2*tiledIndex(x,Mp4TexHeight-1-y,Mp4TexWidth));return true;}();
    (void)mapped;
    // The high-quality lookup is initialized only on the first sharp frame.
    static std::vector<U32> sharpMapping;
    if(sharp&&sharpMapping.empty()){
        sharpMapping.resize(Mp4SharpWidth*Mp4SharpHeight);
        for(unsigned y=0;y<Mp4SharpHeight;y++)for(unsigned x=0;x<Mp4SharpWidth;x++)
            sharpMapping[y*Mp4SharpWidth+x]=static_cast<U32>(2*tiledIndex(x,Mp4SharpTexHeight-1-y,Mp4SharpTexWidth));
    }
    const U32* lookup=sharp?sharpMapping.data():mapping.data();
    auto ctx=std::make_unique<jpeg_decompress_struct>();auto error=std::make_unique<JpegError>();
    auto& c=*ctx;auto& err=*error;std::array<JSAMPLE,Mp4SharpWidth*3> row{};volatile bool created=false;
    c.err=jpeg_std_error(&err.base);err.base.error_exit=onJpegError;err.base.emit_message=onJpegMessage;
    if(setjmp(err.jump)){if(created)jpeg_destroy_decompress(&c);return false;}
    jpeg_create_decompress(&c);created=true;jpeg_mem_src(&c,const_cast<U8*>(data),static_cast<unsigned long>(size));
    if(jpeg_read_header(&c,TRUE)!=JPEG_HEADER_OK||c.image_width!=w||c.image_height!=h||c.progressive_mode){jpeg_destroy_decompress(&c);return false;}
    c.out_color_space=JCS_RGB;c.dct_method=JDCT_IFAST;c.do_fancy_upsampling=FALSE;c.do_block_smoothing=FALSE;
    if(!jpeg_start_decompress(&c)||c.output_width!=w||c.output_height!=h||c.output_components!=3){jpeg_destroy_decompress(&c);return false;}
    unsigned ox=(canvasW-w)/2,oy=(canvasH-h)/2;
    while(c.output_scanline<c.output_height){unsigned y=c.output_scanline;JSAMPROW ptr=row.data();if(jpeg_read_scanlines(&c,&ptr,1)!=1){jpeg_destroy_decompress(&c);return false;}
        const U32* m=lookup+(y+oy)*canvasW+ox;
        for(unsigned x=0;x<w;x++){unsigned i=x*3;unsigned pixel=((row[i]>>3)<<11)|((row[i+1]>>2)<<5)|(row[i+2]>>3);auto dst=m[x];out[dst]=pixel&255;out[dst+1]=pixel>>8;}
    }
    bool ok=jpeg_finish_decompress(&c)!=FALSE;jpeg_destroy_decompress(&c);return ok;
}
}
void Mp4Reader::reset(){frames_.clear();audio_.clear();jpeg_.clear();width_=height_=fps_=audioCount_=0;audioIgnored_=false;}
bool Mp4Reader::open(std::FILE* f,MovieHeader& info,std::string& error){
    reset();info={};error.clear();auto fail=[&](const char* msg){error=msg;reset();return false;};
    if(!f||std::fseek(f,0,SEEK_END)!=0)return fail("Cannot open MP4.");
    long length=std::ftell(f);if(length<24||static_cast<U64>(length)>MaxFile)return fail("MP4 too large or invalid (max 1.95 GB).");
    std::vector<Range> mdat;std::vector<U8> moov;U64 at=0;bool ftyp=false;
    while(at+8<=U64(length)){
        U8 h[16];if(!seekRead(f,at,h,8))return fail("MP4 read error.");U64 size=be32(h);U32 type=be32(h+4);unsigned header=8;
        if(size==1){if(!seekRead(f,at+8,h+8,8))return fail("Invalid MP4 box.");size=be64(h+8);header=16;}else if(!size)size=static_cast<U64>(length)-at;
        if(size<header||size>U64(length)-at)return fail("Invalid MP4 box size.");
        if(type==code("ftyp"))ftyp=true;
        if(type==code("moof"))return fail("Fragmented MP4 unsupported; convert on Mac.");
        if(type==code("mdat")){if(mdat.size()>=256)return fail("Too many MP4 data boxes.");mdat.push_back({U32(at+header),U32(at+size)});}
        if(type==code("moov")){if(!moov.empty()||size-header>MaxMoov||size-header<8)return fail("MP4 index too large or invalid.");moov.resize(size-header);if(!seekRead(f,at+header,moov.data(),moov.size()))return fail("MP4 index read error.");}
        at+=size;
    }
    if(!ftyp||moov.empty()||mdat.empty())return fail("Not a supported MP4 file.");
    Span root{moov.data(),moov.size()};std::size_t p=0;Box b;Track video{},sound{};bool gotVideo=false,gotSound=false,sawAudio=false;
    while(nextBox(root,p,b))if(b.type==code("trak")){
        Track t;if(trackInfo(b.data,t)){
            if(t.type==code("vide")&&!gotVideo){video=t;gotVideo=true;}
            if(t.type==code("soun")&&!gotSound){sound=t;gotSound=true;}
        }
        auto h=child(child(b.data,"mdia"),"hdlr");if(h.u32(8)==code("soun"))sawAudio=true;
    }
    if(!gotVideo)return fail("MP4 video index unsupported; convert on Mac.");
    if(video.stsd.u32(4)!=1)return fail("Multiple video formats unsupported.");
    std::size_t desc=8;Box entry;if(!nextBox(video.stsd,desc,entry)||!entry.full.has(32,4))return fail("Invalid video description.");
    if(entry.type!=code("mp4v")&&entry.type!=code("mjpg")&&entry.type!=code("jpeg"))return fail("H.264/HEVC unsupported. Use Mac MP4 preset.");
    width_=be16(entry.full.p+32);height_=be16(entry.full.p+34);
    if(!mp4Dimensions(width_,height_))return fail("MP4 too large; convert to 400x224 or 256x144.");
    U32 count=video.stsz.u32(8),fixed=video.stsz.u32(4),delta=0;
    if(!count||count>MaxFrames||(!fixed&&!video.stsz.has(12,std::size_t(count)*4))||!duration(video,count,delta)||video.timescale%delta)return fail("Unsupported MP4 frame timing.");
    fps_=video.timescale/delta;if(!supportedMovieFps(fps_))return fail("Use constant 12/15/20/24/25/30 FPS.");
    frames_.reserve(count);
    if(!chunks(video,count,[&](U64 off,U32 sample,U32 n){for(U32 i=0;i<n;i++){U32 sz=fixed?fixed:video.stsz.u32(12+(sample+i)*4);if(sz<4||sz>MaxJpeg||!contains(mdat,off,sz))return false;frames_.push_back({U32(off),sz});off+=sz;}return true;}))return fail("Invalid MP4 video sample table.");
    U8 soi[2];if(!seekRead(f,frames_[0].offset,soi,2)||soi[0]!=0xff||soi[1]!=0xd8)return fail("MP4 codec is not MJPEG. Convert on Mac.");
    audioIgnored_=sawAudio;
    if(gotSound&&sound.stsd.u32(4)==1){
        desc=8;Box ae;U32 samples=sound.stsz.u32(8),adelta=0;
        if(nextBox(sound.stsd,desc,ae)&&ae.full.has(24,12)&&sound.timescale==VideoRate&&samples&&samples<=U32(U64(MaxFrames)*VideoRate/12)&&sound.stsz.u32(4)==2&&duration(sound,samples,adelta)&&adelta==1&&be16(ae.full.p+24)==1&&be16(ae.full.p+26)==16&&(ae.full.u32(32)>>16)==VideoRate){
            // FFmpeg MP4 PCM uses ipcm+pcmC (little endian flag 1); sowt is also LE.
            Span pc=ae.full.has(36,8)?child(ae.full.sub(36,ae.full.n-36),"pcmC"):Span{};
            bool le=(ae.type==code("sowt"))||(ae.type==code("ipcm")&&pc.has(4,2)&&pc.p[4]==1&&pc.p[5]==16);
            if(le&&chunks(sound,samples,[&](U64 off,U32 first,U32 n){if(!contains(mdat,off,U64(n)*2))return false;audio_.push_back({U32(off),first,n});return true;})){audioCount_=samples;audioIgnored_=false;}
            else audio_.clear();
        }
    }
    info.frames=count;info.audio=!audio_.empty();info.fps=fps_;return true;
}
bool Mp4Reader::read(std::FILE* f,unsigned index,std::vector<U8>& texture,void* pcm,std::string& error){
    if(index>=frames_.size()||!fps_||!pcm){error="MP4 frame out of range.";return false;}
    const auto& s=frames_[index];jpeg_.resize(s.size);
    if(!seekRead(f,s.offset,jpeg_.data(),jpeg_.size())||!decodeJpeg(jpeg_.data(),jpeg_.size(),width_,height_,texture)){error="Invalid or unsupported MJPEG frame.";return false;}
    unsigned remaining=VideoRate/fps_;auto* dst=static_cast<U8*>(pcm);std::memset(dst,0,remaining*2);U32 at=index*remaining;
    if(audio_.empty()||at>=audioCount_)return true;
    auto it=std::upper_bound(audio_.begin(),audio_.end(),at,[](U32 sample,const AudioChunk& chunk){return sample<chunk.first;});if(it==audio_.begin())return false;--it;
    while(remaining&&at<audioCount_&&it!=audio_.end()){
        if(at<it->first||at>=it->first+it->count){error="Invalid MP4 PCM index.";return false;}
        U32 skip=at-it->first,n=std::min<U32>(remaining,it->count-skip);
        if(!seekRead(f,U64(it->offset)+U64(skip)*2,dst,std::size_t(n)*2)){error="MP4 PCM read error.";return false;}
        dst+=n*2;remaining-=n;at+=n;++it;
    }
    return true;
}
}

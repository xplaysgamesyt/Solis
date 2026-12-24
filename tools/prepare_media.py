#!/usr/bin/env python3
"""Prepare personal/local media for Solis 1.0 Beta using an installed ffmpeg."""
import argparse, array, os, shutil, struct, subprocess, sys, tempfile, zlib
from pathlib import Path
W,H,FPS,RATE=256,128,12,24000
FRAME_BYTES=W*H*2
AUDIO_BYTES=(RATE//FPS)*2
LIMIT=1_950_000_000  # old newlib/FAT seek safety margin

def morton(x,y):
    return sum(((x>>i)&1)<<(2*i) | ((y>>i)&1)<<(2*i+1) for i in range(3))

def make_permutation():
    p=[0]*(W*H)
    for y in range(H):
        gy=H-1-y
        for x in range(W):
            dst=((gy//8)*(W//8)+x//8)*64+morton(x,gy)
            p[dst]=y*W+x
    return p

PERM=make_permutation()
def tile(raw):
    if len(raw)!=FRAME_BYTES: raise ValueError('incomplete RGB565 image')
    source=array.array('H'); source.frombytes(raw)
    values=array.array('H',(source[i] for i in PERM))
    return values.tobytes()  # input and output retain little-endian bytes on either host endian

def packet(f,raw):
    compressed=zlib.compress(tile(raw),3)
    f.write(struct.pack('<I',len(compressed)));f.write(compressed)

def ffmpeg(args,**kw):
    return subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-nostdin',*args],check=True,**kw)

def common(a):
    x=[]
    if a.start: x+=['-ss',str(a.start)]
    x+=['-i',str(a.input)]
    if a.duration: x+=['-t',str(a.duration)]
    return x

def video_filter(w,h,fps):
    return f'fps={fps},scale={w}:{h}:force_original_aspect_ratio=decrease:force_divisible_by=2,pad={w}:{h}:(ow-iw)/2:(oh-ih)/2:black,setsar=1'

def read_exact(stream,n):
    result=bytearray()
    while len(result)<n:
        part=stream.read(n-len(result))
        if not part: break
        result+=part
    return bytes(result)

def movie(a,path):
    fps=a.fps or FPS
    audio_bytes=RATE//fps*2
    with tempfile.TemporaryDirectory(prefix='ultraos-') as tmp:
        audio=Path(tmp)/'audio.pcm'; has_audio=False
        if not a.silent:
            # Probe audio using optional mapping. An audio-less source remains silent.
            result=subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-nostdin',*common(a),'-map','0:a:0','-vn','-ac','1','-ar',str(RATE),'-f','s16le','-y',str(audio)],stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
            has_audio=result.returncode==0 and audio.exists() and audio.stat().st_size>0
            if not has_audio: print('No readable audio stream; preparing silent movie.',file=sys.stderr)
        af=audio.open('rb') if has_audio else None
        command=['ffmpeg','-hide_banner','-loglevel','error','-nostdin',*common(a),'-map','0:v:0','-an','-vf',video_filter(W,H,fps),'-pix_fmt','rgb565le','-f','rawvideo','-']
        n=0
        try:
            with subprocess.Popen(command,stdout=subprocess.PIPE) as proc, path.open('wb') as out:
                try:
                    out.write(struct.pack('<4sHHHHIIIII',b'UVM1',1,W,H,fps,RATE,0,int(has_audio),0,0))
                    while True:
                        frame=read_exact(proc.stdout,FRAME_BYTES)
                        if not frame: break
                        if len(frame)!=FRAME_BYTES: raise ValueError('incomplete FFmpeg frame')
                        packet(out,frame)
                        pcm=read_exact(af,audio_bytes) if af else b''
                        out.write(pcm.ljust(audio_bytes,b'\0'));n+=1
                        if out.tell()>LIMIT or n>fps*60*60*8: raise ValueError('Movie segment too large; use --start and --duration to convert shorter parts')
                        if n%(fps*30)==0: print(f'Prepared {n/fps:.0f} seconds',flush=True)
                    if proc.wait()!=0 or not n: raise ValueError('FFmpeg did not produce video frames')
                    out.seek(16);out.write(struct.pack('<I',n))
                except BaseException:
                    if proc.poll() is None: proc.kill()
                    raise
        finally:
            if af: af.close()
    print(f'{n/fps:.1f} seconds, {n} frames, {"audio" if has_audio else "silent"}')

def mp4(a,path):
    sharp=a.quality=="sharp"
    w,h=(400,224) if sharp else (256,144)
    fps=a.fps or (20 if sharp else 30)
    args=[*common(a),'-map','0:v:0','-vf',video_filter(w,h,fps),'-c:v','mjpeg','-q:v','4' if sharp else '5' ,'-pix_fmt','yuvj420p','-threads:v','1']
    if a.silent:
        args+=['-an']
    else:
        args+=['-map','0:a:0?','-c:a','pcm_s16le','-ar',str(RATE),'-ac','1']
    ffmpeg([*args,'-movflags','+faststart','-use_editlist','0','-f','mp4','-y',str(path)])
    if path.stat().st_size>LIMIT: raise ValueError('MP4 too large; use --start and --duration to convert shorter parts')
    print(f'MP4: {w}x{h}, {fps} FPS, MJPEG / PCM16 or silent')

def photo(a,path):
    frame=ffmpeg([*common(a),'-map','0:v:0','-frames:v','1','-vf',f'scale={W}:{H}:force_original_aspect_ratio=decrease:force_divisible_by=2,pad={W}:{H}:(ow-iw)/2:(oh-ih)/2:black,setsar=1','-pix_fmt','rgb565le','-f','rawvideo','-'],stdout=subprocess.PIPE).stdout
    with path.open('wb') as out:
        out.write(struct.pack('<4sHH',b'UIM1',W,H));packet(out,frame)

def jpeg(a,path):
    ffmpeg([*common(a),'-map','0:v:0','-frames:v','1','-vf','scale=800:480:force_original_aspect_ratio=decrease:force_divisible_by=2','-c:v','mjpeg','-q:v','3','-pix_fmt','yuvj420p','-threads:v','1','-f','image2','-update','1','-y',str(path)])

def music(a,path):
    ffmpeg([*common(a),'-vn','-map','0:a:0','-c:a','pcm_s16le','-ar','24000','-ac','2','-f','wav','-y',str(path)])

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('kind',choices=['mp4','movie','photo','jpeg','music']);parser.add_argument('input',type=Path);parser.add_argument('output',type=Path)
    parser.add_argument('--quality',choices=['fast','sharp'],default='sharp',help='MP4 sharp 400x224 (default 20 FPS) or fast 256x144 (default 30 FPS)');parser.add_argument('--fps',type=int,choices=[12,15,20,24,25,30],help='movie FPS (sharp MP4 default 20; fast MP4 default 30; UVM default 12)');parser.add_argument('--start',type=float,default=0,help='start time in seconds');parser.add_argument('--duration',type=float,default=0,help='maximum seconds, 0 means until end');parser.add_argument('--silent',action='store_true',help='omit movie audio');parser.add_argument('--force',action='store_true',help='replace output if it exists')
    a=parser.parse_args();suffix={'mp4':'.mp4','movie':'.uvm','photo':'.uim','jpeg':'.jpg','music':'.wav'}[a.kind]
    if not shutil.which('ffmpeg'):parser.error('FFmpeg is missing; install it on your Mac first')
    if not a.input.is_file():parser.error('input is not a local file')
    if a.output.suffix.lower()!=suffix:parser.error(f'output needs {suffix}')
    if a.input.resolve()==a.output.resolve():parser.error('input and output must be different files')
    if a.output.exists() and not a.force:parser.error('output already exists (use --force to replace it)')
    if a.start<0 or a.duration<0:parser.error('start and duration must be nonnegative')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    fd,temp=tempfile.mkstemp(prefix='.ultraos-',suffix=suffix,dir=a.output.parent);os.close(fd);temp=Path(temp)
    try:
        {'mp4':mp4,'movie':movie,'photo':photo,'jpeg':jpeg,'music':music}[a.kind](a,temp)
        os.replace(temp,a.output);print(f'Saved {a.output} ({a.output.stat().st_size:,} bytes)')
    except (OSError,ValueError,subprocess.CalledProcessError) as e:
        print(f'Conversion failed: {e}',file=sys.stderr);return 1
    finally:
        if temp.exists():temp.unlink()
    return 0
if __name__=='__main__':sys.exit(main())

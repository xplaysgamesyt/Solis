"""Check embedded font format, pointers, character widths and tile layout; optional art test."""
from pathlib import Path
import struct,re,zlib,tempfile,subprocess,sys
hdr=Path("include/dm_sans_font.hpp").read_text()
raw=zlib.decompress(bytes(int(x,16) for x in re.findall(r"0x([0-9a-f]{2})",hdr)))
magic,bom,hs,version,size,blocks=struct.unpack_from("<4sHHIII",raw)
assert (magic,bom,hs,size,blocks)==(b"CFNT",0xfeff,20,len(raw),4)
assert raw[20:24]==b"FINF"
tglp,cwdh,cmap=struct.unpack_from("<III",raw,36)
assert raw[tglp-8:tglp-4]==b"TGLP" and raw[cwdh-8:cwdh-4]==b"CWDH" and raw[cmap-8:cmap-4]==b"CMAP"
cw,ch,baseline,mx,sz,sheets,fmt,rows,lines,w,h,offset=struct.unpack_from("<BBBBIHHHHHHI",raw,tglp)
assert fmt==8 and sheets==1 and sz==w*h and offset%128==0 and offset+sz==size
assert struct.unpack_from("<HHI",raw,cwdh)==(0,94,0)
assert struct.unpack_from("<HHHHIH",raw,cmap)==(32,126,0,0,0,0)
def tile(x,y):return ((y//8)*(w//8)+x//8)*64+sum(((x>>i)&1)<<(2*i)|((y>>i)&1)<<(2*i+1) for i in range(3))
def glyph(ch_):
    idx=ord(ch_)-32
    left,width,advance=struct.unpack_from("<bBB",raw,cwdh+8+idx*3)
    assert 0<width<=cw and 0<advance<=cw+1
    x=(idx%rows)*(cw+1)+1;y=(idx//rows)*(ch+1)+1
    # Decode the stored cell and model the individual vertical reflection
    # seen on the original 2DS in the RC1 report. This validates the
    # compensation, not the physical GPU; the built-in preview is the
    # actual hardware validation gate.
    stored=[[raw[offset+tile(x+xx,h-1-y-yy)] for xx in range(width)] for yy in range(ch)]
    return stored[::-1]
for char in map(chr,range(32,127)):
    g=glyph(char)
    assert char==" " or any(any(row) for row in g)
# A descender is visible below the baseline, and uppercase A is above it.
assert any(any(row) for row in glyph("g")[baseline:])
assert not any(any(row) for row in glyph("A")[baseline+1:])
# Independently rasterize asymmetric characters from the OFL source font.
try:
    from PIL import Image, ImageFont, ImageDraw
except ImportError:
    print("SKIP: optional independent TTF rasterization (Pillow not installed)")
else:
    font=ImageFont.truetype("assets/DM-Sans.ttf",29)
    font.set_variation_by_axes([14,500])
    for c in "AbgjpqyRST0129":
        left,top,right,bottom=font.getbbox(c,anchor="ls")
        reference=Image.new("L",(max(1,right-left),ch))
        ImageDraw.Draw(reference).text((-left,baseline),c,font=font,fill=255,anchor="ls")
        actual=glyph(c)
        assert bytes(v for row in actual for v in row)==reference.tobytes(), c
print("PASS: font pointers, 95 glyphs, corrected per-cell layout (modeled reflection)")
try:
    from PIL import Image
except ImportError:
    print("SKIP: optional thumbnail generator test (Pillow not installed)")
else:
    with tempfile.TemporaryDirectory() as d:
        path=Path(d);im=Image.new("RGB",(64,64),"red")
        im.paste((0,0,255),(0,32,64,64));im.save(path/"art.png")
        subprocess.run([sys.executable,"tools/prepare_art.py","0004000000000000",str(path/"art.png"),"--backdrop",str(path/"art.png"),"--output",str(path)],check=True)
        thumb=(path/"thumbs/0004000000000000.sit").read_bytes()
        assert len(thumb)==8196 and thumb[:4]==b"SIT1"
        assert struct.unpack_from("<H",thumb,4)[0]==0x001f # bottom left
        assert struct.unpack_from("<H",thumb,4+2*(7*8*64+sum(1<<(2*i+1) for i in range(3))))[0]==0xf800 # top left
        wide=(path/"backdrops/0004000000000000.sib").read_bytes()
        assert len(wide)==4+512*256*2 and wide[:4]==b"SIB1"
        def wide_index(x,y):
            return ((y//8)*64+x//8)*64+sum(((x>>i)&1)<<(2*i)|((y>>i)&1)<<(2*i+1) for i in range(3))
        for x in (0,255,511):
            assert struct.unpack_from("<H",wide,4+2*wide_index(x,0))[0]==0x001f
            assert struct.unpack_from("<H",wide,4+2*wide_index(x,255))[0]==0xf800
        subprocess.run([sys.executable,"tools/prepare_art.py","0004000000000001","--backdrop",str(path/"art.png"),"--output",str(path)],check=True)
        assert (path/"backdrops/0004000000000001.sib").is_file()
        assert not (path/"covers/0004000000000001.jpg").exists()
        print("PASS: tiled thumbnail, wide SIB1 orientation and backdrop-only preparation")

#!/usr/bin/env python3
"""Prepare owned/local cover art and/or a full-width game backdrop.
Usage: python3 tools/prepare_art.py TITLE_ID cover.png --backdrop landscape.png --output /Volumes/SD/solis
Requires Pillow (only on Mac, not on console).
"""
import argparse, re, struct
from pathlib import Path
from PIL import Image, ImageOps

def tiled_index(x, y, w):
    return ((y//8)*(w//8)+x//8)*64 + sum(((x>>i)&1)<<(2*i) | ((y>>i)&1)<<(2*i+1) for i in range(3))

def prepare(src, size):
    with Image.open(src) as im:
        im=ImageOps.exif_transpose(im).convert("RGB")
        return ImageOps.fit(im,size,method=Image.Resampling.LANCZOS)

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("title_id")
    parser.add_argument("cover",type=Path,nargs="?")
    parser.add_argument("--backdrop",type=Path)
    parser.add_argument("--output",type=Path,default=Path("sd-card/solis"))
    args=parser.parse_args()
    ident=args.title_id.upper()
    if not re.fullmatch(r"[0-9A-F]{16}",ident):parser.error("TITLE_ID must be exactly 16 hexadecimal characters")
    if args.cover is None and args.backdrop is None:parser.error("Provide a cover image and/or --backdrop")
    def tiled_rgb565(im):
        w,h=im.size
        tex=bytearray(w*h*2)
        pixels=im.load()
        for y in range(h):
            for x in range(w):
                r,g,b=pixels[x,y]
                struct.pack_into("<H",tex,2*tiled_index(x,h-1-y,w),(r>>3)<<11|(g>>2)<<5|(b>>3))
        return tex
    if args.cover:
        cover=prepare(args.cover,(256,256))
        for folder in ("covers","thumbs"):(args.output/folder).mkdir(parents=True,exist_ok=True)
        cover.save(args.output/"covers"/(ident+".jpg"),quality=93,progressive=False)
        thumb=cover.resize((64,64),Image.Resampling.LANCZOS)
        (args.output/"thumbs"/(ident+".sit")).write_bytes(b"SIT1"+tiled_rgb565(thumb))
    if args.backdrop:
        (args.output/"backdrops").mkdir(parents=True,exist_ok=True)
        wide=prepare(args.backdrop,(400,205))
        wide.save(args.output/"backdrops"/(ident+".jpg"),quality=90,progressive=False)
        # Encode a 400:205 crop into the GPU's power-of-two dimensions.
        # The launcher draws it back at exactly 400:205, avoiding distortion.
        wide=wide.resize((512,256),Image.Resampling.LANCZOS)
        (args.output/"backdrops"/(ident+".sib")).write_bytes(b"SIB1"+tiled_rgb565(wide))
    print("Solis artwork prepared:",ident,"in",args.output)
if __name__=="__main__":main()

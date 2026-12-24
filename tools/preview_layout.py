#!/usr/bin/env python3
"""Illustrative 400x240 + 320x240 layout rendering, not a console capture.
All sample titles and artwork are original fictional design examples.
"""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
import math, random
root=Path(__file__).resolve().parents[1]
S=2
fontpath=str(root/"assets/DM-Sans.ttf")
DARK=dict(bg="#11141b",panel="#1f242f",raised="#2c3341",ink="#f6f8ff",muted="#a7b2c5",
          accent="#7ee0ca",accentInk="#0c2722",border="#363f4f",hero="#1e4341",good="#7ee0ca",
          shadow="#0b0e14",sun="#dfa559")
LIGHT=dict(bg="#f3f5f8",panel="#ffffff",raised="#e5eaf2",ink="#191f2b",muted="#535f71",
           accent="#147163",accentInk="#ffffff",border="#dae1eb",hero="#d7ede7",good="#147163",
           shadow="#dbe1eb",sun="#ffe099")
CAT=("#248271","#4070ba","#b5496d","#444f63","#7857be","#a87328","#2d7d9b","#a23c43")
WHITE="#ffffff"
def font(px,weight=500):
    f=ImageFont.truetype(fontpath,max(8,round(px*S)))
    f.set_variation_by_axes([14,weight]);return f
def screen(w,h,p):return Image.new("RGB",(w*S,h*S),p["bg"])
def rect(im,x,y,w,h,c,r=0):
    b=(round(x*S),round(y*S),round((x+w)*S)-1,round((y+h)*S)-1)
    if w<=0 or h<=0:return
    d=ImageDraw.Draw(im)
    if r:d.rounded_rectangle(b,radius=round(r*S),fill=c)
    else:d.rectangle(b,fill=c)
def circle(im,x,y,r,c):
    ImageDraw.Draw(im).ellipse(((x-r)*S,(y-r)*S,(x+r)*S,(y+r)*S),fill=c)
def line(im,pts,c,width=1.5):
    ImageDraw.Draw(im).line([(round(x*S),round(y*S)) for x,y in pts],fill=c,width=max(1,round(width*S)),joint="curve")
def poly(im,pts,c):
    ImageDraw.Draw(im).polygon([(round(x*S),round(y*S)) for x,y in pts],fill=c)
def text(im,x,y,t,scale,c,weight=500,maxw=None):
    f=font(scale*25,weight);d=ImageDraw.Draw(im)
    while maxw and d.textlength(t,font=f)>maxw*S and f.size>10:
        f=font(f.size/S-.5,weight)
    d.text((round(x*S),round(y*S)),t,font=f,fill=c,anchor="lt")
def center(im,x,y,w,h,t,scale,c,weight=500,pad=2):
    d=ImageDraw.Draw(im);px=scale*25
    while True:
        f=font(px,weight);l,a,r,b=d.textbbox((0,0),t,font=f)
        if ((r-l)<=(w-2*pad)*S and (b-a)<=(h-2)*S) or px<=4.2:break
        px-=.5
    d.text((round((x+w/2)*S-(l+r)/2),round((y+h/2)*S-(a+b)/2)),t,font=f,fill=c)
def sun(im,x,y,size,c):
    circle(im,x+size/2,y+size/2,size*.31,c)
    for i in range(8):
        a=i*math.pi/4
        circle(im,x+size/2+math.cos(a)*size*.47,y+size/2+math.sin(a)*size*.47,size*.055,c)
def icon(im,kind,x,y,size,c,cut="#29332f"):
    def l(*pts):line(im,[(x+px*size,y+py*size) for px,py in pts],c,max(1.2,size*.068))
    def dot(px,py,r):circle(im,x+px*size,y+py*size,size*r,c)
    if kind==0:
        l((.08,.43),(.5,.10),(.92,.43));l((.20,.34),(.20,.85),(.42,.85),(.42,.58),(.58,.58),(.58,.85),(.80,.85),(.80,.34))
    elif kind==1:
        for i in range(2):
            for j in range(2):
                a=.13+.45*i;b=.13+.45*j;l((a,b),(a+.29,b),(a+.29,b+.29),(a,b+.29),(a,b))
    elif kind==2:
        l((.1,.17),(.9,.17),(.9,.83),(.1,.83),(.1,.17));l((.4,.32),(.68,.5),(.4,.68),(.4,.32))
    elif kind==4:
        l((.43,.69),(.43,.18),(.79,.10),(.79,.62));dot(.31,.71,.14);dot(.67,.64,.14)
    elif kind==5:
        l((.1,.29),(.9,.29),(.9,.87),(.1,.87),(.1,.29));l((.23,.29),(.36,.15),(.64,.15),(.77,.29))
        dot(.5,.58,.19);circle(im,x+.5*size,y+.58*size,.115*size,cut);dot(.77,.42,.035)
    elif kind==6:
        l((.12,.12),(.88,.12),(.88,.88),(.12,.88),(.12,.12));dot(.73,.32,.09)
        l((.14,.70),(.39,.39),(.59,.64),(.74,.51),(.87,.67))
    elif kind==7:
        l((.08,.31),(.29,.19),(.5,.15),(.71,.19),(.92,.31));l((.24,.49),(.5,.37),(.76,.49));l((.38,.64),(.5,.58),(.62,.64));dot(.5,.80,.065)
    elif kind==8:
        l((.5,.08),(.5,.5));l(*[(.5+.37*math.cos(.92+i*.37-math.pi/2),.53+.37*math.sin(.92+i*.37-math.pi/2)) for i in range(13)])
    else:
        for i in range(3):
            yy=.20+.30*i;l((.11,yy),(.89,yy));dot(.68 if i==1 else .35,yy,.105)
def tile(im,x,y,w,h,p,selected=False,r=8):
    rect(im,x,y+2,w,h,p["shadow"],r);rect(im,x,y,w,h,p["accent"] if selected else p["border"],r)
    rect(im,x+1.5,y+1.5,w-3,h-3,p["raised"] if selected else p["panel"],max(2,r-1.5))
def status(im,p,collection=""):
    rect(im,9,8,105,25,p["panel"],8)
    if collection:center(im,9,8,104,25,collection,.46,p["ink"],600)
    else:sun(im,16,13,15,p["accent"]);text(im,37,11,"solis",.58,p["ink"],650,67)
    rect(im,226,8,165,25,p["panel"],8)
    center(im,229,8,74,25,"11:15",.46,p["ink"],600,1)
    for i in range(3):rect(im,305+i*4,25-(i+1)*4,3,(i+1)*4,p["ink"])
    rect(im,325,12,57,18,p["muted"],4);rect(im,326,13,55,16,p["panel"],3);rect(im,382,17,3,7,p["muted"])
    center(im,326,11,55,15,"74%",.43,p["ink"],600,1)
    for i in range(4):rect(im,329+i*12,26,10,2,p["good"] if i<3 else p["border"])
def dock(im,p,active):
    rect(im,7,207,306,30,p["panel"],10)
    for i,t in enumerate(("Home","Games","Media","Settings")):
        x=i*80;sel=i==active
        if sel:rect(im,x+8,210,64,24,p["raised"],7)
        icon(im,i,x+13,215,14,p["accent"] if sel else p["muted"])
        center(im,x+29,209,46,26,t,.40,p["ink"] if sel else p["muted"],600 if sel else 500,1)
def motif(im,p):
    from PIL import ImageColor
    bg=ImageColor.getrgb(p["bg"]);hero=ImageColor.getrgb(p["hero"])
    d=ImageDraw.Draw(im)
    for y in range(240*S):
        q=y/(240*S)
        for x in range(0,400*S,8):
            w=(x/(400*S))*(1-q)
            color=tuple(round(bg[j]*(1-w)+hero[j]*w) for j in range(3))
            d.rectangle((x,y,min(x+7,399*S+1),y),fill=color)
# An original indie game illustration. Painted geometric coast at golden hour,
# never a screenshot from a proprietary game. Used only in the design preview.
def bay_art():
    im=Image.new("RGB",(800,480),"#91c7d4");d=ImageDraw.Draw(im)
    # Sky gradient, sun and distant rocky islands.
    from PIL import ImageColor
    a=ImageColor.getrgb("#60a7bd");b=ImageColor.getrgb("#f3d9b2")
    for y in range(278):
        q=y/277;d.line((0,y,800,y),fill=tuple(round(a[i]*(1-q)+b[i]*q) for i in range(3)))
    circle(im,282,62,38,"#ffdf95")
    # Quiet cloud strokes, sea, and layered cliffs.
    poly(im,[(12,57),(44,48),(70,51),(103,46),(126,55),(93,58),(51,56)],"#e5e9d8")
    poly(im,[(173,37),(193,32),(225,36),(245,33),(261,38),(234,41),(201,40)],"#e3e7d8")
    rect(im,0,134,400,106,"#4398a4")
    poly(im,[(0,134),(22,119),(42,122),(75,96),(100,104),(130,134)],"#6ca2a2")
    poly(im,[(248,134),(271,108),(292,110),(316,94),(339,115),(380,102),(400,117),(400,134)],"#6595a0")
    poly(im,[(0,142),(19,119),(49,101),(78,112),(99,143),(76,158),(0,164)],"#395c66")
    poly(im,[(0,140),(20,119),(48,101),(77,112),(83,123),(54,118),(19,135)],"#7ba07d")
    poly(im,[(400,118),(378,101),(350,108),(336,126),(315,132),(317,151),(348,161),(400,154)],"#335b69")
    poly(im,[(400,119),(378,101),(350,108),(336,126),(362,125),(388,117)],"#9cb082")
    # Water highlights with a restrained handmade rhythm.
    rng=random.Random(44)
    for j in range(62):
        y=rng.randrange(145,239);x=rng.randrange(0,400);w=rng.randrange(4,17)+int((y-145)/15)
        col=("#70b9b6","#83c6bc","#327f94","#d3cb97")[j%4]
        line(im,[(x,y),(min(399,x+w),y)],col,.75)
    # A bright lighthouse on the nearer right cliff, soft highlight side.
    poly(im,[(329,135),(332,90),(344,90),(348,135)],"#f5e1ba")
    poly(im,[(342,90),(344,90),(348,135),(342,135)],"#c3ad8b")
    rect(im,330,87,16,8,"#a34f44");poly(im,[(328,87),(338,80),(348,87)],"#4e4240")
    rect(im,334,88,7,5,"#f8d57e");rect(im,336,115,4,9,"#395c66")
    # Sailboat: sail, mast and warm hull, forward motion.
    poly(im,[(119,191),(198,191),(180,207),(140,206)],"#243d52")
    poly(im,[(127,191),(195,191),(186,195),(135,196)],"#d4a467")
    line(im,[(159,190),(159,109)],"#344d53",2.0)
    poly(im,[(156,113),(156,184),(115,184)],"#f4e3bf")
    poly(im,[(162,122),(162,186),(192,186)],"#cf6d54")
    poly(im,[(156,113),(156,184),(148,184)],"#ddc6a1")
    line(im,[(153,210),(186,210)],"#c4e1d4",1.4)
    line(im,[(138,214),(174,214)],"#83c6bc",1.0)
    # Nearby cliff framing.
    poly(im,[(0,194),(33,180),(56,184),(77,201),(65,240),(0,240)],"#304f4c")
    poly(im,[(0,194),(33,180),(56,184),(77,201),(33,195),(0,205)],"#9aa86e")
    return im
ART=bay_art()
def sample_icon(i):
    im=Image.new("RGB",(84,84),"#374d62")
    if i==0:
        return ART.crop((190,80,610,500 if ART.height>=500 else 480)).resize((84,84),Image.Resampling.LANCZOS)
    palettes=[("#593d64","#eea2c2"),("#174b49","#91ce9b"),("#f0cd77","#5b4431"),("#536ca9","#e9e2c6"),("#233047","#8fc3e5"),("#e08160","#382e43"),("#e1dbc2","#3e5e50"),("#374359","#e1bd83"),("#d2b1d4","#564361"),("#1f5870","#86d8e2"),("#ad544e","#fee3ab")]
    a,b=palettes[i-1];rect(im,0,0,42,42,a)
    if i==1:
        # racing helmet
        circle(im,21,21,15,b);rect(im,7,16,28,12,a,6);rect(im,11,17,18,8,"#f9dce8",3);rect(im,19,29,12,5,a,2)
    elif i==2:
        poly(im,[(8,30),(10,15),(21,7),(33,9),(31,23),(20,31)],b);line(im,[(9,35),(29,12)],a,2)
    elif i==3:
        circle(im,21,17,9,b);poly(im,[(0,35),(13,19),(23,29),(30,24),(42,35),(42,42),(0,42)],b)
    elif i==4:
        poly(im,[(21,4),(25,16),(38,21),(25,25),(21,38),(17,25),(4,21),(17,16)],b);circle(im,34,8,2,b)
    elif i==5:
        poly(im,[(21,5),(35,32),(21,27),(7,32)],b);poly(im,[(21,11),(24,24),(18,24)],a);circle(im,21,34,2,WHITE)
    elif i==6:
        poly(im,[(5,8),(20,17),(37,8),(34,31),(21,38),(8,31)],b);circle(im,15,24,2,WHITE);circle(im,27,24,2,WHITE)
    elif i==7:
        rect(im,8,8,26,26,b,5);rect(im,13,13,16,16,a,3);rect(im,13,13,9,3,b);rect(im,21,19,8,3,b)
    elif i==8:
        circle(im,22,21,14,b);circle(im,26,16,12,a);circle(im,11,9,2,b);circle(im,34,31,2,b)
    elif i==9:
        poly(im,[(21,6),(34,14),(32,30),(21,36),(10,30),(8,14)],b);line(im,[(13,21),(19,27),(30,15)],WHITE,2)
    elif i==10:
        for x,y in ((8,8),(23,8),(8,23),(23,23)):rect(im,x,y,12,12,b,3)
        rect(im,23,23,12,12,WHITE,3)
    else:
        circle(im,21,21,14,b);poly(im,[(16,9),(29,22),(22,29),(9,16)],a);circle(im,26,27,3,a)
    return im
def games(p):
    t=screen(400,240,p)
    # Existing .sib textures are 400:205 crops; reproduce the native center-fill.
    source=ART.crop((0,35,800,445)).resize((937,480),Image.Resampling.LANCZOS)
    t.paste(source.crop((68,0,868,480)),(0,0))
    rect(t,10,184,380,46,p["panel"],9)
    text(t,21,189,"Aster Bay",.66,p["ink"],650,277)
    text(t,21,210,"SD card",.42,p["muted"],500,220)
    center(t,241,207,54,18,"1/12",.40,p["muted"],500,1)
    rect(t,302,195,77,24,p["accent"],8);center(t,302,195,77,24,"A  Open",.44,p["accentInk"],600)
    status(t,p,"Installed")
    b=screen(320,240,p)
    rect(b,7,4,306,20,p["panel"],7)
    for i,name in enumerate(("Installed","Apps","Faves","Recent")):
        x=7+i*78
        if not i:rect(b,x+1,5,72,18,p["raised"],6)
        center(b,x+1,5,72,18,name,.43,p["accent"] if not i else p["muted"],600 if not i else 500,1)
    rect(b,7,25,306,15,p["panel"],5);circle(b,17,31,3,p["muted"]);circle(b,17,31,2,p["panel"]);line(b,[(19,33),(22,36)],p["muted"],1.3)
    text(b,28,27,"Search titles",.40,p["muted"])
    for i in range(12):
        x=7+i%4*78;y=42+i//4*53
        tile(b,x+11,y,54,50,p,i==0)
        b.paste(sample_icon(i),(round((x+17)*S),round((y+4)*S)))
    dock(b,p,1);return t,b
def home(p):
    t=screen(400,240,p);motif(t,p);status(t,p)
    rect(t,12,44,376,122,p["panel"],12)
    text(t,24,57,"Home",.43,p["muted"])
    text(t,24,78,"Games",.91,p["ink"],650,256)
    text(t,24,114,"Installed games and homebrew",.45,p["muted"],500,242)
    rect(t,24,135,81,22,p["accent"],7);center(t,24,135,81,22,"A  Open",.44,p["accentInk"],600)
    rect(t,292,65,72,72,CAT[0],17);icon(t,1,309,82,38,WHITE,CAT[0])
    rect(t,12,176,182,33,p["panel"],8);rect(t,206,176,182,33,p["panel"],8)
    text(t,22,183,"Favourites",.44,p["muted"]);center(t,144,178,43,28,"4",.60,p["ink"],650,1)
    text(t,216,183,"Recent",.44,p["muted"]);center(t,338,178,43,28,"7",.60,p["ink"],650,1)
    text(t,12,220,"X  Controls     SELECT  Recent     START  Exit",.40,p["muted"],500,376)
    b=screen(320,240,p)
    text(b,10,8,"Home",.62,p["ink"],650)
    rect(b,142,3,90,26,p["panel"],8);icon(b,3,150,9,13,p["accent"]);center(b,165,3,64,26,"Controls",.43,p["ink"],550,1)
    rect(b,238,3,74,26,p["panel"],8)
    if p is LIGHT:sun(b,245,9,13,p["accent"])
    else:circle(b,251.5,15.5,5.2,p["accent"]);circle(b,253.7,13.4,4.9,p["panel"])
    center(b,261,3,48,26,"Light" if p is LIGHT else "Dark",.45,p["ink"],600,1)
    for i,(name,kind) in enumerate((("Games",1),("Cinema",2),("Music",4),("Camera",5),("Photos",6),("Tools",3),("Wi-Fi",7),("Power",8))):
        x=8+i%4*78;y=32+i//4*83
        tile(b,x,y,70,74,p,i==0,10)
        rect(b,x+18,y+8,34,34,CAT[i],9);icon(b,kind,x+25,y+15,20,WHITE,CAT[i])
        center(b,x,y+47,70,23,name,.56,p["ink"],600)
    dock(b,p,0);return t,b

def quick(p):
    t=screen(400,240,p);status(t,p);text(t,14,50,"Quick controls",.76,p["ink"],650,365)
    rect(t,12,83,182,74,p["panel"],10);rect(t,206,83,182,74,p["panel"],10)
    text(t,22,93,"Battery",.43,p["muted"]);text(t,22,112,"74%",.78,p["ink"],650,160);text(t,22,138,"Measured",.49,p["ink"])
    text(t,216,93,"SD storage",.43,p["muted"]);text(t,216,112,"18.4 GB",.64,p["ink"],650,162);text(t,216,138,"Free of 29.7 GB",.46,p["ink"])
    rect(t,12,168,376,43,p["panel"],9)
    text(t,23,175,"Brightness",.63,p["ink"],600,350);text(t,23,194,"3/5",.49,p["ink"],500,350)
    text(t,12,224,"D-pad / A: change     B: close",.45,p["ink"])
    b=screen(320,240,p);text(b,10,8,"Controls",.62,p["ink"],650);rect(b,238,3,74,26,p["panel"],8);center(b,238,3,74,26,"B  Back",.44,p["ink"],600)
    for i in range(2):
        y=32+i*40;tile(b,8,y,304,36,p,i==0,9)
        text(b,17,y+2,("Brightness","Console volume")[i],.53,p["ink"],600,134)
        text(b,17,y+18,("3/5","70%")[i],.48,p["ink"],500,130)
        if i==0:
            for j in range(5):rect(b,157+j*30,y+11,25,14,p["accent"] if j<3 else p["border"],5)
        else:
            rect(b,156,y+16,148,4,p["border"],2);rect(b,156,y+16,148*.70,4,p["accent"],2);circle(b,156+148*.70,y+18,6,p["accent"])
    for i,name in enumerate(("Light theme" if p is LIGHT else "Dark theme","Fast mode","Favourites","Recent","Storage","Music","Wi-Fi","Power")):
        x=8+i%2*156;y=112+i//2*32
        tile(b,x,y,148,29,p,False,8)
        center(b,x,y,148,29,name,.59,p["ink"],600,3)
    return t,b
def camera(p):
    t=Image.new("RGB",(800,480),"#0f1213")
    # Fictional illustration stands in for the live camera feed.
    t.paste(ART.crop((80,0,720,480)),(80,0))
    rect(t,48,8,105,23,"#121718",11);circle(t,59,19.5,3.5,"#83dc9b")
    center(t,67,8,84,23,"Rear",.48,"#f8f9f7")
    rect(t,262,8,90,23,"#121718",11)
    center(t,262,8,90,23,"320 x 240",.42,"#f8f9f7")
    bg,panel,ink,soft=("#f2f3f0","#ffffff","#181e1e","#606c69") if p is LIGHT else ("#131718","#282e2e","#f5f8f5","#abb7b5")
    b=Image.new("RGB",(640,480),bg)
    text(b,12,11,"Camera",.66,ink,650)
    rect(b,238,5,74,27,panel,9);center(b,238,5,74,27,"B  Back",.46,ink)
    rect(b,12,36,296,1,p["border"])
    rect(b,8,43,92,28,panel,10);center(b,8,43,92,28,"Grid off",.43,ink)
    center(b,105,43,110,28,"PHOTO",.48,p["accent"],650)
    rect(b,220,43,92,28,panel,10);center(b,220,43,92,28,"Timer off",.43,ink)
    center(b,10,78,300,21,"Ready to capture",.43,soft)
    rect(b,18,111,72,56,panel,12);icon(b,6,43,118,22,ink,panel);center(b,18,144,72,20,"Photos",.44,ink)
    rect(b,230,111,72,56,panel,12);icon(b,5,255,118,22,ink,panel);center(b,230,144,72,20,"Flip",.44,ink)
    shutter="#232a28" if p is LIGHT else "#f9faf7"
    circle(b,160,139,36,shutter);circle(b,160,139,32,bg);circle(b,160,139,27,shutter)
    center(b,100,181,120,22,"A / R  Shutter",.43,ink)
    center(b,8,208,304,22,"SELECT  Photos     X  Flip     Y  Grid     L  Timer",.40,soft)
    return t,b
def board(fn,path,title):
    # Display both native aspect ratios, at 2x actual screen resolution.
    canvas=Image.new("RGB",(1760,1136),"#e8ebf0")
    d=ImageDraw.Draw(canvas)
    for i,p in enumerate((LIGHT,DARK)):
        x=38+880*i
        d.text((x,15),"Solis "+(root/"VERSION").read_text().strip(),font=font(22,700),fill="#191f2b")
        d.text((x,65),title+"  /  "+("Light" if p is LIGHT else "Dark"),font=font(11,550),fill="#535f71")
        t,b=fn(p)
        # A thin frame around the actual pixel area, not a simulated device.
        d.rounded_rectangle((x-5,102-5,x+804,102+484),radius=11,fill="#272d38")
        canvas.paste(t,(x,102))
        d.rounded_rectangle((x+75,599-5,x+724,599+484),radius=11,fill="#272d38")
        canvas.paste(b,(x+80,599))
    d.text((38,1097),"Layout illustration at 2x native resolution. Fictional scene and sample data; System font is the default.",font=font(10,500),fill="#535f71")
    canvas.save(path)
board(home,root/"preview-home.png","Home")
# Games preview for GitHub documentation.
board(games,root/"preview-games.png","Games")

board(camera,root/"preview-camera.png","Camera")

board(quick,root/"preview-controls.png","Quick controls")

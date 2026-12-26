# large.py <out.png> "<banner>" "<text>" <px> <columns> <ids…>: letters drawn large, for checking their joins
import sys, os
from PIL import Image, ImageDraw, ImageFont
here=os.path.dirname(os.path.abspath(__file__)); out,banner,text,px,cols,*ids=sys.argv[1:]; px=int(px); cols=int(cols)
rows=text.split("|"); fs={i:ImageFont.truetype(os.path.join(here,"..","..","qml","ArchDock","Rendering","fonts",i+".ttf"),px*2) for i in ids}
w=max(int(max(f.getlength(r) for r in rows)) for f in fs.values())//2+24; h=int(px*1.25)*len(rows)+34
W=w*cols; H=40+h*((len(ids)+cols-1)//cols); im=Image.new("RGB",(W*2,H*2),"#f4f5f8"); d=ImageDraw.Draw(im); d.rectangle((0,0,W*2,80),fill="#a11717"); d.text((24,18),banner,"white",ImageFont.load_default(40))
for k,i in enumerate(ids):
    x,y=(k%cols)*w*2,80+(k//cols)*h*2; d.text((x+16,y+8),i,"#a11717",ImageFont.load_default(32))
    for j,r in enumerate(rows): d.text((x+16,y+44+j*int(px*1.25)*2),r,"#10131a",fs[i])
im.resize((W,H),Image.LANCZOS).save(out); print(W,H)

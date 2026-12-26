"""Original HNS trophy textures for the NW4R button archive."""
from struct import pack
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
styles={
 'N64':('N64','#238856','#86f9a5'),
 'Arcade GP':('GP','#c34d1d','#ffac30'),
 'GCN':('GCN','#563ca8','#bdabff'),
 'DS':('DS','#1e6688','#82e7fc'),
 '3DS':('3DS','#c91b42','#ff98aa'),
 'SNES':('SNES','#5446af','#b2a1ff'),
 'Arcade GP2':('GP2','#1b56c7','#70ceff'),
 'Arcade DX':('DX','#981e68','#ff98d6')}
def trophy(label):
    text,base,light=styles[label]
    im=Image.new('RGBA',(384,384))
    draw=ImageDraw.Draw(im)
    dark='#241b35'
    gold='#ffb41b'
    cream='#fff4a8'
    def rect(box,r,fill,outline=None,w=1):
        draw.rounded_rectangle(box,min(r,(box[3]-box[1])//2-2),fill,outline,w)
    for x in (20,234):
        rect((x,62,x+130,213),56,None,dark,45)
        rect((x,62,x+130,213),56,None,gold,26)
        rect((x,62,x+130,213),56,None,cream,8)
    rect((155,196,229,328),18,gold,dark,12)
    rect((172,240,189,304),5,cream)
    rect((76,19,308,268),104,gold,dark,14)
    rect((92,35,292,247),88,base,cream,9)
    rect((68,24,316,75),18,gold,dark,12)
    rect((81,34,303,49),7,cream)
    rect((99,279,285,333),22,light,dark,13)
    rect((72,310,312,368),19,base,dark,14)
    rect((111,326,273,348),6,gold)
    rect((120,327,264,334),4,cream)
    font=ImageFont.truetype('arialbd.ttf',80 if len(text)==3 else (94 if len(text)<=2 else 68))
    draw.text((192,147),text,font=font,anchor='mm',fill='white',stroke_width=7,stroke_fill=dark)
    draw.polygon([(192,191),(201,204),(219,208),(204,219),(206,234),(192,227),(178,234),(180,219),(165,208),(183,204)],cream)
    # GX RGB5A3, 64x64, tiled in 4x4 blocks.
    pix=im.resize((64,64),Image.Resampling.LANCZOS).load()
    tpl=bytearray(pack('>5IHH6If4B',0x20af30,1,12,20,0,64,64,5,64,0,0,1,1,0,0,0,0,0))
    tpl.extend(bytes(64-len(tpl)))
    for y in range(0,64,4):
        for x in range(0,64,4):
            for j in range(4):
                for i in range(4):
                    r,g,b,a=pix[x+i,y+j]
                    value=(0x8000|(r>>3)<<10|(g>>3)<<5|(b>>3)) if a>=240 else ((a>>5)<<12|(r>>4)<<8|(g>>4)<<4|(b>>4))
                    tpl.extend(pack('>H',value))
    return bytes(tpl)
def textures(active=None):
    return {f'hns{i}.tpl':trophy(tag) for i,tag in enumerate(styles) if active is None or tag in active}



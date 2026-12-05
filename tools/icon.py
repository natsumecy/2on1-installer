# Draws icon.jpg (the hbmenu icon, 256x256): the header mark, two stacked tiles - the successor's
# (rainbow outline in the cursor's colours, with a soft glow) behind the console's (solid).
# usage: python3 tools/icon.py icon.jpg   (needs numpy and Pillow)
import numpy as np, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter
N=1024
yy,xx=np.mgrid[0:N,0:N].astype(np.float32)+0.5
ANCH=np.array([[0xCC,0xF7,0xFF],[0x88,0x77,0xFF],[0xFF,0xCC,0xCC],[0x00,0x66,0xFF],[0xCC,0xF7,0xFF]],np.float32)
def rr(x,y,w,h,r):            # coverage of a rounded rect
    cx,cy=x+w/2,y+h/2; qx=np.abs(xx-cx)-(w/2-r); qy=np.abs(yy-cy)-(h/2-r)
    d=np.hypot(np.maximum(qx,0),np.maximum(qy,0))+np.minimum(np.maximum(qx,qy),0)-r
    return np.clip(0.5-d,0,1)
def ring(x,y,w,h,r,t): return np.clip(rr(x,y,w,h,r)-rr(x+t,y+t,w-2*t,h-2*t,max(r-t,0)),0,1)
def rainbow(x,y,w,h,phase=0):
    cx,cy=x+w/2,y+h/2
    deg=(np.degrees(np.arctan2((yy-cy)/(h/2),(xx-cx)/(w/2)))-phase)%360
    k=(deg//90).astype(int); f=(deg/90-k)[...,None]
    return ANCH[k]+(ANCH[k+1]-ANCH[k])*f
def over(dst,col,a):
    a=a[...,None]; return dst*(1-a)+col*a
def bg(top,bot):
    t=(yy/N)[...,None]; return np.array(top,np.float32)*(1-t)+np.array(bot,np.float32)*t
def blur(a,r): return np.asarray(Image.fromarray((a*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r)),np.float32)/255

def icon(style, light=False, text=False):
    img=bg((246,246,248),(226,226,232)) if light else bg((40,40,46),(14,14,17))
    fg=np.array((22,22,26) if light else (246,246,248),np.float32)
    s=17 if not text else 13.5
    ox=(N-34*s)/2; oy=(N-34*s)/2-(70 if text else 0)
    bx,by,bw,br=ox+11*s,oy,23*s,7*s
    fx,fy,fw,fr=ox,oy+11*s,23*s,7*s
    gap=rr(ox-3*s,oy+8*s,29*s,29*s,9*s)
    col=rainbow(bx,by,bw,bw,0) if style=='outline' else rainbow(bx+bw*0.62-bw/2,by+bw*0.38-bw/2,bw,bw,-20)
    if style=='outline':
        back=ring(bx,by,bw,bw,br,3.2*s)*(1-gap)
        img=over(img,col,blur(back,28)*0.55)                       # glow
        img=over(img,col,back)
    else:                                                          # filled rainbow tile
        back=rr(bx,by,bw,bw,br)*(1-gap)
        img=over(img,col,blur(back,40)*0.45)
        hi=np.clip(1-(yy-by)/bw,0,1)[...,None]*0.18                # soft top light
        img=over(img,np.clip(col+255*hi,0,255),back)
    front=rr(fx,fy,fw,fw,fr)
    sh=blur(rr(fx,fy+0.8*s,fw,fw,fr),22)*(0.35 if light else 0.6)
    img=over(img,np.zeros(3,np.float32),sh*(1-front))
    img=over(img,fg,front)
    out=Image.fromarray(np.clip(img,0,255).astype(np.uint8))
    if text:
        d=ImageDraw.Draw(out)
        f=ImageFont.truetype("/System/Library/Fonts/ヒラギノ角ゴシック W6.ttc",120)
        t="2on1 UI"; w=d.textlength(t,font=f)
        d.text(((N-w)/2,oy+34*s+60),t,font=f,fill=tuple(int(c) for c in fg))
    return out.resize((256,256),Image.LANCZOS)

icon('outline').save(sys.argv[1], quality=95)

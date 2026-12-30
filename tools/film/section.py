# SECTION shot: along the recorded track of the cargo ship through the bend. Numbers come from the run files.
import csv,json,numpy as np,datetime as dt
from PIL import Image,ImageDraw,ImageFont
from style import C,FONT,DEPTH
FT=.3048; run='cooper.route/'
P=np.array([[float(r['x']),float(r['y'])] for r in csv.DictReader(open('ais/cooper_tracks.csv'))]); d=np.r_[0,np.cumsum(np.hypot(*np.diff(P,axis=0).T))]; g=np.arange(0,d[-1],5.); L=np.c_[np.interp(g,d,P[:,0]),np.interp(g,d,P[:,1])]
i0=np.hypot(*(L-[2100,5305]).T).argmin(); s=g-g[i0]; S0,S1=-200,440; k=(s>=S0)&(s<=S1); L,s=L[k],s[k]
def prof(md):
    F=list(csv.DictReader(open(run+f'faces_{md}.csv'))); Q=np.array([[float(r[k]) for k in('x0','y0','x1','y1','x2','y2')] for r in F]).reshape(-1,3,2); z=np.array([float(r['effective_depth_m'] or 0) for r in F]); lo,hi=Q.min(1),Q.max(1); o=[]
    for p in L:
        c=np.flatnonzero((lo<=p).all(1)&(hi>=p).all(1)); A,B,D=Q[c,0],Q[c,1],Q[c,2]; e=lambda a,b:(b[:,0]-a[:,0])*(p[1]-a[:,1])-(b[:,1]-a[:,1])*(p[0]-a[:,0]); q=np.c_[e(A,B),e(B,D),e(D,A)]; h=c[(q>=0).all(1)|(q<=0).all(1)]; o.append(z[h].min() if len(h) else np.nan)
    return np.array(o)
band,bed=prof('raw'),prof('advisory'); w=json.load(open(run+'tide_windows.json')); need=w['modes']['raw']['go_only']['level_needed_m']; win=w['modes']['raw']['go_only']['windows'][0]; pr=w['params']
print('band ft',sorted({round(x/FT,1) for x in band}),'bed ft min max',(np.nanmin(bed)/FT).round(1),(np.nanmax(bed)/FT).round(1),'at marker',(bed[np.abs(s).argmin()]/FT).round(1),'level ft',round(need/FT,2),win['open'],win['close'])
def hx(h): return tuple(int(h[i:i+2],16) for i in(1,3,5))
W,H=3840,2160; im=Image.new('RGB',(W,H),C['shade']); dr=ImageDraw.Draw(im); X=lambda v:(v-S0)/(S1-S0)*W; yz=lambda z:820+z*85.  # metres below chart datum
lvl=need; top=yz(-lvl)
for y in range(H): t=min(1,y/900); dr.line([(0,y),(W,y)],fill=tuple(int(a+(b-a)*t) for a,b in zip(hx(C['sky0']),hx(C['sky1']))))
c0,c1=hx(DEPTH[2][1]),hx(DEPTH[4][1])
for y in range(int(top),H): t=min(1,(y-top)/1100); dr.line([(0,y),(W,y)],fill=tuple(int(a+(b-a)*t) for a,b in zip(c0,c1)))
ov=Image.new('RGBA',(W,H)); od=ImageDraw.Draw(ov); red=hx(C['red'])
poly=[(X(a),yz(b)) for a,b in zip(s,band)]; od.polygon([(X(s[0]),H)]+poly+[(X(s[-1]),H)],fill=red+(150,))
hat=Image.new('L',(W,H)); hd=ImageDraw.Draw(hat); [hd.line([(q,0),(q+H,H)],fill=60,width=34) for q in range(-H,W,110)]
m_=Image.new('L',(W,H)); ImageDraw.Draw(m_).polygon([(X(s[0]),H)]+poly+[(X(s[-1]),H)],fill=255)
im.paste(ov,(0,0),ov); im.paste(Image.new('RGB',(W,H),hx(C['red_dark'])),(0,0),Image.fromarray((np.array(hat)*(np.array(m_)>0)).astype('u1')))
dr=ImageDraw.Draw(im); dr.line(poly,fill=C['closed'],width=9)
b=[(X(a),yz(z)) for a,z in zip(s,np.convolve(np.pad(bed,2,'edge'),np.ones(5)/5,'valid'))]; dr.polygon([(0,H)]+b+[(W,H)],fill=C['sand']); dr.line(b,fill=C['shore'],width=12)
dr.line([(0,top),(W,top)],fill=C['text'],width=6)
draft=pr['draft_m']; ukc=pr['ukc_margin_m']; xc,hl=X(-75),W*119/(S1-S0)/2; kl=yz(draft-lvl)  # length to scale, height as the vertical scale of the place
dr.polygon([(xc-hl,top-120),(xc+hl*1.07,top-150),(xc+hl*.93,kl),(xc-hl*.95,kl)],fill=C['hull']); dr.rectangle([xc-hl*.95,kl-22,xc+hl*.93,kl],fill=C['boot']); dr.rectangle([xc-hl*.92,top-330,xc-hl*.62,top-120],fill=C['house']); dr.rectangle([xc-hl*.82,top-400,xc-hl*.72,top-330],fill=C['funnel']); [dr.rectangle([xc-hl*.45+q*hl*.42,top-165,xc-hl*.12+q*hl*.42,top-125],fill=C['hatchway']) for q in range(3)]
y2=yz(draft+ukc-lvl); [dr.line([(q,y2),(q+46,y2)],fill=C['track'],width=8) for q in range(int(xc-hl*1.5),int(X(148)),80)]
f=lambda z,w_='Bold':ImageFont.truetype(FONT.format(w_),z)
def tag(x,y,t,c,ink=C['text'],z=52): w_=dr.textlength(t,font=f(z)); dr.rounded_rectangle((x,y,x+w_+52,y+z+34),40,fill=c); dr.text((x+26,y+12),t,font=f(z),fill=ink)
m0=np.abs(s).argmin(); tag(X(150),y2-46,f'{(draft+ukc)/FT:.0f} ft needed',C['track'],C['ink']); tag(X(-185),yz(band[m0])+50,f'Chart band: trusts {band[m0]/FT:.0f} ft',C['closed']); tag(X(-185),yz(bed[m0])+130,f'Rebuilt bed: {bed[m0]/FT:.0f} ft, confidence 0.09',C['shade'])
tag(X(60),top-120,f'Tide +{lvl/FT:.1f} ft',C['open'])
x0,x1,yb=2280,3700,440; tt=lambda z:dt.datetime.strptime(z,'%Y-%m-%dT%H:%MZ'); o,cl=tt(win['open']),tt(win['close']); h=lambda q:x0+(q.hour+q.minute/60)/24*(x1-x0)
dr.rounded_rectangle((x0-60,yb-190,x1+60,yb+150),36,fill=C['shade'])
lv=[(q['hour'],q['h']) for q in json.load(open('cooper_tide_day.json'))]; pts=[(x0+a/24*(x1-x0),yb-b*95) for a,b in lv]; dr.line(pts,fill=C['curve'],width=8); yn=yb-need*95; dr.line([(x0,yn),(x1,yn)],fill=C['track'],width=5)
for a in [w_ for w_ in w['modes']['raw']['go_only']['windows'] if w_['open'].startswith('2027-01-01')]: dr.rectangle([h(tt(a['open'])),yb+24,h(tt(a['close'])),yb+58],fill=C['track'])
dr.text((x0,yb+74),f"1 Jan 2027 · chart band opens {win['open'][11:16]}–{win['close'][11:16]} UTC",font=f(46),fill=C['text2'])
im.resize((1920,1080),Image.LANCZOS).save('sb/f5.png')

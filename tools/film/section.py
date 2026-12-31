# SECTION shots. rule: the same line on the surface without and with one rule. tide: the bend, the ship and the water. Every number is read from the run files.
# section.py rule OUT CHART OFF.glb ON.glb x0 y0 x1 y1 [tag=..] | section.py tide OUT
import csv,json,sys,numpy as np,datetime as dt
from PIL import Image,ImageDraw,ImageFont,ImageFilter
from style import C,FONT,DEPTH,FT
from prof import load,chart,line,along,crossings,beside
W,H=3840,2160; hx=lambda h:np.array([int(h[i:i+2],16) for i in(1,3,5)],float); f=lambda z,w_='Bold':ImageFont.truetype(FONT.format(w_),z)
def grad(y0,y1,c0,c1):  # a vertical gradient over the whole sheet
    t=np.clip((np.arange(H)-y0)/max(1,y1-y0),0,1)[:,None]; return Image.fromarray(np.broadcast_to((hx(c0)*(1-t)+hx(c1)*t)[:,None],(H,W,3)).astype('u1'))
def below(poly): m=Image.new('L',(W,H)); ImageDraw.Draw(m).polygon([(poly[0][0],H)]+poly+[(poly[-1][0],H)],fill=255); return m
def scene(top,bed,deep):  # sky, water, seabed with a soft inner shade
    im=grad(0,top,C['sky0'],C['sky1']); im.paste(grad(top,deep,DEPTH[2][1],DEPTH[5][1]).crop((0,int(top),W,H)),(0,int(top)))
    m=below(bed); im.paste(grad(min(y for _,y in bed),H,C['sand0'],C['sand1']),(0,0),m)
    sh=Image.new('L',(W,H)); ImageDraw.Draw(sh).line(bed,fill=130,width=90); sh=sh.filter(ImageFilter.GaussianBlur(45)); im.paste(Image.new('RGB',(W,H),C['ink']),(0,0),Image.fromarray((np.array(sh)*(np.array(m)>0)*.45).astype('u1'))); return im
def tag(dr,x,y,t,c,ink=C['text'],z=60,left=False):
    w_=dr.textlength(t,font=f(z)); x=x-w_-60 if left else x; dr.rounded_rectangle((x,y,x+w_+60,y+z+36),(z+36)//2,fill=c); dr.text((x+30,y+11),t,font=f(z),fill=ink)
def dash(dr,p,c,w_,on=46,off=30):
    p=np.array(p); d=np.r_[0,np.cumsum(np.hypot(*np.diff(p,axis=0).T))]
    for a in np.arange(0,d[-1],on+off): g=np.linspace(a,min(a+on,d[-1]),8); dr.line([(np.interp(q,d,p[:,0]),np.interp(q,d,p[:,1])) for q in g],fill=c,width=w_)
def datum(dr,x,y,z,kind,up=True):  # a charted depth: diamond for an isobath, disc for a sounding
    r=22; dr.polygon([(x,y-r-6),(x+r+6,y),(x,y+r+6),(x-r-6,y)],fill=C['charted'],outline=C['ink'],width=5) if kind=='line' else dr.ellipse((x-r,y-r,x+r,y+r),fill=C['charted'],outline=C['ink'],width=5)
    t=f'{z/FT:.0f} ft'; w_=dr.textlength(t,font=f(58)); dr.text((x-w_/2,y-r-88 if up else y+r+14),t,font=f(58),fill=C['label'],stroke_width=5,stroke_fill=C['ink'])
def rule(out,ch,off,on,x0,y0,x1,y1,opt):
    p,q=(x0,y0),(x1,y1); S,I=chart(ch); P,s=line(p,q,3.); a,b=along(load(off),P),along(load(on),P); L=s[-1]; ok=np.isfinite(a)&np.isfinite(b); a,b=a[ok],b[ok]; s=s[ok]
    top=520.; mx=max(a.max(),b.max()); z0=0.
    if 'zoom' in opt: z0=min(a.min(),b.min()); top=560.  # a window below the surface
    k=(H*.86-top)/(mx-z0); X=lambda v:v/L*W; Y=lambda z:top+(z-z0)*k
    on_=[(X(u),Y(v)) for u,v in zip(s,b)]; of=[(X(u),Y(v)) for u,v in zip(s,a)]; im=scene(0. if z0 else top,on_,H)
    d_=Image.new('L',(W,H)); ImageDraw.Draw(d_).polygon(of+on_[::-1],fill=110); im.paste(Image.new('RGB',(W,H),C['closed']),(0,0),d_)
    dr=ImageDraw.Draw(im); z0 or dr.line([(0,top),(W,top)],fill=C['text'],width=6); dash(dr,of,C['without'],13); dr.line(on_,fill=C['text'],width=15,joint='curve')
    used=[]; 
    for t,z,kind in [(t,l,'line') for t,l in crossings(I,p,q) if l>0]+[(t,l,'spot') for t,l,n in beside(S,p,q,float(opt.get('near',45))) if l>0]:
        if all(abs(X(t)-u)>150 for u in used): used.append(X(t)); datum(dr,X(t),Y(z),z,kind)
    j=np.abs(a-b).argmax(); print(out,'largest difference ft',round((a-b)[j]/FT,1),'at depth',round(b[j]/FT),'ft; without',round(a[j]/FT),'ft; line m',round(L),'vertical x',round(k/(W/L),1),'charted',used and len(used))
    tag(dr,X(s[j])+70,Y(a[j])+ (60 if a[j]>b[j] else -130),opt.get('off','Without the rule').replace('_',' '),C['closed']); jx=int(len(s)*float(opt.get('with',.2))); tag(dr,X(s[jx])+40,Y(b[jx])-170,opt.get('on','With the rule').replace('_',' '),C['text'],C['ink'])
    im.resize((1920,1080),Image.LANCZOS).save(out)
def ship(dr,xs,xb,wl,keel,ppm):  # a small cargo ship from stern xs to bow xb; ppm: pixels per metre along
    L=xb-xs; dk=wl-(keel-wl)*.5; h=keel-wl; u=lambda a:xs+a*L
    hull=[(u(0),dk-.12*h),(u(.13),dk-.12*h),(u(.14),dk),(u(.86),dk),(u(.9),dk-.3*h),(u(1.),dk-.42*h),(u(.975),wl),(u(.965),wl+.35*h),(u(.985),wl+.55*h),(u(.985),wl+.8*h),(u(.955),keel),(u(.07),keel),(u(.045),wl+.72*h),(u(.012),wl+.3*h)]
    dr.polygon(hull,fill=C['hull']); dr.polygon([(u(.0145),wl+.36*h),(u(.965),wl+.36*h),(u(.985),wl+.55*h),(u(.985),wl+.8*h),(u(.955),keel),(u(.07),keel),(u(.045),wl+.72*h)],fill=C['boot']); dr.line([(u(.011),wl+.33*h),(u(.965),wl+.33*h)],fill=C['house'],width=7)
    dr.ellipse((u(.012),keel-.42*h,u(.03),keel-.02*h),fill=C['funnel']); dr.rectangle((u(-.002),wl+.45*h,u(.008),keel),fill=C['hull'])
    t0=dk-.12*h
    for i,(a,b,q) in enumerate(((.022,.126,.34),(.022,.122,.34),(.022,.118,.34),(.018,.124,.32))):
        dr.rectangle((u(a),t0-q*h,u(b),t0),fill=C['house']); [dr.rectangle((u(a+.008+w_*.0145),t0-q*h*.68,u(a+.016+w_*.0145),t0-q*h*.34),fill=C['hull']) for w_ in range(6) if a+.016+w_*.0145<b-.004]; t0-=q*h+4
    dr.rectangle((u(.035),t0-.42*h,u(.062),t0),fill=C['funnel']); dr.line([(u(.095),t0),(u(.095),t0-.75*h)],fill=C['house'],width=12); dr.line([(u(.085),t0-.5*h),(u(.105),t0-.5*h)],fill=C['house'],width=9)
    for a in (.17,.4,.63): dr.rectangle((u(a),dk-.2*h,u(a+.205),dk),fill=C['hatchway']); [dr.line([(u(a+w_*.0205),dk-.2*h),(u(a+w_*.0205),dk)],fill=C['hull'],width=4) for w_ in range(1,10)]
    for a in (.387,.617): dr.line([(u(a),dk),(u(a),dk-1.05*h)],fill=C['house'],width=16); dr.line([(u(a),dk-.95*h),(u(a+.12),dk-.55*h)],fill=C['house'],width=11)
    dr.line([(u(.93),dk-.3*h),(u(.93),dk-1.*h)],fill=C['house'],width=10)
def tide(out):
    run='cooper.route/'; T=np.array([[float(r['x']),float(r['y'])] for r in csv.DictReader(open('ais/cooper_tracks.csv'))]); d=np.r_[0,np.cumsum(np.hypot(*np.diff(T,axis=0).T))]; g=np.arange(0,d[-1],2.); L=np.c_[np.interp(g,d,T[:,0]),np.interp(g,d,T[:,1])]
    i0=np.hypot(*(L-[2100,5305]).T).argmin(); s=g-g[i0]; S0,S1=-150,110; k=(s>=S0)&(s<=S1); L,s=L[k],s[k]
    F=list(csv.DictReader(open(run+'faces_raw.csv'))); Q=np.array([[[float(r[f'x{i}']),float(r[f'y{i}']),-float(r['effective_depth_m'] or 0)] for i in range(3)] for r in F]); band=along((Q.reshape(-1,3),np.arange(len(Q)*3).reshape(-1,3)),L); bed=along(load('cooper.surface.glb'),L)
    w=json.load(open(run+'tide_windows.json')); m=w['modes']['raw']['go_only']; lvl=m['level_needed_m']; win=m['windows'][0]; pr=w['params']; draft,ukc=pr['draft_m'],pr['ukc_margin_m']; m0=np.abs(s).argmin()
    print('band ft',sorted({round(x/FT,1) for x in band}),'bed ft at marker',round(bed[m0]/FT,1),'level ft',round(lvl/FT,2),win)
    ppm=W/(S1-S0); VE=2.6; X=lambda v:(v-S0)*ppm; top=1120.; Y=lambda z:top+(z+lvl)*ppm*VE  # z below chart datum
    b=[(X(u),Y(v)) for u,v in zip(s,bed)]; im=scene(top,b,H*.95); dr=ImageDraw.Draw(im)
    bd=[(X(u),Y(v)) for u,v in zip(s,band)]; mask=np.array(below(bd))*(1-(np.array(below(b))>0)); hat=Image.new('L',(W,H)); hd=ImageDraw.Draw(hat); [hd.line([(q,0),(q+H,H)],fill=255,width=30) for q in range(-H,W,100)]
    im.paste(Image.new('RGB',(W,H),C['red']),(0,0),Image.fromarray((mask*.62).astype('u1'))); im.paste(Image.new('RGB',(W,H),C['red_light']),(0,0),Image.fromarray((mask*(np.array(hat)>0)*.55).astype('u1')))
    dr=ImageDraw.Draw(im); dr.line(b,fill=C['shore'],width=12); dr.line(bd,fill=C['closed'],width=12); dr.line([(0,top),(W,top)],fill=C['text'],width=6)
    x0=X(-118); ship(dr,x0,x0+119*ppm,top,Y(draft-lvl),ppm); yn=Y(draft+ukc-lvl); dash(dr,[(0,yn),(W,yn)],C['track'],9)
    S,I=chart('cooper.chart'); n=0
    for k_,z in [(np.hypot(*(L-q[:2]).T).argmin(),q[2]) for q in S if np.hypot(*(L-q[:2]).T).min()<50]:
        if not -140<s[k_]<92: continue
        n+=1; datum(dr,X(s[k_]),Y(z),z,'spot',up=False); print('sounding',round(z/FT,1),'at',round(s[k_]),'off the line',round(np.hypot(*(S[:,:2]-L[k_]).T).min()))
    tag(dr,W-90,yn-125,f'{(draft+ukc)/FT:.0f} ft needed',C['track'],C['ink'],left=True); tag(dr,X(-60),Y(bed[m0])+190,f'By the chart: {band[m0]/FT:.0f} ft',C['closed']); tag(dr,X(18),Y(bed[m0])+190,f'Rebuilt bed: {bed[m0]/FT:.0f} ft',C['shade'])
    tag(dr,W-90,top-125,f'Tide +{lvl/FT:.1f} ft',C['curve'],C['ink'],left=True)
    x0,x1,yb=2330,3720,500; tt=lambda z:dt.datetime.strptime(z,'%Y-%m-%dT%H:%MZ'); h=lambda q:x0+(q.hour+q.minute/60)/24*(x1-x0); lv=[(q['hour'],q['h']) for q in json.load(open('cooper_tide_day.json'))]
    dr.line([(x0+a/24*(x1-x0),yb-b_*110) for a,b_ in lv],fill=C['curve'],width=12); yq=yb-lvl*110; dash(dr,[(x0,yq),(x1,yq)],C['track'],7)
    for a in [w_ for w_ in m['windows'] if w_['open'].startswith('2027-01-01')]: dr.rounded_rectangle((h(tt(a['open'])),yb+40,h(tt(a['close'])),yb+72),16,fill=C['track'])
    dr.text((x0,yb+96),f"Enough water by the chart band: {win['open'][11:16]} to {win['close'][11:16]}",font=f(56),fill=C['text2']); im.resize((1920,1080),Image.LANCZOS).save(out)
if sys.argv[1]=='tide': tide(sys.argv[2])
else: a=sys.argv[2:]; rule(a[0],a[1],a[2],a[3],*map(float,a[4:8]),dict(q.split('=') for q in a[8:]))

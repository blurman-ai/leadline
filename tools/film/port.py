# The port frames: signs over the plan of the way out, the two halves of the close, the ship across the river, the hops from sounding to sounding.
# port.py f0|f5|f5b|f6   reads sb/chart.png (camera PLAN), sb/pairchart.png, sb/pairbed.png (PAIR), sb/hops.png (BEND) of shot.py with their json, and NAME.go.json (go_area.py)
import csv,json,math,sys,numpy as np
from PIL import Image,ImageDraw
from style import C,FT,PLACE
import section as X
N='cooperport'; J=json.load(open(N+'.go.json')); T=np.array([[float(r['x']),float(r['y'])] for r in csv.DictReader(open(f'ais/{N}_tracks.csv'))]); f=X.f; BERTH,SEA=T[0],T[-1]
def at(p,cam='PLAN'):  # a point of the chart on the 1920x1080 plan
    x,y,d,az,_=PLACE[N]['cam'][cam]; a=math.radians(az); k=1920/(d*.72*1000); u,v=p[0]-x,p[1]-y; return 960+(u*math.cos(a)-v*math.sin(a))*k,540-(u*math.sin(a)+v*math.cos(a))*k
def pill(d,x,y,t,c,ink,z=30): w=d.textlength(t,font=f(z)); d.rounded_rectangle((x,y,x+w+z*1.4,y+z*1.66),z*.83,fill=c); d.text((x+z*.7,y+z*.2),t,font=f(z),fill=ink); return w+z*1.4
def berth(d,x,y):  # a bollard in a disc
    d.ellipse((x-24,y-24,x+24,y+24),fill=C['text'],outline=C['ink'],width=4); d.rectangle((x-5,y-8,x+5,y+11),fill=C['ink']); d.rounded_rectangle((x-11,y-13,x+11,y-5),4,fill=C['ink']); d.rectangle((x-13,y+9,x+13,y+13),fill=C['ink'])
def shut(d,x,y,r=33):  # no entry
    d.ellipse((x-r-5,y-r-5,x+r+5,y+r+5),fill=C['text']); d.ellipse((x-r,y-r,x+r,y+r),fill=C['gap']); d.rounded_rectangle((x-r*.62,y-r*.19,x+r*.62,y+r*.19),3,fill=C['text'])
def marks(cam='PLAN'):  # beside each break of the chart's go area; the size follows its length
    o=[]
    for b in J['chart']['breaks']:
        p,q=(np.array(at(v,cam)) for v in b['at']); m=(p+q)/2; n=np.array([q[1]-p[1],p[0]-q[0]]); n/=np.hypot(*n); r=40 if b['along_track_m']>300 else 24; c=m+n*(r+(70 if r>30 else 48)); o.append((c,r))
    return o
def closed(d,cam='PLAN'):
    for c,r in marks(cam): shut(d,*c,r)
def signs(d,cam='PLAN',words=True):
    x,y=at(BERTH,cam); berth(d,*((x-6,y-30) if words else (x-30,y))); words and pill(d,x+28,y-55,'Berth',C['text'],C['ink'])
    y=[at(p,cam)[1] for p in T if at(p,cam)[0]<1900][-1]; w=d.textlength('Sea',font=f(30))+42+56; pill(d,1920-w-14,y+98,'Sea',C['text'],C['ink']); a,b=1920-50,y+123; d.line((a-14,b,a+22,b),fill=C['text'],width=8); d.polygon([(a+18,b-15),(a+42,b),(a+18,b+15)],fill=C['text'])
def still(o,im,js): im.convert('RGB').save(f'sb/{o}.png'); json.dump(js,open(f'sb/{o}.json','w'))
def dots(d,js,cut=0,to=1080,dy=0,few=9,cam='PLAN'):  # every sounding as a small dot; the json keeps only the few that carry a number, along the way, and one mark for 18 and 30 ft
    r=PLACE[N]['dot']; way=np.array([at(p,cam) for p in T]); S=[(x,y-cut+dy,z) for x,y,z in js['soundings'] if cut+6<y<to-6]
    for x,y,z in S: d.ellipse((x-r,y-r,x+r,y+r),fill=C['charted'],outline=C['ink'],width=1)
    t=np.linspace(0,1,9)[:,None]; line=np.concatenate([p+(q-p)*t for p,q in zip(way,way[1:])]); near=lambda x,y:np.hypot(*(line-[x,y+cut-dy]).T).min(); out=[]
    busy=[at(BERTH,cam)]+[tuple(c) for c,_ in marks(cam)]
    for x,y,z in sorted(S,key=lambda s:s[0]):
        if near(x,y)<16 and 200<x<1700 and y-dy>(240 if dy==0 else 30) and all(np.hypot(x-u,y-v)>210 for u,v,_ in out) and all(np.hypot(x-u,y+cut-dy-v)>90 for u,v in busy) and len(out)<few: out.append((x,y,z))
    L=[]
    for q in(18,30):
        c=[(x,y-cut+dy,z) for x,y,z in js['labels'] if round(z)==q and cut+30<y<to-30 and 300<x<1700]; c=[v for v in c if (v[1]>240 or dy) and all(np.hypot(v[0]-u,v[1]-w)>120 for u,w,_ in out+L)]
        if c: L.append(max(c,key=lambda v:min(abs(v[0]-u)+3*abs(v[1]-w) for u,w,_ in S)))
    return out,L
def f0():
    im=Image.open('sb/chart.png').convert('RGB'); js=json.load(open('sb/chart.json')); d=ImageDraw.Draw(im); js['soundings'],js['labels']=dots(d,js); signs(d); closed(d); still('f0',im,js)
def f6():  # one camera, two strips of it at one scale; the first is taller by the room of the title
    im=Image.new('RGB',(1920,1080)); js=dict(mark={},soundings=[],labels=[]); base=816
    for n,h,y0,t,c in(('pairchart',600,0,'By the chart',C['gap']),('pairbed',480,600,'Rebuilt seabed',C['go'])):
        cut=base-h; p=Image.open(f'sb/{n}.png').convert('RGB'); q=json.load(open(f'sb/{n}.json')); d=ImageDraw.Draw(p)
        if n=='pairchart': both=q['soundings']
        same=lambda v:min((w for w in q['soundings'] if abs(w[2]-v[2])<.01 and math.hypot(w[0]-v[0],w[1]-v[1])<30),key=lambda w:math.hypot(w[0]-v[0],w[1]-v[1]),default=None)  # the same sounding in this half
        q['soundings']=[same(v) or v for v in both]  # one that the track covers on the seabed stays where the chart has it
        s,l=dots(d,dict(soundings=q['soundings'],labels=q['labels']),cut,base,cut,6,'PAIR');
        if n=='pairbed': s=[same(v) for v in first]  # the same numbers in both halves
        first=s; signs(d,'PAIR',False); n=='pairchart' and closed(d,'PAIR'); pill(d,1130,716,t,c,C['text'],36)
        im.paste(p.crop((0,cut,1920,base)),(0,y0)); js['soundings']+=[(x,y-cut+y0,z) for x,y,z in s]; js['labels']+=[(x,y-cut+y0,z) for x,y,z in l]
    d=ImageDraw.Draw(im); d.rectangle((0,596,1920,604),fill=C['text']); t=f"Tide +{J['level_m']/FT:.1f} ft"; w=d.textlength(t,font=f(30))+42; pill(d,40,600-25,t,C['curve'],C['ink']); still('f6',im,js)  # one water for both halves
def hand_geometry():
    need=J['ship']['draught_m']+J['margin_m']-J['level_m']; S,_=X.chart(N+'.chart'); (a,b)=J['chart']['breaks'][-1]['at']
    d=np.r_[0,np.cumsum(np.hypot(*np.diff(T,axis=0).T))]; g=np.arange(0,d[-1],5.); L=np.c_[np.interp(g,d,T[:,0]),np.interp(g,d,T[:,1])]; k0,k1=[np.hypot(*(L-p).T).argmin()*5. for p in(np.array(a),np.array(b))]
    st=[]
    for x,y,z in S:
        e=np.hypot(*(L-[x,y]).T); i=e.argmin()
        if e[i]<62 and k0-330<g[i]<k1+330 and z>=need: st.append((g[i],x,y,z))
    st.sort(); keep=[]
    for s in st:
        if not keep or s[0]-keep[-1][0]>45: keep.append(s)
    print('hops ft',[round(s[3]/FT) for s in keep])
    P=[tuple(2*v for v in at(s[1:3],'BEND')) for s in keep]
    crosses=[]
    for x,y,z in S:
        u,v=(2*w for w in at((x,y),'BEND'))
        if z<need and -50<u<3900 and -50<v<2200 and (e:=np.hypot(*(L-[x,y]).T)).min()<430 and k0-450<g[e.argmin()]<k1+450:
            crosses.append((u,v))
    return crosses,P


def hand_arrow(p,q):
    t=np.linspace(0,1,60)[:,None]
    p_,q_=np.array(p),np.array(q)
    v=q_-p_
    h=np.array([v[1],-v[0]])
    h=h if h[1]<0 or abs(h[1])<abs(h[0])*.2 and h[0]>0 else -h
    c=p_+t*v+h*.38*4*t*(1-t)*.6
    return c[(np.linalg.norm(c-p_,axis=1)>52)&(np.linalg.norm(c-q_,axis=1)>56)]


def f5b():
    im=Image.open('sb/hops.png').convert('RGB')
    js=json.load(open('sb/hops.json'))
    big=im.resize((3840,2160),Image.LANCZOS)
    dr=ImageDraw.Draw(big)
    crosses,P=hand_geometry()
    for u,v in crosses:
        dr.line((u-24,v-24,u+24,v+24),fill=C['gap'],width=12)
        dr.line((u-24,v+24,u+24,v-24),fill=C['gap'],width=12)
    for p,q in zip(P,P[1:]):
        c=hand_arrow(p,q)
        X.dash(dr,c,C['text'],13,38,20); w=c[-1]-c[-5]; w/=np.hypot(*w); n_=np.array([-w[1],w[0]]); tip=c[-1]+w*16; dr.polygon([tuple(tip),tuple(tip-w*42+n_*24),tuple(tip-w*42-n_*24)],fill=C['text'])
    for p in P: dr.ellipse((p[0]-48,p[1]-48,p[0]+48,p[1]+48),fill=C['go'],outline=C['text'],width=9)
    for x,y,_ in js['soundings']: dr.ellipse((2*x-13,2*y-13,2*x+13,2*y+13),fill=C['charted'],outline=C['ink'],width=4)  # gold in every view
    near=lambda v:min(math.hypot(v[0]-u,(v[1]-w)*1.8) for u,w,_ in js['soundings']); js['labels']=[v for v in js['labels'] if near(v)>55]
    still('f5b',big.resize((1920,1080),Image.LANCZOS),js)
def bow(dr,x,wl,k,B,dr_):  # the ship from ahead, k pixels per metre both ways; beam and draught are true, the upper works a plain drawing
    b=B/2*k; q=lambda u,v:(x+u*k,wl-v*k); r=1.4; arc=[(B/2-r+r*math.sin(t),-dr_+r-r*math.cos(t)) for t in np.linspace(0,math.pi/2,14)]; half=[(0,-dr_)]+arc+[(B/2,2.6)]
    dr.rectangle((*q(-6.4,12.6),*q(6.4,2.)),fill=C['house']); dr.rectangle((*q(-7.6,15.4),*q(7.6,12.4)),fill=C['house']); dr.rectangle((*q(-7.,14.8),*q(7.,13.5)),fill=C['hull']); [dr.line((*q(u,14.9),*q(u,13.4)),fill=C['house'],width=9) for u in np.linspace(-5.4,5.4,7)]
    dr.rectangle((*q(-1.6,18.),*q(1.6,15.4)),fill=C['funnel']); dr.line((*q(0,21.),*q(0,15.4)),fill=C['house'],width=16); dr.line((*q(-1.8,19.6),*q(1.8,19.6)),fill=C['house'],width=11)
    [dr.rectangle((*q(u-.45,v+.8),*q(u+.45,v)),fill=C['hull']) for v in(10.6,8.4) for u in(-5,-3,-1,1,3,5)]
    top=[(-u,v) for u,v in half[1:]][::-1]; dr.polygon([q(*p) for p in top+half]+[q(B/2+.1,3.4),q(0,5.2),q(-B/2-.1,3.4)],fill=C['hull']); boot=[p for p in half if p[1]<-1.1]; e=boot+[(B/2,-1.1)]; dr.polygon([q(-u,v) for u,v in e[::-1]]+[q(u,v) for u,v in e],fill=C['boot']); dr.line((*q(-B/2,-1.),*q(B/2,-1.)),fill=C['house'],width=9)
    dr.line((*q(0,5.2),*q(0,-dr_+.3)),fill=C['ink'],width=9); [dr.ellipse((*q(u-.5,2.4),*q(u+.5,1.4)),fill=C['ink']) for u in(-4,4)]
    return [q(-u,v) for u,v in arc[::-1]]+[q(u,v) for u,v in arc]
def bow_profile():
    reference = np.array([2304.8, 5295.9])
    soundings, _ = X.chart(N+'.chart')
    x, y, depth = soundings[np.linalg.norm(soundings[:, :2]-reference, axis=1).argmin()]
    sounding = np.array([x, y])
    a, b = sorted(np.argsort(np.linalg.norm(T-sounding, axis=1))[:2])
    direction = T[b]-T[a]
    direction /= np.linalg.norm(direction)
    normal = np.array([-direction[1], direction[0]])
    offset = abs((sounding-T[a]) @ normal)
    distances = np.arange(-20.5, 20.6, .5)
    bed = X.along(X.load(N+'.surface.glb'), sounding + distances[:, None]*normal)
    band, level, draught = 5.4, J['level_m'], J['ship']['draught_m']
    print('sounding ft', round(depth/FT, 1), 'm from the track', round(offset, 1),
          'bed ft', round(bed.min()/FT, 1), round(bed.max()/FT, 1),
          'under the keel ft', round((depth+level-draught)/FT, 1),
          'chart short by ft', round((draught-band)/FT, 1),
          'and at this level', round((draught-band-level)/FT, 1))
    return distances, bed, depth, band


def draw_bow(profile, level):
    u, bed, z, band = profile
    W,H=X.W,X.H; h=W//2; k=48.; g=J['ship']; lv=level
    d0=1200.; Y=lambda q_:d0+q_*k  # depth below chart datum; the seabed does not move, the water does
    out=Image.new('RGB',(W,H)); XS=lambda c,q_:c+q_*k; line=[(XS(h/2,q_),Y(b)) for q_,b in zip(u,bed)]
    R=X.scene(Y(-lv),line,H).crop((0,0,h,H)); dr=ImageDraw.Draw(R); bow(dr,h/2,Y(-lv),k,g['beam_m'],g['draught_m']); dr.line([(0,Y(-lv)),(h/2-g['beam_m']/2*k,Y(-lv))],fill=C['text'],width=8); dr.line([(h/2+g['beam_m']/2*k,Y(-lv)),(h,Y(-lv))],fill=C['text'],width=8); X.dash(dr,[(0,Y(0)),(h/2-g['beam_m']/2*k,Y(0))],C['text'],6); X.dash(dr,[(h/2+g['beam_m']/2*k,Y(0)),(h,Y(0))],C['text'],6); dr.line(line,fill=C['shore'],width=14)
    L=X.scene(Y(-lv),line,H).crop((0,0,h,H)); dr=ImageDraw.Draw(L); red=Image.new('RGB',(h,H),C['red']); hd=ImageDraw.Draw(red); [hd.line([(q_,H),(q_+H,0)],fill=C['gap'],width=62) for q_ in range(-H,h,100)]; m=Image.new('L',(h,H)); ImageDraw.Draw(m).rectangle((0,Y(band),h,H),fill=255); L.paste(red,(0,0),m); dr.line([(0,Y(-lv)),(h,Y(-lv))],fill=C['text'],width=8); X.dash(dr,[(0,Y(0)),(h,Y(0))],C['text'],6); keel=bow(dr,h/2,Y(-lv),k,g['beam_m'],g['draught_m']); m2=Image.new('L',(h,H)); ImageDraw.Draw(m2).rectangle((0,Y(band),h,H),fill=45); L.paste(red,(0,0),m2); dr=ImageDraw.Draw(L); side=[(keel[0][0],Y(band))]+keel+[(keel[-1][0],Y(band))]; dr.line(side,fill=C['text'],width=12,joint='curve'); dr.line([(0,Y(band)),(h,Y(band))],fill=C['charted'],width=16)
    out.paste(L,(0,0)); out.paste(R,(h,0)); dr=ImageDraw.Draw(out); dr.rectangle((h-8,0,h+8,H),fill=C['text'])
    for c in(h/2,h*1.5): X.datum(dr,c,Y(z),z,'spot',up=False)
    x=70; t=f'{band/FT:.0f} ft'; dr.text((x,Y(band)-84),t,font=f(64),fill=C['label'],stroke_width=6,stroke_fill=C['ink'])
    t=f"Tide +{J['level_m']/FT:.1f} ft"; X.tag(dr,h-(dr.textlength(t,font=f(60))+60)/2,Y(-J['level_m'])-130,t,C['curve'],C['ink'])  # one water for both halves
    X.tag(dr,70,H-400,'By the chart',C['shade'],z=72); X.tag(dr,h+70,H-400,'Rebuilt seabed',C['go'],z=72)
    return out.resize((1920,1080),Image.LANCZOS)


def f5():
    draw_bow(bow_profile(), J['level_m']).save('sb/f5.png')


if __name__ == '__main__' and sys.argv[1:2] == ['f5-sequence']:
    from pathlib import Path
    profile = bow_profile()
    for level, filename, size in json.loads(Path(sys.argv[2]).read_text()):
        target = Path(filename)
        if target.is_file():
            continue
        image = draw_bow(profile, level)
        if size != 100:
            image = image.resize((1920*size//100,1080*size//100),Image.LANCZOS)
        temp = target.with_suffix('.part.png')
        image.save(temp)
        temp.replace(target)
elif __name__ == '__main__':
    for q in sys.argv[1:]: globals()[q]()

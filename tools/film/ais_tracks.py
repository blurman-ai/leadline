# passages from filtered MarineCadastre rows; faces test against the program triangles (run from data/film259_style/ais)
import glob,numpy as np,pandas as pd
from PIL import Image,ImageDraw
from scipy.spatial import cKDTree
import os; T=os.environ["AIS_RAW"]
a=pd.concat([pd.read_csv(f,dtype={"VesselName":str}) for f in sorted(glob.glob(T+"/f_AIS*.csv"))],ignore_index=True)
a["t"]=pd.to_datetime(a.BaseDateTime); a=a.drop_duplicates(["MMSI","t"]).sort_values(["MMSI","t"])
def kind(v):
    if pd.isna(v): return "unknown"
    v=int(v)
    if v==30 or v in(1001,1002): return "fishing"
    if v in(31,32,52,1023,1025): return "tug/tow"
    if v in(36,37,1019): return "pleasure/sail"
    if 60<=v<=69 or 1012<=v<=1015: return "passenger"
    if 70<=v<=79 or v in(1003,1004,1016): return "cargo"
    if 80<=v<=89 or v in(1017,1024): return "tanker"
    if 40<=v<=49: return "high-speed"
    return "other"
def mode(s):
    s=s[s>0] if s.dtype.kind in "if" else s.dropna(); return s.mode().iat[0] if len(s) else np.nan
info=a.groupby("MMSI").agg(name=("VesselName",mode),vt=("VesselType",mode),L=("Length",mode),W=("Width",mode))
def faces(n):
    f=pd.read_csv(f"../{n}.route/faces_advisory.csv"); P=f[["x0","y0","x1","y1","x2","y2"]].values.reshape(-1,3,2)
    C=P.mean(1); R=np.sqrt(((P-C[:,None])**2).sum(2)).max(1); return P,f.status.values,f.effective_depth_m.values,C,R
def locate(F,q,cell=250.0,_cache={}):
    """index of the triangle containing each point (barycentric sign test), -1 if none; candidates from a bounding-box grid"""
    P=F[0]
    if id(P) not in _cache:
        G={}; lo=np.floor(P.min(1)/cell).astype(int); hi=np.floor(P.max(1)/cell).astype(int)
        for i,((a,b),(c,d)) in enumerate(zip(lo.tolist(),hi.tolist())):
            for u in range(a,c+1):
                for v in range(b,d+1): G.setdefault((u,v),[]).append(i)
        _cache[id(P)]={k:np.array(v) for k,v in G.items()}
    G=_cache[id(P)]; out=np.full(len(q),-1)
    if not len(q): return out
    u,inv=np.unique(np.floor(q/cell).astype(np.int64),axis=0,return_inverse=True); inv=inv.ravel(); order=np.argsort(inv,kind="stable"); ends=np.cumsum(np.bincount(inv))
    for k,j in zip(map(tuple,u.tolist()),np.split(order,ends[:-1])):
        c=G.get(k)
        if c is None: continue
        for jj in np.array_split(j,len(j)*len(c)//2000000+1):
            A=P[c][None]-q[jj][:,None,None,:]
            s=np.stack([A[...,i,0]*A[...,(i+1)%3,1]-A[...,i,1]*A[...,(i+1)%3,0] for i in range(3)],-1)
            ok=((s>=-1e-6).all(-1)|(s<=1e-6).all(-1))&(np.abs(s.sum(-1))>1e-6)
            h=ok.any(1); out[jj[h]]=c[ok[h].argmax(1)]
    return out
def crosses(g,lat,lo,hi):
    y=g.LAT.values; x=g.LON.values; i=np.nonzero((y[:-1]-lat)*(y[1:]-lat)<0)[0]
    if not len(i): return 0
    xc=x[i]+(x[i+1]-x[i])*(lat-y[i])/(y[i+1]-y[i]); ok=(xc>lo)&(xc<hi)
    return int(np.sign(y[i+1]-y[i])[ok][0]) if ok.any() else 0
PL=dict(favorite=dict(geo=(-135.0,58.2,58412.82986693253),box=(30,27000,9000,33300),win=(-135.25,-134.45,58.15,58.75)),
        rudyerd=dict(geo=(-131.3696768,55.5,62811.947211512379),box=(23500,35700,100,13500),win=(-131.15,-130.45,55.35,55.75)))
days=sorted(a.t.dt.date.unique()); print("days with rows",len(days),{y:sum(d.year==y for d in days) for y in(2017,2019)})
for n,c in PL.items():
    lon0,lat0,mx=c["geo"]; bx=c["box"]; F=faces(n); P,S,E,_,_=F
    w=c["win"]; s=a[a.LON.between(w[0],w[1])&a.LAT.between(w[2],w[3])].copy()
    s["x"]=(s.LON-lon0)*mx; s["y"]=(s.LAT-lat0)*111320
    s["seg"]=((s.MMSI!=s.MMSI.shift())|(s.t.diff().dt.total_seconds()>1800)).cumsum()
    tr=[]; ves=[]; k=0
    for _,g in s.groupby("seg",sort=False):
        if len(g)<5: continue
        if n=="favorite":
            fa=crosses(g,58.43,-134.865,-134.74); sg=crosses(g,58.40,-134.945,-134.84)
            if not(fa or sg): continue
            ch="Favorite+Saginaw" if fa and sg else "Favorite" if fa else "Saginaw"; d="northbound" if (fa or sg)>0 else "southbound"
        else:
            inside=(g.LON>-130.83)&g.LAT.between(55.50,55.66)
            if inside.sum()<3: continue
            ch="Rudyerd Bay"; e=g.LON.values; i=np.nonzero(inside.values)[0]
            d=("in" if i[0]>0 else "starts inside")+"/"+("out" if i[-1]<len(g)-1 else "ends inside")
        k+=1; tid=f"{n[0].upper()}{k:04d}"
        inb=(g.x.between(bx[0],bx[1])&g.y.between(bx[2],bx[3])).values
        dt=g.t.diff().dt.total_seconds().values[1:]; touch=inb[1:]|inb[:-1]
        dist=np.hypot(np.diff(g.x),np.diff(g.y)); v=dist/np.maximum(dt,1)*1.94384
        sp=g[inb]; fi=locate(F,sp[["x","y"]].values) if len(sp) else np.array([],int)
        hit=fi[fi>=0]
        # also sample the straight chords between reports no more than 3 min apart, every 10 m (1-min reports can jump over a shoal)
        q=[]
        for j in np.nonzero(touch&(dt<=180))[0]:
            m=max(int(dist[j]//10),1); p0=g[["x","y"]].values[j]; p1=g[["x","y"]].values[j+1]; q.append(p0+(p1-p0)*np.linspace(0,1,m+1)[:,None])
        q=np.concatenate(q) if q else np.zeros((0,2)); q=q[(q[:,0]>=bx[0])&(q[:,0]<=bx[1])&(q[:,1]>=bx[2])&(q[:,1]<=bx[3])]
        lf=locate(F,q) if len(q) else np.array([],int); lh=lf[lf>=0]
        I=info.loc[g.MMSI.iat[0]]; dr=g.Draft[g.Draft>0].median()
        through = bool(inb.any() and not inb[0] and not inb[-1])
        nsp = bool(n=="favorite" and through and sp.y.min()<bx[2]+2500 and sp.y.max()>bx[3]-1500)
        ves.append(dict(track_id=tid,MMSI=g.MMSI.iat[0],name=I["name"],vessel_type=kind(I.vt),type_code=I.vt,length=I.L,width=I.W,draught=dr,
          date=g.t.iat[0].date(),direction=d,channel=ch,n_points=len(g),n_points_in_box=int(inb.sum()),
          max_gap_in_box_s=float(dt[touch].max()) if touch.any() else np.nan,max_implied_kn=float(v.max()),
          enters_and_leaves_box=through,crosses_box_south_north=nsp,reaches_north_of_58_55=bool(g.LAT.max()>58.55),
          pct_refused=100*(S[hit]==0).mean() if len(hit) else np.nan,pct_caution=100*(S[hit]==1).mean() if len(hit) else np.nan,
          n_no_face=int((fi<0).sum()),min_eff_depth_m=E[hit].min() if len(hit) else np.nan,
          line_pct_refused=100*(S[lh]==0).mean() if len(lh) else np.nan,line_pct_caution=100*(S[lh]==1).mean() if len(lh) else np.nan,line_min_eff_depth_m=E[lh].min() if len(lh) else np.nan))
        tr.append(g.assign(track_id=tid))
    V=pd.DataFrame(ves); R=pd.concat(tr)
    pd.DataFrame(dict(track_id=R.track_id,date=R.t.dt.strftime("%Y-%m-%d"),time_utc=R.t.dt.strftime("%H:%M:%S"),lon=R.LON,lat=R.LAT,x=R.x.round(1),y=R.y.round(1),sog=R.SOG,cog=R.COG)).to_csv(f"{n}_tracks.csv",index=False)
    V.to_csv(f"{n}_vessels.csv",index=False,float_format="%.2f")
    print(n,"passages",len(V),"vessels",V.MMSI.nunique())

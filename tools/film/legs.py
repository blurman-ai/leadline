import json,sys,csv,numpy as np
from PIL import Image,ImageDraw
from scipy.ndimage import distance_transform_edt as edt
from scipy.sparse.csgraph import connected_components
n=sys.argv[1]; import os; CA=float(os.environ.get("CA",0)) # extra price of a Caution face
H=10.; PEN=float(sys.argv[2]) # metres of extra way that one turn is worth
D=json.load(open(n+'.route/route_summary.json')); W=np.array(D['modes']['advisory']['waypoints'])
lo=W[:,:2].min(0)-2500; hi=W[:,:2].max(0)+2500; w,h=((hi-lo)/H).astype(int)
im=Image.new('L',(w,h),0); dr=ImageDraw.Draw(im); no=[]; ic=Image.new('F',(w,h),0); dc=ImageDraw.Draw(ic); iz=Image.new('F',(w,h),0); dz=ImageDraw.Draw(iz); K=D['params']['caution_penalty']
for r in csv.DictReader(open(n+'.route/faces_advisory.csv')):
    p=[((float(r[f'x{i}'])-lo[0])/H,(float(r[f'y{i}'])-lo[1])/H) for i in range(3)]
    if max(q[0] for q in p)<0 or min(q[0] for q in p)>w or max(q[1] for q in p)<0 or min(q[1] for q in p)>h: continue
    s=int(r['status']); dc.polygon(p,fill=float(r['confidence'] or 0)); dz.polygon(p,fill=float(r['effective_depth_m'] or 0)); (no.append(p) if s==0 else dr.polygon(p,fill=s,outline=s))
for p in no: dr.polygon(p,fill=0,outline=0)   # refused drawn last: pessimistic
A=np.array(im); Q=np.array(ic); Z=np.array(iz); print("caution penalty",K); C=edt(A>0)*H
def at(G,P): i=np.clip(((P-lo)/H).astype(int),0,[w-1,h-1]); return G[i[...,1],i[...,0]]
print(n,'grid',w,h,'program: pts',len(W),'length km',np.hypot(*np.diff(W[:,:2],axis=0).T).sum()/1e3,'least margin m',at(C,W[:,:2]).min(),'ends',at(C,W[[0,-1],:2]))
from scipy.ndimage import label
def ok(m):
    L,_=label(C>=m); a,b=at(L,W[[0,-1],:2]); return a>0 and a==b
ms=[m for m in range(20,800,20) if ok(m)]; print('widest margin with a connection m',ms[-1] if ms else None)
def solve(M):
    g=float(os.environ.get("G",120)); X,Y=np.meshgrid(np.arange(lo[0]+g,hi[0],g),np.arange(lo[1]+g,hi[1],g)); P=np.c_[X.ravel(),Y.ravel()]
    L,_=label(C>=M); P=P[at(L,P)==at(L,W[:1,:2])[0]]; P=np.r_[W[:1,:2],W[-1:,:2],P]; N=len(P)
    d=np.full(N,np.inf); d[0]=0; pr=np.full(N,-1); done=np.zeros(N,bool)
    while True:
        i=np.where(done,np.inf,d).argmin()
        if done[i] or not np.isfinite(d[i]): return None
        done[i]=True
        if i==1: break
        l=np.hypot(*(P-P[i]).T); c=d[i]+l+PEN; J=np.flatnonzero(~done&(c<d)); l0=l
        for q in (9,65,513,int(l.max()/H)+2):   # coarse samples reject most lines first
            if len(J)==0: break
            t=np.linspace(0,1,q)[None,:,None]; keep=[]
            for k in range(0,len(J),400): B=J[k:k+400]; keep.append((at(C,P[i]+(P[B]-P[i])[:,None]*t)>=M).all(1))
            J=J[np.concatenate(keep)]
        if len(J)==0: continue
        t=np.linspace(0,1,257)[None,:,None]; f=np.concatenate([(lambda q:(1-at(Q,q)+CA*(at(A,q)==1)).mean(1))(P[i]+(P[J[k:k+400]]-P[i])[:,None]*t) for k in range(0,len(J),400)])
        c=d[i]+l0[J]*(1+K*f)+PEN; u=c<d[J]; J=J[u]; d[J]=c[u]; pr[J]=i
    o=[1]
    while pr[o[-1]]>=0:o.append(pr[o[-1]])
    return P[o[::-1]]
for M in [float(x) for x in sys.argv[3:]]:
    R=solve(M)
    if R is None: print('margin',M,'none'); continue
    v=np.diff(R,axis=0); l=np.hypot(*v.T); b=np.degrees(np.arctan2(v[:,0],v[:,1]))%360; tr=(np.diff(b)+180)%360-180
    S=np.concatenate([R[i]+np.linspace(0,1,int(l[i]/5)+2)[:,None]*v[i] for i in range(len(v))])
    print('margin',M,'legs',len(l),'km',round(l.sum()/1e3,2),'least margin',at(C,S).min(),'refused',(at(A,S)==0).sum(),'caution %',round(100*(at(A,S)==1).mean(),1),'least depth',round(float(at(Z,S).min()),1),'least conf',round(float(at(Q,S).min()),3),'\n legs m',l.round().astype(int).tolist(),'courses',b.round().astype(int).tolist(),'turns',tr.round().astype(int).tolist(),'\n pts',R.round().astype(int).tolist(),flush=True); np.save(f'{n}.legs{CA:g}_{M:g}.npy',R)

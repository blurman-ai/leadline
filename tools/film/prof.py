# The program's surface and the chart as arrays: the TIN of a .glb, depth along a line, charted lines it crosses, soundings beside it.
import json,struct,numpy as np
def load(f):
    b=open(f,"rb").read(); L=struct.unpack("<I",b[12:16])[0]; j=json.loads(b[20:20+L]); B=b[28+L:]
    def acc(i):
        a=j["accessors"][i]; v=j["bufferViews"][a["bufferView"]]; d={5126:"<f4",5125:"<u4",5121:"u1",5123:"<u2"}[a["componentType"]]; k={"SCALAR":1,"VEC3":3}[a["type"]]
        r=np.frombuffer(B,d,a["count"]*k,v.get("byteOffset",0)+a.get("byteOffset",0)); return r.reshape(-1,k) if k>1 else r
    p=j["meshes"][0]["primitives"][0]; P=acc(p["attributes"]["POSITION"]); V=np.c_[P[:,0],-P[:,2],P[:,1]].astype(float); F=acc(p["indices"]).reshape(-1,3).astype(int) if "indices" in p else np.arange(len(V)).reshape(-1,3)
    u,inv=np.unique(np.round(V*[100,100,1000]).astype(np.int64),axis=0,return_inverse=True); return u/[100.,100.,1000.],inv.ravel()[F],j
def chart(f):
    L=open(f).readlines(); sx,sy=[float(v) for v in L[1].split()[1:3]]; S=[];C=[];W=[];c=None
    for l in L[2:]:
        if l[0].isalpha(): c=l.split(); continue
        v=[float(a) for a in l.split()]
        if c[0]=="SOUNDING": S.append([v[0]/sx,v[1]/sy,v[2]])
        elif c[0]=="CONTOUR": C.append([v[0]/sx,v[1]/sy,v[2]/sx,v[3]/sy,float(c[1])])
    return np.array(S),np.array(C)
def line(p,q,g=2.): n=int(np.hypot(q[0]-p[0],q[1]-p[1])/g)+1; t=np.linspace(0,1,n); return np.c_[p[0]+(q[0]-p[0])*t,p[1]+(q[1]-p[1])*t],t*np.hypot(q[0]-p[0],q[1]-p[1])
def along(M,P):
    V,F=M[0],M[1]; q=V[F]; lo,hi=q[...,:2].min(1),q[...,:2].max(1); k=((hi>=P.min(0))&(lo<=P.max(0))).all(1); q,lo,hi=q[k],lo[k],hi[k]; o=[]
    for x,y in P:
        c=q[(lo[:,0]<=x)&(hi[:,0]>=x)&(lo[:,1]<=y)&(hi[:,1]>=y)]; A,B,C=c[:,0],c[:,1],c[:,2]; d=(B[:,1]-C[:,1])*(A[:,0]-C[:,0])+(C[:,0]-B[:,0])*(A[:,1]-C[:,1]); ok=np.abs(d)>1e-9; c,A,B,C,d=c[ok],A[ok],B[ok],C[ok],d[ok]
        u=((B[:,1]-C[:,1])*(x-C[:,0])+(C[:,0]-B[:,0])*(y-C[:,1]))/d; v=((C[:,1]-A[:,1])*(x-C[:,0])+(A[:,0]-C[:,0])*(y-C[:,1]))/d; w=1-u-v; m=np.flatnonzero((u>-1e-6)&(v>-1e-6)&(w>-1e-6)); o.append(-(u*A[:,2]+v*B[:,2]+w*C[:,2])[m[0]] if len(m) else np.nan)
    return np.array(o)
def crossings(C,p,q):
    p,q=np.array(p,float),np.array(q,float); r=q-p; a=C[:,:2]; s=C[:,2:4]-a; d=r[0]*s[:,1]-r[1]*s[:,0]; ok=np.abs(d)>1e-9; a,s,d,l=a[ok],s[ok],d[ok],C[ok,4]; w=a-p; t=(w[:,0]*s[:,1]-w[:,1]*s[:,0])/d; u=(w[:,0]*r[1]-w[:,1]*r[0])/d; k=(t>=0)&(t<=1)&(u>=0)&(u<=1); return sorted(set(zip(np.round(t[k]*np.hypot(*r),1),l[k])))
def beside(S,p,q,r):
    p,q=np.array(p,float),np.array(q,float); L=np.hypot(*(q-p)); e=(q-p)/L; w=S[:,:2]-p; t=w@e; n=np.abs(w[:,0]*e[1]-w[:,1]*e[0]); k=(t>=0)&(t<=L)&(n<r); return sorted(zip(np.round(t[k],1),S[k,2],np.round(n[k])))

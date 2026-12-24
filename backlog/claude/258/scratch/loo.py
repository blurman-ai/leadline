import numpy as np,sys,subprocess,os,random
from concurrent.futures import ThreadPoolExecutor as TP
D=os.path.expanduser("~/projects/leadline/data/enc/crossband/");O="scratch/255/out/"
def dl(P,L):
    a,b=L[:-1],L[1:];v=b-a;t=np.clip(((P-a)*v).sum(1)/np.maximum((v**2).sum(1),1e-9),0,1);d=np.hypot(*(a+t[:,None]*v-P).T);i=d.argmin();return d[i],i,t[i]
def ins(R,p):
    a=R;b=np.roll(R,-1,0);c=(a[:,1]>p[1])!=(b[:,1]>p[1]);return (p[0]<(b[c,0]-a[c,0])*(p[1]-a[c,1])/(b[c,1]-a[c,1])+a[c,0]).sum()%2
allr=[]
for n in sys.argv[1:]:
    txt=open(D+n+".chart").read().split("\n");sx,sy=map(float,txt[1].split()[1:3])
    k=next(i for i,l in enumerate(txt) if l.startswith("SOUNDING"));N=int(txt[k].split()[1])
    P={};Ls={}
    for l in open(O+n+".pairs"):
        w=l.split()
        if w[0]=="PAIR":P[int(w[1])]=dict(lev=float(w[2]),far=int(w[13]),R=[])
        if w[0]=="RINGPT":P[int(w[1])]["R"].append((float(w[2])/sx,float(w[3])/sy))
    for l in open(f"/tmp/rev258/{n}.txt"):
        w=l.split()
        if w[0]=="LINE":Ls.setdefault(int(w[1]),[]).append((float(w[2])/sx,float(w[3])/sy))
    snd=[tuple(map(float,l.split()[:3])) for l in txt[k+1:k+1+N]]
    jobs=[]
    for c,L in Ls.items():
        L=np.array(L);p=P[c];R=np.array(p["R"])
        if len(L)<3:continue
        cum=np.r_[0,np.cumsum(np.hypot(*np.diff(L,axis=0).T))];q=[]
        for i,(x,y,z) in enumerate(snd):
            X=np.array([x/sx,y/sy])
            if z>p["lev"] and (X>=R.min(0)).all() and (X<=R.max(0)).all() and ins(R,X):
                d,j,t=dl(X,L);a=dl(X,R[:p["far"]])[0];b=dl(X,R[p["far"]:])[0];q.append((cum[j]+t*(cum[j+1]-cum[j]),z-p["lev"],abs(a-b)/(a+b),i,p["lev"]))
        q.sort()
        for m in range(1,len(q)-1):
            f=lambda sh:[(q[g][1]/sh(q[g][2]),q[g][0]) for g in(m-1,m+1)]
            def pr(sh):
                (z0,s0),(z1,s1)=f(sh);t=(q[m][0]-s0)/max(s1-s0,1e-9);return (z0+t*(z1-z0))*sh(q[m][2])
            jobs.append((c,q[m][3],q[m][1],q[m][2],q[m][4],pr(lambda u:1.),pr(lambda u:max(1-u*u,.15)),pr(lambda u:max(1-u**4,.15))))
    random.seed(3);jobs=random.sample(jobs,min(40,len(jobs)))
    def run(j):
        i=j[1];t=txt[:k]+[f"SOUNDING {N-1}"]+txt[k+1:k+1+i]+txt[k+2+i:];f=f"/tmp/rev258/loo_{n}_{i}.chart";open(f,"w").write("\n".join(t))
        r=subprocess.run(["/tmp/rev258/prod",f,O+n+".pairs","/dev/null",str(int(snd[i][0])),str(int(snd[i][1]))],capture_output=True,text=True).stdout;os.remove(f)
        a=[l for l in r.split("\n") if l.startswith("AT")];return [float(v)-j[4] for v in a[0].split()[1:]] if a else None
    with TP(6) as e:res=list(e.map(run,jobs))
    rows=[(n,j[2],j[3],r[1],r[2],*j[5:]) for j,r in zip(jobs,res) if r];allr+=rows;print(n,"hidden",len(rows),flush=True)
A=np.array([r[1:] for r in allr]);nm=["product now","product + line","along, flat section","along, parabola 1-u^2","along, 1-u^4"]
for tag,s in(("ALL",A[:,1]<9),("middle u<=.4",A[:,1]<=.4),("side u>.5",A[:,1]>.5)):
    B=A[s];print(tag,len(B),"mean depth below wall %.2f"%B[:,0].mean())
    for i,x in enumerate(nm):e=B[:,2+i]-B[:,0];print("  %-24s mean abs %.2f  bias %+.2f  worst too deep %+.1f"%(x,abs(e).mean(),e.mean(),e.max()))

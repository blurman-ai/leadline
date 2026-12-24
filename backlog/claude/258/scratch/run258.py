import subprocess as sp,sys,os,re,numpy as np
from concurrent.futures import ThreadPoolExecutor as TP
C=os.path.expanduser("~/projects/leadline/data/enc/crossband/");B="build/release/channel_bed_lab"
ns=sys.argv[2:];K=8;FO=int(sys.argv[1])
def go(a):
    n,f=a;r=sp.run([B,"--chart",C+n+".chart"]+([] if f<0 else ["--hide",str(K),"--fold",str(f)]),capture_output=True,text=True)
    return n,f,r.returncode,r.stdout
with TP(int(os.environ.get("W","6"))) as e:R=list(e.map(go,[(n,f) for n in ns for f in range(-1,FO)]))
for n in ns:
    s=[l.split() for m,f,c,o in R if m==n and f<0 for l in o.split("\n") if l.startswith("SHOTS")]
    H=np.array([l.split()[1:] for m,f,c,o in R if m==n and f>=0 for l in o.split("\n") if l.startswith("HIDDEN")],float)
    bad=[(f,c) for m,f,c,o in R if m==n and c]
    t=f"{n:9s} ch {s[0][4] if s else '?':>3} walls {s[0][6]:>5}->{s[1][6]:<4} flat {s[0][8]:>5}->{s[1][8]:<5}" if len(s)==2 else n+" SHOTS FAILED"
    if len(H):
        E=H[:,3:]-H[:,2:3];d=abs(E[:,1])-abs(E[:,0]);t+=f" | n {len(H):3d} err {abs(E[:,0]).mean():.2f}->{abs(E[:,1]).mean():.2f} ({d.mean():+.2f}±{d.std()/len(d)**.5:.2f}) deepest miss {E[:,0].max():+.1f}->{E[:,1].max():+.1f}"
    print(t,bad or "",flush=True)

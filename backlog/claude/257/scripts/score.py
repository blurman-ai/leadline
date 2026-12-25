import sys,glob,os,numpy as np
from collections import defaultdict
R=defaultdict(list)
for p in glob.glob(sys.argv[1]+'/*.txt'):
    c=os.path.basename(p).split('.')[0]
    for l in open(p):
        if l.startswith('HIDDEN'):
            v=list(map(float,l.split()[1:]));R[c].append((abs(v[2]-v[3]),v[8],v[4],v[2],v[0],v[1],v[3],v[6],v[7]))
def band(c):return 2 if c>=2/3 else 1 if c>=1/3 else 0
def row(n,a):
    a=np.array(a);o=[]
    for b in (2,1,0):
        e=a[[band(x)==b for x in a[:,1]],0]
        o.append(f"{len(e):6d} {np.median(e):5.2f} {np.percentile(e,90):5.2f} {np.mean(e<=1+.02*abs(a[[band(x)==b for x in a[:,1]],3])):4.0%}" if len(e) else "     0     -     -    -")
    print(f"{n:9s}",' | '.join(o))
print("chart      green n med p90 within-ruler | amber | red")
al=[]
for c in sorted(R):row(c,R[c]);al+=R[c]
row('ALL',al)
bad=0;n=0
for c,a in R.items():
    m=[np.median([x[0] for x in a if band(x[1])==b]) if sum(band(x[1])==b for x in a)>=20 else None for b in(2,1,0)]
    m=[x for x in m if x is not None]
    if len(m)>1:n+=1;bad+=any(m[i]>m[i+1] for i in range(len(m)-1))
print('charts with >=20 in two bands',n,'order broken',bad)
g=sorted([x+(c,) for c,a in R.items() for x in a if x[1]>=2/3],reverse=True)[:8]
for x in g:print('worst green',x[9],f"err {x[0]:.2f} C {x[1]:.2f} ground {int(x[2])} depth {x[3]:.1f} built {x[6]:.1f} at {x[4]:.1f} {x[5]:.1f} sounding {x[7]:.0f} isobath {x[8]:.0f}")

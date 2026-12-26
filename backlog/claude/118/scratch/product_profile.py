"""prof.py CHART DIR: climbs of the lines on the product surface, against the chart triangulation"""
import sys,os; sys.path.insert(0,os.path.expanduser("~/projects/leadline/.worktrees/claude-118/tools"))
import numpy as np, check_thalwegs as C
from chartio import parse_chart; from plot_thalwegs import read_lines
c,d=sys.argv[1:3]; ch=parse_chart(os.path.expanduser(f"~/projects/leadline/data/enc/crossband/{c}.chart")); L=read_lines(f"{d}/{c}.txt")
def climbs(tin):
    K=C.Checker(ch,L,tin); segs=[(*s,z) for z,ss in ch['contours'] for s in ss]; K.iso,K.iso_z=C.Edges([s[:4] for s in segs]),[s[4] for s in segs]
    for k in K.order():
        if L[k]['rank']>0 and len(K.pts[k])>1:
            K.isobaths_on(k); K.check_up(k,{})
    return K.found
a,b=climbs(f"tin/{c}.tin"),climbs(f"srf/{c}.tin"); n=sum(l['rank']>0 for l in L)
w=lambda f:max([x[5] for x in f] or [0]); q=lambda f:sum(x[5]>1 for x in f)
al={x[1] for x in a}; bl={x[1] for x in b}
print(f"{c} {d} lines {n} chart: climbs {len(a)} lines {len(al)} >1m {q(a)} worst {w(a):.1f} | product: climbs {len(b)} lines {len(bl)} >1m {q(b)} worst {w(b):.1f} | dam lines open {len(al-bl)} of {len(al)}, new {len(bl-al)}",flush=True)
for x in sorted(b,key=lambda x:-x[5])[:4]: print("   ",c,"worst",*x[:6],"new" if x[1] not in al else "")

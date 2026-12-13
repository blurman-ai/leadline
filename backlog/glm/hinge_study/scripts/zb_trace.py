import csv, sys
from collections import Counter
pre = sys.argv[1]
F=[r for r in csv.DictReader(open(f"{pre}.faces0.tsv"),delimiter="\t") if 34800<=float(r["wx"])<36000 and 41000<=float(r["wy"])<42000 and 50<float(r["depth"])<100 and r["coarse"]=="candidate_path"]
A=list(csv.DictReader(open(f"{pre}.audit.tsv"),delimiter="\t"))
B=[r for r in A if 34800<=float(r["wx"])<36000 and 41000<=float(r["wy"])<42000]
for f in F:
    fx,fy=float(f["wx"]),float(f["wy"])
    ev=[(r["step"],r["event"],r["reason"],round(float(r["z"]),1),round(float(r["benefit"])),round(float(r["priority"]),2),round(float(r["target"]))) for r in B if abs(float(r["wx"])-fx)<3 and abs(float(r["wy"])-fy)<3]
    print(f"face {fx:.0f},{fy:.0f} d={float(f['depth']):.1f} z={float(f['zmin']):.0f}-{float(f['zmax']):.0f} edge={float(f['meanEdge']):.0f} ratio={float(f['ratio']):.2f}:", ev)
ins=[r for r in A if r["event"]=="inserted"]
pr=sorted(float(r["priority"]) for r in ins if float(r["benefit"])==0)
print("inserted", len(ins), "benefit>0:", sum(float(r["benefit"])>0 for r in ins), "zero-benefit inserted:",len(pr),"priority min/med:", pr[0] if pr else None, pr[len(pr)//2] if pr else None)
print("B-window rejects:", Counter(r["reason"] for r in B if r["event"]=="rejected").most_common())

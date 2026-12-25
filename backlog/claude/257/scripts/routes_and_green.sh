c=$1; n=$(basename $c .chart); W=$(mktemp -d /tmp/r9.XXXX); trap 'rm -r "$W"' EXIT
read x0 y0 x1 y1 <<< "$(awk '$1=="META"{print $4,$5,$4+10,$5+10;exit}' $c)"
A="--from ${x0:-0} ${y0:-0} --to ${x1:-10} ${y1:-10} --draft 0 --ukc 0"
timeout 300 /tmp/268m/build/release/leadline route $c $W/m $A >/dev/null 2>&1
timeout 300 /tmp/257w/build/release/leadline route $c $W/b $A >/dev/null 2>&1
timeout 300 /tmp/257w/build/release/confidence_probe --chart $c > $W/f 2>/dev/null
python3 - $n $W <<'P'
import sys,csv,os
n,W=sys.argv[1:]
try:
    a=list(csv.reader(open(W+'/m/faces_advisory.csv')));b=list(csv.reader(open(W+'/b/faces_advisory.csv')))
except OSError: print(n,'UNREADABLE');sys.exit()
h=a[0];
if not hasattr(sys,'x'): pass
i={k:j for j,k in enumerate(h)};st=[k for k in i if 'status' in k][0];cf=[k for k in i if 'conf' in k][0]
keep=[j for k,j in i.items() if k not in(st,cf)]
geo=len(a)!=len(b) or any(any(x[j]!=y[j] for j in keep) for x,y in zip(a,b))
T={}
hi=0
for x,y in zip(a[1:],b[1:]):
    T[x[i[st]]+'>'+y[i[st]]]=T.get(x[i[st]]+'>'+y[i[st]],0)+1
    hi+=float(y[i[cf]])>float(x[i[cf]])+1e-9
g=bad=N=0;far=(0,)
for l in open(W+'/f'):
    v=l.split()
    if v[0]!='FACE' or v[1]=='x0':continue
    v=list(map(float,v[1:]));N+=1
    if v[13]<2/3:continue
    g+=1;d=min(x for x in(v[11],v[12]) if x>=0);bad+=v[9]==0 and not 0<=v[11]<=20
    far=max(far,(round(d),round((v[0]+v[2]+v[4])/3),round((v[1]+v[3]+v[5])/3),'z%.1f/%.1f/%.1f'%tuple(v[6:9]),'C%.2f'%v[13],'ground%d'%v[9],'w%d'%v[10]))
print(n,'geom','DIFF' if geo else 'same',T,'conf_raised',hi,'| water',N,'green',g,'assumed_green_beyond_20m',bad,'farthest',*far)
P

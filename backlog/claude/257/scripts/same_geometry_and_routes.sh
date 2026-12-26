# args: CHART. MASTER and NEW are the directories of the two release builds. Geometry, depths and routes have to be the same bytes.
c=$1; n=$(basename $c .chart); W=$(mktemp -d /tmp/c257.XXXX); trap 'rm -r "$W"' EXIT
read x0 y0 x1 y1 <<< "$(awk '$1=="META"{print $4,$5,$4+10,$5+10;exit}' $c)"
for b in MASTER NEW; do
  timeout 2400 ${!b}/leadline densify $c $W/$b.iso >/dev/null 2>&1; timeout 2400 ${!b}/leadline export $c $W/$b --format glb >$W/$b.log 2>&1
  timeout 2400 ${!b}/leadline route $c $W/r$b --from ${x0:-0} ${y0:-0} --to ${x1:-10} ${y1:-10} --draft 0 --ukc 0 >/dev/null 2>&1
done
python3 - $n $W <<'P'
import sys,os,json,struct,glob,hashlib
n,W=sys.argv[1:]
def iso(p):
    return [' '.join(l.split()[:4]) if len(l.split())>=6 and l[0]!='M' else l for l in open(p) if not l.startswith('META')] if os.path.exists(p) else None
def glb(b):
    f=glob.glob(f'{W}/{b}*.glb')
    if not f:return None
    d=open(f[0],'rb').read();k=struct.unpack_from('<I',d,12)[0];j=json.loads(d[20:20+k]);o=28+k;p=j['meshes'][0]['primitives'][0]
    def view(i):
        v=j['bufferViews'][j['accessors'][i]['bufferView']];s=o+v.get('byteOffset',0);return hashlib.md5(d[s:s+v['byteLength']]).hexdigest()
    return [view(p['attributes']['POSITION']),view(p['attributes']['_DEPTH']),view(p['indices'])]
def route(b):
    r={}
    for f in sorted(glob.glob(f'{W}/r{b}/*')):
        t=open(f,'rb').read();r[os.path.basename(f)]=hashlib.md5(t).hexdigest()
    return r
def same(a,b):return 'NONE' if not a and not b else 'same' if a==b else 'DIFF'
a,b=route('MASTER'),route('NEW');d=[k for k in a if a.get(k)!=b.get(k)]
print(n,'iso',same(iso(W+'/MASTER.iso'),iso(W+'/NEW.iso')),'glb',same(glb('MASTER'),glb('NEW')),'route',same(a,b),d,flush=True)
P

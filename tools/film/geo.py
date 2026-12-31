# TIN from the program -> display arrays. The TIN is used as is; the raster below only shapes the LAND model under water.
import sys,json,struct,re,csv,numpy as np,rasterio
from PIL import Image,ImageDraw
from scipy.ndimage import gaussian_filter
from style import PLACE,FT
from prof import chart
n,x0,x1,y0,y1=sys.argv[1],*map(float,sys.argv[2:6])
b=open(n+'.surface.glb','rb').read(); L=struct.unpack('<I',b[12:16])[0]; j=json.loads(b[20:20+L]); B=b[28+L:]
def acc(i):
    a=j['accessors'][i]; v=j['bufferViews'][a['bufferView']]; d={5126:'<f4',5125:'<u4',5121:'u1',5123:'<u2'}[a['componentType']]; k={'SCALAR':1,'VEC3':3}[a['type']]
    st=v.get('byteStride'); o=v.get('byteOffset',0)+a.get('byteOffset',0); sz=np.dtype(d).itemsize*k
    if st and st!=sz: r=np.lib.stride_tricks.as_strided(np.frombuffer(B,'u1',offset=o)[:],(a['count'],sz),(st,1)).copy().view(d)
    else: r=np.frombuffer(B,d,a['count']*k,o)
    return r.reshape(-1,k) if k>1 else r.ravel()
p=j['meshes'][0]['primitives'][0]; A=p['attributes']
P=acc(A['POSITION']); V=np.c_[P[:,0],-P[:,2],P[:,1]].astype(float); ev=acc(A['_EVIDENCE']); cf=acc(A['_CONFIDENCE'])
F=acc(p['indices']).reshape(-1,3).astype(int) if 'indices' in p else np.arange(len(V)).reshape(-1,3)
u,inv=np.unique(np.round(V*[100,100,1000]).astype(np.int64),axis=0,return_inverse=True); inv=inv.ravel()
m_=j['meshes'][0]; ex={**m_.get('extras',{}),**p.get('extras',{}),**j.get('extras',{})}; fe=acc(ex['faceEvidence']) if 'faceEvidence' in ex else None; print('extras',list(ex)[:12]); first=np.zeros(len(u),int); first[inv]=np.arange(len(V)); V=V[first]; ev=ev[first]; cf=cf[first]; F=inv[F]
land=np.all(V[F,2]>=-0.001,axis=1); print(n,len(V),len(F),'land/flat faces',land.sum(),'evidence',np.unique(ev,return_counts=True))
m=700; q=V[F]; keep=~land&(q[...,0].max(1)>x0-m)&(q[...,0].min(1)<x1+m)&(q[...,1].max(1)>y0-m)&(q[...,1].min(1)<y1+m); F=F[keep]; fe=fe[keep] if fe is not None else np.zeros(len(F))
use=np.unique(F); re_=np.full(len(V),-1); re_[use]=np.arange(len(use)); V=V[use]; cf=cf[use]; F=re_[F]; print('kept',V.shape,F.shape,'z',V[:,2].min(),V[:,2].max())
h=open(n+'.chart').readline(); lon0,lat0,mx,my=[float(re.search(k+r'=(\S+)',h)[1]) for k in('lon0','lat0','mx','my')]; lon0/=1e7; lat0/=1e7
g=5. if n.startswith('cooper') else 8. if n.startswith('lituya') or n.startswith('lmoee') else 16.; xs=np.arange(x0-m,x1+m+g,g); ys=np.arange(y0-m,y1+m+g,g); Z=np.full((len(ys),len(xs)),np.nan); X,Y=np.meshgrid(xs,ys)
import glob
from scipy.ndimage import map_coordinates
for f in glob.glob(f"dl/{ {'lituyap8':'lituya','lituyaall':'lituya'}.get(n,n)}_t*.tif"):
    r=rasterio.open(f); a=r.read(1).astype(float); a[a<-1000]=0; c,rw=~r.transform*(lon0+X/mx,lat0+Y/my); ok=(c>=0)&(c<=r.width)&(rw>=0)&(rw<=r.height)
    Z[ok]=map_coordinates(a,[rw[ok]-.5,c[ok]-.5],order=1,mode='nearest')
print('dem nan',np.isnan(Z).sum(),np.nanmin(Z),np.nanmax(Z)); Z=np.nan_to_num(Z)
im=Image.new('F',(len(xs),len(ys)),1e6); d=ImageDraw.Draw(im); t=(V[F][...,:2]-[xs[0],ys[0]])/g; zz=V[F][...,2].mean(1)
for a,z in zip(t,zz): d.polygon([tuple(s) for s in a],fill=float(z))
S=np.array(im); w=S<1e5; from scipy.ndimage import minimum_filter; Sm=minimum_filter(np.where(w,S,0),7); Z=np.where(w,Sm-(1.5 if n.startswith('lmoee') else 3 if n.startswith('cooper') else 12)-0.25*np.abs(Sm),np.maximum(Z,1.5))
# isobaths cut from the TIN
def iso(l):
    z=V[F,2]+l+1e-6; o=[]
    for i in range(3):
        a_,b_,c_=i,(i+1)%3,(i+2)%3; s=((z[:,a_]>0)!=(z[:,b_]>0))&((z[:,a_]>0)!=(z[:,c_]>0)); A_,B_,C_=(V[F[s,k]] for k in(a_,b_,c_)); za,zb,zc=(z[s,k][:,None] for k in(a_,b_,c_))
        o.append(np.stack([A_+(B_-A_)*za/(za-zb),A_+(C_-A_)*za/(za-zc)],1))
    return np.concatenate(o)
iso_={f'ft{l}':iso(l*FT) for l in PLACE[n]['ft']}; iso_.update({f'iso{l:g}':iso(l) for l in PLACE[n]['charted']+[1]})
# the chart itself: every sounding and every charted isobath in the box
S_,C_=chart(n+'.chart'); inb=lambda x,y:(x>x0)&(x<x1)&(y>y0)&(y<y1); S_=S_[inb(S_[:,0],S_[:,1])]; C_=C_[inb(C_[:,0],C_[:,1])&inb(C_[:,2],C_[:,3])]; iso_.update(S=S_,C=C_); print('soundings',len(S_),'charted sides',len(C_))
# confidence for display: the same numbers, evened out over neighbouring vertices, so that the classes run into one another
from scipy.sparse import coo_matrix
e=np.r_[F[:,[0,1]],F[:,[1,2]],F[:,[2,0]]]; A_=coo_matrix((np.ones(len(e)),(e[:,0],e[:,1])),(len(V),len(V))).tocsr(); A_=((A_+A_.T)>0).astype(float); dg=np.asarray(A_.sum(1)).ravel().clip(1); cs=cf.astype(float).copy()
# at the charted points themselves the program's own number is kept
from scipy.spatial import cKDTree
g_=np.concatenate([S_[:,:2]]+[C_[:,:2]*(1-t_)+C_[:,2:4]*t_ for t_ in np.linspace(0,1,9)]) if len(C_) else S_[:,:2]; pin=cKDTree(g_).query(np.asarray(V)[:,:2])[0]<1.5; print('confidence at charted points',np.percentile(cf[pin],[5,50,95]).round(2),'elsewhere',np.percentile(cf[~pin],[5,50,95]).round(2),'pinned',pin.sum())
for _ in range(40): cs=np.where(pin,cf,.5*cs+.5*(A_@cs)/dg)
for _ in range(4): cs=.5*cs+.5*(A_@cs)/dg
iso_['cs']=cs
import os; W=np.zeros((0,2)); has=os.path.isdir(n+'.route')
fr={}
for md in('raw','advisory') if has else():
    T=[];s=[]
    for r in csv.DictReader(open(f'{n}.route/faces_{md}.csv')):
        T.append([[float(r[f'x{i}']),float(r[f'y{i}'])] for i in range(3)]); s.append(int(r['status']))
    fr[md+'_t'],fr[md+'_s']=np.array(T),np.array(s)
np.savez_compressed(n+'.npz',V=V,F=F,cf=cf,fe=fe,X=xs,Y=ys,Z=Z,W=W,box=[x0,x1,y0,y1],**iso_,**fr)

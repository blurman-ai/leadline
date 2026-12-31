# The two surfaces of a four-sounding chart from elastic_export: two flat triangles and the elastic sheet with its curved patches. Nothing is
# fitted here: the sheet's triangles are only cut along the fold and the edge of the square, so that both states share one mesh and the film
# can move from the first to the second.
# python elastic_mesh.py sheet.chart PREFIX OUT.npz
import sys,numpy as np

def tin(path):
    r=[q.split() for q in open(path)]; return np.array([q[1:] for q in r if q[0]=='v'],float),np.array([q[1:] for q in r if q[0]=='f'],int)

def cut(P,F,line):  # split every triangle that the line crosses; heights stay on the triangle's own plane
    P=[tuple(p) for p in P]; side=[float(np.dot(line[:2],p[:2])-line[2]) for p in P]; side=[0. if abs(s)<1e-6 else s for s in side]; new={}; out=[]
    def mid(a,b):
        k=(min(a,b),max(a,b))
        if k not in new: a,b=k; t=side[a]/(side[a]-side[b]); P.append(tuple(np.array(P[a])*(1-t)+np.array(P[b])*t)); side.append(0.); new[k]=len(P)-1
        return new[k]
    for f in F:
        for sign in (1,-1):
            poly=[]
            for a,b in zip(f,np.roll(f,-1)):
                if side[a]*sign>=0: poly.append(int(a))
                if side[a]*side[b]<0: poly.append(mid(int(a),int(b)))
            if any(side[q]*sign>0 for q in poly): out+=[(poly[0],poly[k],poly[k+1]) for k in range(1,len(poly)-1)]
    return np.array(P),np.array(out)

def plane(p): return np.linalg.solve(np.c_[p[:,:2],np.ones(3)],p[:,2])

chart,prefix,out=sys.argv[1:4]
rows=open(chart).read().split('\n'); k=next(i for i,r in enumerate(rows) if r.startswith('SOUNDING')); fix=np.array([[float(q) for q in r.split()] for r in rows[k+1:k+5]])
NP,NF=tin(prefix+'.flat'); assert len(NP)==4 and len(NF)==2,'the plain triangulation of four soundings is two triangles'
fold=NP[sorted(set(NF[0])&set(NF[1]))]; d=fold[1]-fold[0]; line=np.array([-d[1],d[0],0])/np.hypot(*d[:2]); line[2]=line[:2]@fold[0,:2]
P,F=tin(prefix+'.sheet'); lo,hi=fix[:,:2].min(0),fix[:,:2].max(0); P,F=cut(P,F,line)
for e,inside in(((1,0,lo[0]),1),((1,0,hi[0]),-1),((0,1,lo[1]),1),((0,1,hi[1]),-1)):
    P,F=cut(P,F,np.array(e,float)); F=F[((P[F][...,:2]@np.array(e[:2]))-e[2]).mean(1)*inside>0]
use,F=np.unique(F,return_inverse=True); P=P[use]; F=F.reshape(-1,3)
planes=[(plane(NP[t]),np.sign(line[:2]@NP[t,:2].mean(0)-line[2])) for t in NF]; h=[np.c_[P[:,:2],np.ones(len(P))]@q for q,_ in planes]; s=P[:,:2]@line[:2]-line[2]
flat=np.where(s*planes[0][1]>=0,h[0],h[1]); face=np.where((P[F][...,:2]@line[:2]).mean(1)-line[2]>0,*[next(q for q,g in planes if g==w)[:2][:,None] for w in(1,-1)]).T
# slope of the sheet at each vertex: the area-weighted mean of its faces, as a renderer does; the flat state keeps one slope per triangle
g=np.zeros((len(P),2)); w=np.zeros(len(P))
for f in F:
    q=plane(P[f])[:2]; a=abs(np.linalg.det(P[f[1:],:2]-P[f[0],:2]))
    for v in f: g[v]+=a*q; w[v]+=a
for x,y,z in fix: i=np.argmin(np.hypot(P[:,0]-x,P[:,1]-y)); assert P[i,2]==z and abs(flat[i]-z)<1e-9,'a charted depth moved'
np.savez(out,xy=P[:,:2],flat=flat,sheet=P[:,2],F=F,flat_slope=face,sheet_slope=g/w[:,None],fix=fix,fold=fold)
i=np.argmin(np.hypot(*(P[:,:2]-fold[:,:2].mean(0)).T)); print(f'{len(P)} vertices, {len(F)} triangles; middle of the fold {flat[i]:.2f} m flat, {P[i,2]:.2f} m on the sheet; largest change {np.abs(P[:,2]-flat).max():.2f} m')

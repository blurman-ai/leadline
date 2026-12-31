# The program's four-point sheet (23 nodes) drawn on a fine grid: the first state is its two flat triangles, the second a smooth surface through the settled nodes.
import sys,numpy as np; from scipy.interpolate import CloughTocher2DInterpolator as CT,LinearNDInterpolator as LI
d=sys.argv[1]; N=np.loadtxt(d+'/saddle_inverse.vertices'); F=np.loadtxt(d+'/saddle_inverse.faces')[:,:3].astype(int); n=121; g=np.linspace(0,1000,n); X,Y=np.meshgrid(g,g); P=np.c_[X.ravel(),Y.ravel()]
def lin(z):
    o=np.full(len(P),np.nan)
    for t in F:
        a,b,c=N[t,:2]; m=np.linalg.solve(np.c_[b-a,c-a],(P-a).T).T; k=(m.min(1)>=-1e-6)&(m.sum(1)<=1+1e-6); o[k]=z[t[0]]+m[k]@np.array([z[t[1]]-z[t[0]],z[t[2]]-z[t[0]]])
    return o
s=CT(N[:,:2],N[:,3])(P); s=np.where(np.isfinite(s),s,lin(N[:,3])); i=np.arange(n*n).reshape(n,n); np.savez(sys.argv[2],P=P,a=lin(N[:,2]),b=s,F=np.r_[np.stack([i[:-1,:-1],i[:-1,1:],i[1:,1:]],-1).reshape(-1,3),np.stack([i[:-1,:-1],i[1:,1:],i[1:,:-1]],-1).reshape(-1,3)],fix=N[N[:,4]==1][:,:3]); print('sheet',np.ptp(s-lin(N[:,2])))

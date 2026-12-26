# args: DIR of probe outputs with --hide. Error of hidden soundings by evidence class, in metres and in contour intervals.
import sys,glob,os,numpy as np
A=[];N=[]
for p in glob.glob(sys.argv[1]+'/*.txt'):
    for l in open(p):
        v=l.split()
        if v[0]=='HIDDEN':A.append([float(x) for x in v[1:]]);N.append(os.path.basename(p).split('.')[0])
A=np.array(A);N=np.array(N);e=abs(A[:,2]-A[:,3]);c=A[:,15].astype(int);iv=A[:,16];print(len(e),'points',len(set(N)),'charts')
R=e/np.where(iv>0,iv,np.nan)
for q,n in((2,'measured'),(1,'bounded'),(0,'assumed')):
    m=c==q;j=np.where(m)[0];j=j[np.argmax(e[j])];r=R[m]
    print('%-9s n %5d %.1f%% | m: median %.2f p90 %.2f p99 %.2f | intervals: median %.2f p90 %.2f over one %.1f%% | worst %.1f m %s at %.0f %.0f depth %.1f built %.1f'%(n,m.sum(),100*m.mean(),np.median(e[m]),np.percentile(e[m],90),np.percentile(e[m],99),np.nanmedian(r),np.nanpercentile(r,90),100*np.nanmean(r>1),e[j],N[j],*A[j,:4]))
g=np.random.default_rng(1);ch=sorted(set(N));ix={k:np.where(N==k)[0] for k in ch};D=[]
for _ in range(1000):
    i=np.concatenate([ix[ch[k]] for k in g.integers(0,len(ch),len(ch))]);D.append([np.nanmedian(R[i][c[i]==q]) if (c[i]==q).any() else np.nan for q in(2,1,0)])
D=np.array(D);print('share of draws of charts, median in intervals: measured<bounded %.2f, bounded<assumed %.2f'%(np.nanmean(D[:,0]<D[:,1]),np.nanmean(D[:,1]<D[:,2])))

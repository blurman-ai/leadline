import sys,glob,os,numpy as np
A=[];N=[]
for p in glob.glob('/tmp/257p/m287/out/*.txt'):
    for l in open(p):
        v=l.split()
        if v and v[0]=='HIDDEN' and len(v)==20:A.append([float(x) for x in v[1:]]);N.append(os.path.basename(p).split('.')[0])
A=np.array(A);N=np.array(N);e=abs(A[:,2]-A[:,3]);iv=A[:,16];R=e/np.where(iv>0,iv,np.nan);k=A[:,17].astype(int);o=A[:,18].astype(int);cl=A[:,15].astype(int)
print(len(e),'points',len(set(N)),'charts')
ch=sorted(set(N));g=np.random.default_rng(1);dr=[g.integers(0,len(ch),len(ch)) for _ in range(500)];ix={c:np.where(N==c)[0] for c in ch}
def row(n,m):
    r=R[m];r=r[~np.isnan(r)]
    if len(r)<3: print('%-38s n %4d'%(n,m.sum()));return
    b=[np.nanmedian(np.concatenate([R[ix[ch[i]]][m[ix[ch[i]]]] for i in d]+[[np.nan]])) for d in dr]
    print('%-38s n %4d charts %2d | iv med %.3f [%.2f %.2f] p90 %.2f over %.1f%% | m med %.2f p90 %.2f'%(n,m.sum(),len(set(N[m])),np.median(r),*np.nanpercentile(b,[5,95]),np.percentile(r,90),100*np.mean(r>1),np.median(e[m]),np.percentile(e[m],90)))
K={0:'untouched',1:'ramp',2:'cut',3:'held at cap',4:'in extremum, off cap',5:'moved only'}
for q,n in((2,'measured'),(1,'bounded'),(0,'assumed')):
    row('NOW '+n,cl==q)
for q in(2,1,0):
    for j in K: row('ordinary %d %s'%(q,K[j]),(o==q)&(k==j))
for j in K: row('all '+K[j],k==j)
m=(o==1)&(k==5);u=(o==1)&(k==0);a0=cl*0+((o==0)&(k==0))==1
print('per chart, ordinary bounded: chart, moved n med over | untouched n med over')
for c in ch:
    i=N==c
    if (m&i).sum()>=5: print('  %s %3d %.2f %2d | %3d %.2f %2d'%(c,(m&i).sum(),np.nanmedian(R[m&i]),(R[m&i]>1).sum(),(u&i).sum(),np.nanmedian(R[u&i]) if (u&i).any() else -1,(R[u&i]>1).sum()))
D=[]
for d in dr+[g.integers(0,len(ch),len(ch)) for _ in range(500)]:
    i=np.concatenate([ix[ch[q]] for q in d]);f=lambda q:R[i][q[i]&~np.isnan(R[i])]
    M,U,Z=f(m),f(u),f(a0);D.append([np.median(M)-np.median(U),np.median(Z)-np.median(M),np.mean(M>1)-np.mean(U>1),np.mean(Z>1)-np.mean(M>1),np.percentile(M,90)-np.percentile(U,90),np.percentile(Z,90)-np.percentile(M,90)])
D=np.array(D)
for n,j in(('median moved-bounded',0),('median assumed-moved',1),('over moved-bounded',2),('over assumed-moved',3),('p90 moved-bounded',4),('p90 assumed-moved',5)):print('%-22s %.3f [%.3f %.3f] share>0 %.2f'%(n,np.median(D[:,j]),*np.percentile(D[:,j],[5,95]),np.mean(D[:,j]>0)))
print('moved, over one interval:');[print('  ',N[i],'at %.0f %.0f true %.1f built %.1f interval %.1f'%(*A[i,:4],iv[i])) for i in np.where(m&(R>1))[0]]

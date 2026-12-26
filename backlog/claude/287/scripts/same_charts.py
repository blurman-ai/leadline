src=open('/tmp/257p/an.py').read().split("ch=sorted")[0];exec(src)
v=~np.isnan(R);O=R>1
m=v&(o==1)&(k>=4);u=v&(o==1)&(k==0);z=v&(o==0)&(k==0)
def strat(idx):
    a=np.zeros(3);med=np.zeros(3);w=0
    for c in idx:
        i=N==c;n=(m&i).sum()
        if n==0 or (u&i).sum()<5 or (z&i).sum()<5: continue
        w+=n
        for j,s in enumerate((u,m,z)): a[j]+=n*O[s&i].mean();med[j]+=n*np.median(R[s&i])
    return a/w,med/w,w
ch=sorted(set(N));a,md,w=strat(ch);print('same charts, weighted by moved points, n',w,'| over: bounded %.3f moved %.3f assumed %.3f'%tuple(a),'| median: %.3f %.3f %.3f'%tuple(md))
g=np.random.default_rng(2);D=[strat([ch[i] for i in g.integers(0,len(ch),len(ch))])[:2] for _ in range(200)]
D=np.array(D);d=lambda q,i,j:tuple(np.percentile(D[:,q,i]-D[:,q,j],[5,50,95]))
print('over moved-bounded %.3f %.3f %.3f'%d(0,1,0),'assumed-moved %.3f %.3f %.3f'%d(0,2,1));print('median moved-bounded %.3f %.3f %.3f'%d(1,1,0),'assumed-moved %.3f %.3f %.3f'%d(1,2,1))
for n,q in(('now',np.where(k>0,0,o)),('new',np.where(np.isin(k,[1,2,3]),0,o))):
    for c in(2,1,0):
        s=v&(q==c);print(n,c,(q==c).sum(),'med %.2f p90 %.2f over %.1f%% | m med %.2f p90 %.2f'%(np.median(R[s]),np.percentile(R[s],90),100*O[s].mean(),np.median(e[q==c]),np.percentile(e[q==c],90)))

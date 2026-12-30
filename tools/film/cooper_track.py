# One cargo ship through the bend, from the MarineCadastre day 2024-07-16; tested against the faces of the cooper_18ft run.
import csv,numpy as np
R=[r for r in csv.DictReader(open('ais/raw_cooper_2024_07_16.csv')) if r['VesselName']=='MACONDO' and r['Draft'] in('7.6','7.60') and float(r['SOG'])>1]
R.sort(key=lambda r:r['BaseDateTime']); o=csv.writer(open('ais/cooper_tracks.csv','w')); o.writerow('track_id date time_utc lon lat x y sog cog'.split()); P=[]
for r in R:
    x=(float(r['LON'])+79.9400003)*93400.469354430199; y=(float(r['LAT'])-32.925)*111320; P.append((x,y)); o.writerow(['C0001',r['BaseDateTime'][:10],r['BaseDateTime'][11:],r['LON'],r['LAT'],round(x,1),round(y,1),r['SOG'],r['COG']])
P=np.array(P); t=[r['BaseDateTime'][11:] for r in R]; s=lambda q:int(q[:2])*3600+int(q[3:5])*60+int(q[6:]); print(len(P),t[0],t[-1],'gap s',max(np.diff([s(q) for q in t])),'draft',R[0]['Draft'],'L',R[0]['Length'],R[0]['Width'])
L=np.concatenate([a+(b-a)*np.linspace(0,1,max(2,int(np.hypot(*(b-a))/10)))[:,None] for a,b in zip(P,P[1:])]); d=np.hypot(*(L-[2100,5305]).T); print('passes the marker at m',d.min().round())
for md in('raw','advisory'):
    F=list(csv.DictReader(open(f'cooper.route/faces_{md}.csv'))); Q=np.array([[float(r[k]) for k in('x0','y0','x1','y1','x2','y2')] for r in F]).reshape(-1,3,2); m=np.array([[float(r['status']),float(r['effective_depth_m'] or 0),float(r['confidence'] or 0)] for r in F]); lo,hi=Q.min(1),Q.max(1); o=[]
    for p in L[(L[:,1]>3400)&(L[:,1]<7000)]:
        c=np.flatnonzero((lo<=p).all(1)&(hi>=p).all(1)); A,B,C=Q[c,0],Q[c,1],Q[c,2]; e=lambda a,b:(b[:,0]-a[:,0])*(p[1]-a[:,1])-(b[:,1]-a[:,1])*(p[0]-a[:,0]); s_=np.c_[e(A,B),e(B,C),e(C,A)]; k=c[(s_>=0).all(1)|(s_<=0).all(1)]
        if len(k): o.append(m[k].min(0))
    o=np.array(o); print(md,'points',len(o),'refused %',(100*(o[:,0]==0).mean()).round(1),'least depth',o[:,1].min(),'share shallower than 7.6 m %',(100*(o[:,1]<7.6).mean()).round(1))

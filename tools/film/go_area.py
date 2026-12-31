# The go area of one ship: all water with enough depth, in one piece, by the chart and by the rebuilt seabed. No route is laid.
# go_area.py NAME DRAUGHT MARGIN TIDE.json DEPART LOW   (tide: CO-OPS json; heights are read at the hour of departure and at low water)
# chart: whole depth areas (DEPARE, DRGARE) whose shallow limit is enough. seabed: the TIN cut exactly at the depth needed.
# Writes NAME.go.npz for shot.py, NAME.go.json with every number, ais/NAME_tracks.csv.
import csv,json,re,sys,numpy as np,shapely
from shapely.ops import polygonize
from style import PLACE,FT
n,draught,margin,tf,dep_=sys.argv[1],float(sys.argv[2]),float(sys.argv[3]),sys.argv[4],sys.argv[5]
tide=[(q['t'][11:],float(q['v'])) for q in json.load(open(tf))['predictions']]; level=[v for t,v in tide if t>=dep_][0]; low=min(v for _,v in tide); high=max(v for _,v in tide)
parts=lambda g:[q for q in getattr(g,'geoms',[g]) if q.geom_type=='Polygon' and q.area>0]; pt=shapely.Point
h=open(n+'.chart').readline(); lon0,lat0,mx,my=[float(re.search(k+r'=(\S+)',h)[1]) for k in('lon0','lat0','mx','my')]
R=sorted((r for r in csv.DictReader(open('ais/raw_cooper_2024_07_16.csv')) if r['MMSI']=='371293000' and r['BaseDateTime'][11:]>='19:35' and r['Draft']=='7.6'),key=lambda r:r['BaseDateTime'])
with open(f'ais/{n}_tracks.csv','w') as f:
    o=csv.writer(f); o.writerow('track_id date time_utc lon lat x y sog cog'.split()); P=[]
    for r in R: P.append(((float(r['LON'])-lon0/1e7)*mx,(float(r['LAT'])-lat0/1e7)*my)); o.writerow(['C0001',r['BaseDateTime'][:10],r['BaseDateTime'][11:],r['LON'],r['LAT'],round(P[-1][0],1),round(P[-1][1],1),r['SOG'],r['COG']])
track=shapely.LineString(P); beam=float(R[0]['Width']); assert float(R[0]['Draft'])==draught
def areas():
    L=open(n+'.chart').readlines(); sx,sy=map(float,L[1].split()[1:3]); A=[]; g=None
    for l in L[2:]:
        if l[0].isalpha(): c=l.split(); g=[] if c[0] in('DEPARE','DRGARE') else None; g is not None and A.append((float(c[1]),g)); continue
        if g is not None: v=[float(a) for a in l.split()]; g.append(((v[0]/sx,v[1]/sy),(v[2]/sx,v[3]/sy)))
    o=[]
    for z,g in A:  # rings of one area: the largest is the outer one, what lies in it is a hole
        q=sorted(polygonize(shapely.MultiLineString(g).geoms),key=lambda p:-p.area)
        if q: o.append((z,shapely.Polygon(q[0].exterior).difference(shapely.union_all([shapely.Polygon(p.exterior) for p in q[1:]])) if len(q)>1 else q[0]))
    return o
D=np.load(n+'.npz'); V,F=D['V'],D['F']; q=V[F]; z=-q[...,2]
def bed(need):  # the part of every face at least so deep, exact on the TIN
    k=z>=need; m_=k.sum(1); out=[shapely.polygons(q[m_==3][...,:2])]
    for m in(1,2):
        s=m_==m; Q,Z,K=q[s],z[s],k[s]; i=(K if m==1 else ~K).argmax(1); r=np.arange(len(Q)); a,b,c=Q[r,i],Q[r,(i+1)%3],Q[r,(i+2)%3]; za,zb,zc=Z[r,i],Z[r,(i+1)%3],Z[r,(i+2)%3]
        u=a+(b-a)*((need-za)/(zb-za))[:,None]; v=a+(c-a)*((need-za)/(zc-za))[:,None]; out.append(shapely.polygons(np.stack([a,u,v] if m==1 else [u,b,c,v],1)[...,:2]))
    g=shapely.union_all(np.concatenate(out),grid_size=.001); low=shapely.STRtree(shapely.polygons(q[(z<need).any(1)][...,:2])); real=lambda h:not h.is_empty and len(low.query(h,predicate='intersects'))>0
    return shapely.union_all([shapely.Polygon(p.exterior,[r for r in p.interiors if real(shapely.Polygon(r).buffer(-.001))]) for p in parts(g)])  # a hole with no shallow face in it is a slit between rounded faces, not a shoal
A=areas(); chart=lambda need:shapely.union_all([p for z_,p in A if z_>=need],grid_size=.001)
def ends(g,w):  # the pieces a lane of width w can lie in, at the berth and at the sea end of the track
    e=parts(g.buffer(-w/2) if w else g); s=[min(range(len(e)),key=lambda k:e[k].distance(p)) for p in(OFF,SEA)]; return s[0]==s[1],e[s[0]],e[s[1]]
def widest(g):
    if not ends(g,.1)[0]: return 0.
    lo,hi=0.,200.
    while hi-lo>.5: m=(lo+hi)/2; lo,hi=(m,hi) if ends(g,m)[0] else (lo,m)
    return lo
need=draught+margin-level; gc=chart(need); gb=bed(need); gl=bed(draught+margin-low)
SEA=pt(P[-1]); d=np.arange(0,track.length,5.); on=np.array([gc.covers(track.interpolate(v)) for v in d]); OFF=track.interpolate(d[on.argmax()])  # where the ship first has enough charted water off the berth
okc,b0,s0=ends(gc,0); okb,b1,_=ends(gb,0); okl,b2,s2=ends(gl,0)
e_=parts(gc); run=[(v,min((i for i,p in enumerate(e_) if p.area>5000 and p.distance(track.interpolate(v))<1),default=None)) for v in d]; run=[r_ for r_ in run if r_[1] is not None]  # which piece of the chart's go area the ship is in
cuts=[(u,v) for (u,i),(v,j) in zip(run,run[1:]) if i!=j]; pieces=shapely.union_all([e_[i] for i in {i for _,i in run}])
water=max(parts(shapely.union_all([p for z_,p in A if z_>=0],grid_size=.001)),key=lambda p:p.intersection(track).length); everywhere=[p for z_,p in A if z_>=0]
water=shapely.union_all([water]+[p for p in parts(shapely.union_all(everywhere,grid_size=.001)) if p.distance(water)<30],grid_size=.001)  # the river the berth stands on, with the pools behind its drying banks
rest=water.difference(gc); seg=lambda u,v:shapely.LineString([track.interpolate(k) for k in np.arange(u,v+1,5.)])
gap=shapely.union_all([max(parts(rest.intersection(seg(u,v).buffer(330,cap_style='flat'))),key=lambda p:p.intersection(seg(u,v)).length) for u,v in cuts])
c=q.mean(1)[:,:2]; shapely.prepare(b1); shapely.prepare(b2); shapely.prepare(s2); C_=shapely.points(c)
deep=lambda piece:shapely.dwithin(piece,C_,.01) | shapely.intersects(piece,shapely.polygons(q[...,:2]))
def tri(g):
    t=[t_ for p in parts(g) for t_ in shapely.constrained_delaunay_triangles(p).geoms]; return np.array([np.array(t_.exterior.coords)[:3,:2] for t_ in t]) if t else np.zeros((0,3,2))
line=lambda p:np.concatenate([np.r_[np.array(r.coords)[:,:2],[[np.nan,np.nan]]] for r in [p.exterior,*p.interiors]])
np.savez_compressed(n+'.go.npz',water=tri(water),chart_go=tri(pieces),chart_no=tri(rest.difference(gap).union(gc.difference(pieces))),chart_gap=tri(gap),reach=deep(b1),reach_low=deep(b2)|deep(s2),edge=line(b1),need=need)
cx,cy,cd,ca,_=PLACE[n]['cam']['PLAN']; ca=np.radians(ca); fr=shapely.box(-cd*360,-cd*202.5,cd*360,cd*202.5); turn=lambda g:shapely.transform(g,lambda p:np.c_[(p[:,0]-cx)*np.cos(ca)-(p[:,1]-cy)*np.sin(ca),(p[:,0]-cx)*np.sin(ca)+(p[:,1]-cy)*np.cos(ca)]); print('chart go, seabed no-go inside the frame, m2',[(round(p.area),[round(v) for v in p.bounds]) for p in parts(turn(gc.difference(gb)).intersection(fr)) if p.area>3000])
J=dict(ship=dict(length_m=float(R[0]['Length']),beam_m=beam,draught_m=draught,source='AIS 2024-07-16, MarineCadastre'),margin_m=margin,station='NOAA CO-OPS 8664022, prediction, MLLW',departure_utc=R[[float(r['SOG'])>.5 for r in R].index(True)]['BaseDateTime'],level_m=level,low_m=low,high_m=high,need_charted_ft=round(need/FT,1),draught_ft=round(draught/FT,1),level_ft=round(level/FT,1),margin_ft=round(margin/FT,1),
  chart=dict(joined=okc,joined_at_highest_water=ends(chart(draught+margin-high),0)[0],breaks=[dict(along_track_m=round(v-u),at=[[round(k) for k in track.interpolate(w).coords[0]] for w in(u,v)],least_band_ft=round(min(z_ for z_,p in A if z_>=0 and p.intersects(seg(u,v)))/FT,1)) for u,v in cuts]),
  seabed=dict(joined=okb,joined_at_beam=ends(gb,beam)[0],joined_at_two_beams=ends(gb,2*beam)[0],widest_lane_m=round(widest(gb),1)),seabed_low_water=dict(joined=okl,joined_at_beam=ends(gl,beam)[0]),off_berth_m=round(OFF.distance(pt(P[0]))),track_m=round(track.length))
json.dump(J,open(n+'.go.json','w'),indent=1); print(json.dumps(J,indent=1))

# Neighbouring ENC cells of one scale as one .chart. Nothing is redrawn: the features go through tools/enc_to_chart.py together.
# join_cells.py OUT.chart CELL.000 CELL.000 ..   (needs pyogrio, geopandas, shapely)
# A depth area or land cut by the common cell edge is made whole again: the edge of a cell is not a depth line.
import os,sys,pandas as pd,geopandas as gpd,shapely
os.environ['OGR_S57_OPTIONS']='SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON,UPDATES=APPLY'
sys.path.insert(0,os.path.join(os.path.dirname(os.path.realpath(__file__)),'..')); import enc_to_chart as E
out,cells=sys.argv[1],sys.argv[2:]; one=E.read_opt
def whole(d,keys):
    p=d[d.geometry.geom_type.isin(['Polygon','MultiPolygon'])]; rest=d[~d.index.isin(p.index)]; rows=[]
    for k,g in (p.groupby(keys,dropna=False) if keys else [((),p)]):
        lat=set(EDGE); snap=lambda c:tuple(int(round(v*1e7)) for v in c)
        left=[q for geom in g.geometry for q in E.iter_parts(geom,{'Polygon'})]
        on=[q for q in left if any(snap(c)[1] in lat for c in q.exterior.coords)]; rows+=[(k,q) for q in left if q not in on]
        if on:
            u=shapely.unary_union(on); rows+=[(k,q) for q in E.iter_parts(u,{'Polygon'})]
    r=gpd.GeoDataFrame([dict(zip(keys,k if isinstance(k,tuple) else (k,)),geometry=q) for k,q in rows],geometry='geometry',crs=d.crs); return pd.concat([r,rest],ignore_index=True)
def read(_,layer,columns=None):
    P=[d for d in (one(c,layer,columns) for c in cells) if len(getattr(d,'geometry',[]))]
    if not P: return E._Empty()
    d=pd.concat(P,ignore_index=True); n=len(d)
    if layer in('DEPARE','DRGARE','LNDARE'): d=whole(d,['DRVAL1','DRVAL2'] if layer!='LNDARE' else []); print(layer,n,'->',len(d))
    return d
B=[E.pyogrio.read_dataframe(c,layer='M_COVR').total_bounds for c in cells]; r=lambda v:int(round(v*1e7)); EDGE=[r(a[1]) for a in B for b in B if r(a[1])==r(b[3])]; print('common edge, 1e-7 deg',EDGE)
E.read_opt=read; sys.argv=['enc_to_chart.py',cells[0],out]; E.main()

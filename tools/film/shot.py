# One shot. blender -b -P shot.py -- PLACE LAYER(chart|band|bed|plan-bed|nogo|confidence|gochart|go) CAMERA OUT PERCENT SAMPLES [track] [lines] [need=m] [water=m|drop=ft] [without=NAME] [axis] [mark=name:x:y,..] [low] [thin=f] [cut=name:x:y:x:y,..] [post=x:y] [transects=x:y:x:y:x:y:x:y:x:y] [strike=off|on]
# gochart, go: the go area of one ship by the chart and by the rebuilt seabed (go_area.py); `low` shows the seabed at low water.
# cut: equal-distance profiles from the charted shore. post: how far the water fell. The overlay is drawn by notes.py.
# drop=0: the water at chart datum. project-only: write the projected chart marks without a still.
# The charted isobaths and soundings are in every shot; `lines` adds the computed isobaths.
import bpy,sys,math,numpy as np
from mathutils import Vector
import os,json; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from style import C as COL,DEPTH,LAND as LANDC,PLACE,CONF,FT
A_=sys.argv[sys.argv.index('--')+1:]; name,layer,camera,out,pct,spp=A_[:6]; pct=int(pct); spp=int(spp); opt=dict((a.split('=')+[''])[:2] for a in A_[6:]); CFG=PLACE[name]
D=np.load(name+'.npz'); x0,x1,y0,y1=D['box']; cx,cy=(x0+x1)/2,(y0+y1)/2; U=1/1000.
SEA,LAND,K=CFG['sea'],CFG['land'],CFG['k']
def pos(p): p=np.asarray(p,float); return np.stack([(p[...,0]-cx)*U,(p[...,1]-cy)*U,p[...,2]*U*np.where(p[...,2]>0,LAND,SEA)],-1)
S=bpy.context.scene
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
def lin(h): c=[int(h[i:i+2],16)/255 for i in(1,3,5)]; return tuple(((v+.055)/1.055)**2.4 if v>.04045 else v/12.92 for v in c)+(1,)
def mat(n):
    m=bpy.data.materials.new(n); m.use_nodes=True; return m,m.node_tree,m.node_tree.nodes['Principled BSDF']
def obj(n,v,f,m,smooth=True,face=None,**at):
    me=bpy.data.meshes.new(n); k=f.shape[1]; me.vertices.add(len(v)); me.vertices.foreach_set('co',v.astype('f4').ravel()); me.loops.add(f.size); me.loops.foreach_set('vertex_index',f.astype('i4').ravel()); me.polygons.add(len(f)); me.polygons.foreach_set('loop_start',np.arange(0,f.size,k,dtype='i4'))
    for a,val in at.items(): me.attributes.new(a,'FLOAT','POINT').data.foreach_set('value',val.astype('f4'))
    if face is not None: me.attributes.new('cls','FLOAT','FACE').data.foreach_set('value',face.astype('f4'))
    me.update(calc_edges=True); me.validate(); me.polygons.foreach_set('use_smooth',np.full(len(me.polygons),smooth)); me.materials.append(m); o=bpy.data.objects.new(n,me); S.collection.objects.link(o); return o
def ramp(t,stops,src):
    r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
    while len(e)<len(stops): e.new(.5)
    for q,(p,c) in zip(e,stops): q.position=p; q.color=lin(c)
    t.links.new(src,r.inputs[0]); return r.outputs[0]
def trim(o): # cut a surface square at the sides of the box, instead of leaving whole triangles as teeth
    import bmesh
    g=bmesh.new(); g.from_mesh(o.data); (a0,b0,_),(a1,b1,_)=pos([[x0,y0,0.],[x1,y1,0.]])
    for co,no in (((a0,0,0),(-1,0,0)),((a1,0,0),(1,0,0)),((0,b0,0),(0,-1,0)),((0,b1,0),(0,1,0))): bmesh.ops.bisect_plane(g,geom=g.verts[:]+g.edges[:]+g.faces[:],plane_co=co,plane_no=no,clear_outer=True)
    g.to_mesh(o.data); g.free(); return o
# seabed
m,t,b=mat('seabed'); a=t.nodes.new('ShaderNodeAttribute'); a.attribute_name='tone'
c=ramp(t,DEPTH,a.outputs['Fac'])
def hatch(t,src,al,be,sc):
    c_=t.nodes.new('ShaderNodeTexCoord'); w=t.nodes.new('ShaderNodeTexWave'); w.bands_direction='DIAGONAL'; w.inputs['Scale'].default_value=sc/K; t.links.new(c_.outputs['Object'],w.inputs['Vector']); return ramp(t,[(0,al),(.42,al),(.5,be),(1,be)],w.outputs['Fac'])
def mixc(t,f,a1,b1):
    x=t.nodes.new('ShaderNodeMix'); x.data_type='RGBA'; t.links.new(f,x.inputs[0]); t.links.new(a1,x.inputs[6]); t.links.new(b1,x.inputs[7]); return x.outputs[2]
def attr(t,n_): x=t.nodes.new('ShaderNodeAttribute'); x.attribute_name=n_; return x.outputs['Fac']
def tint(t,f,v): x=t.nodes.new('ShaderNodeMath'); x.operation='MULTIPLY'; x.inputs[1].default_value=v; t.links.new(f,x.inputs[0]); return x.outputs[0]
def less(t,f,v): x=t.nodes.new('ShaderNodeMath'); x.operation='LESS_THAN'; x.inputs[1].default_value=v; t.links.new(f,x.inputs[0]); return x.outputs[0]
if layer=='nogo': c=mixc(t,tint(t,less(t,attr(t,'depth'),float(opt['need'])),.82),c,hatch(t,None,COL['red_dark'],COL['red_light'],1.1))
if layer=='confidence': c=ramp(t,CONF,attr(t,'cs'))
if layer=='go':  # enough water in one piece; the lighter the tone, the weaker the support of the depth
    GO=np.load(name+'.go.npz'); J_=json.load(open(name+'.go.json')); nd=J_['ship']['draught_m']+J_['margin_m']-J_['low_m' if 'low' in opt else 'level_m']; w_=t.nodes.new('ShaderNodeMath'); w_.operation='MULTIPLY'; t.links.new(attr(t,'cls'),w_.inputs[0]); inv=t.nodes.new('ShaderNodeMath'); inv.operation='GREATER_THAN'; inv.inputs[1].default_value=nd; t.links.new(attr(t,'depth'),inv.inputs[0]); t.links.new(inv.outputs[0],w_.inputs[1])
    c=mixc(t,w_.outputs[0],ramp(t,[(0,COL['nogo']),(1,COL['nogo'])],attr(t,'tone')),ramp(t,[(0,COL['go_light']),(1,COL['go'])],attr(t,'cs')))
if layer in('chart','gochart'): c=ramp(t,[(0,COL['blank']),(1,COL['blank'])],attr(t,'tone'))
if 'drop' in opt:  # pale and dry at the old shore, dark and wet at the new one
    water_depth = int(opt['drop']) * FT
    x=t.nodes.new('ShaderNodeMath'); x.operation='DIVIDE'; x.inputs[1].default_value=water_depth; t.links.new(attr(t,'depth'),x.inputs[0])
    exposed=t.nodes.new('ShaderNodeMath'); exposed.operation='LESS_THAN'; exposed.inputs[1].default_value=water_depth; t.links.new(attr(t,'depth'),exposed.inputs[0])
    c=mixc(t,exposed.outputs[0],c,ramp(t,[(0,COL['mud0']),(1,COL['mud1'])],x.outputs[0]))
t.links.new(c,b.inputs['Base Color']); b.inputs['Roughness'].default_value=.55; b.inputs['Specular IOR Level'].default_value=.08
V=D['V']; dep=-V[:,2]; tone=np.clip(np.sqrt(np.maximum(dep,0)/CFG['deep']),0,1)
F=D['F']; q=V[F]; inside=lambda q:(q[...,0].min(1)>=x0)&(q[...,0].max(1)<=x1)&(q[...,1].min(1)>=y0)&(q[...,1].max(1)<=y1)
flat_bed = layer=='plan-bed'  # show the depths and contour positions on the same plane as the ENC
ins_=inside(q); Vs=V.copy(); Vs[:,2]*=0 if layer in('chart','gochart') or flat_bed else 1; sea=obj('sea',pos(Vs),F[ins_],m,face=GO['reach_low' if 'low' in opt else 'reach'][ins_] if layer=='go' else D['fe'][ins_] if 'fe' in D else None,tone=tone,depth=dep,cs=D['cs'])
if 'drop' in opt:
    ins_ = (q[...,0].max(1)>=x0)&(q[...,0].min(1)<=x1)&(q[...,1].max(1)>=y0)&(q[...,1].min(1)<=y1)
# land
X,Y,Z=D['X'],D['Y'],D['Z']; G=np.stack([*np.meshgrid(X,Y),Z],-1); ok=(X>=x0)&(X<=x1); oy=(Y>=y0)&(Y<=y1); G=G[oy][:,ok]; G[...,2]=np.where((G[...,2]<0)&(layer in('chart','gochart') and name=='cooperport'),1.5,G[...,2]); h,w=G.shape[:2]; i=np.arange(h*w).reshape(h,w)
m,t,b=mat('land'); geo=t.nodes.new('ShaderNodeNewGeometry'); sep=t.nodes.new('ShaderNodeSeparateXYZ'); t.links.new(geo.outputs['Normal'],sep.inputs[0]); a=t.nodes.new('ShaderNodeAttribute'); a.attribute_name='h'
low=ramp(t,LANDC,a.outputs['Fac']); rock=t.nodes.new('ShaderNodeMix'); rock.data_type='RGBA'
mr=t.nodes.new('ShaderNodeMapRange'); mr.inputs[1].default_value=.45; mr.inputs[2].default_value=.85; t.links.new(sep.outputs[2],mr.inputs[0]); t.links.new(mr.outputs[0],rock.inputs[0]); rock.inputs[6].default_value=lin(COL['rock']); t.links.new(low,rock.inputs[7]); t.links.new(rock.outputs[2],b.inputs['Base Color']); b.inputs['Roughness'].default_value=.9; b.inputs['Specular IOR Level'].default_value=.1
obj('land',pos(G.reshape(-1,3)),np.stack([i[:-1,:-1],i[:-1,1:],i[1:,1:],i[1:,:-1]],-1).reshape(-1,4),m,h=np.clip(G[...,2].ravel()/CFG['hmax'],0,1))
def emis(n,col,s):
    m,t,b=mat(n); b.inputs['Base Color'].default_value=lin(col); b.inputs['Emission Color'].default_value=lin(col); b.inputs['Emission Strength'].default_value=s; b.inputs['Roughness'].default_value=.5; return m
def chain(seg):
    key=lambda p:(round(p[0],2),round(p[1],2)); adj={}
    for a_,b_ in seg:
        a_,b_=key(a_),key(b_)
        if a_!=b_: adj.setdefault(a_,[]).append(b_); adj.setdefault(b_,[]).append(a_)
    seen=set(); L=[]
    for st in sorted(adj,key=lambda k:len(adj[k])!=1):
        if st in seen: continue
        l=[st]; seen.add(st)
        while True:
            nx=[k for k in adj[l[-1]] if k not in seen]
            if not nx: break
            l.append(nx[0]); seen.add(nx[0])
        if len(l)>2 and l[0] in adj[l[-1]]: l.append(l[0])
        if len(l)>7: L.append(np.array(l))
    return L
def tubes(n,lines,z,r,m,lift=0):
    c=bpy.data.curves.new(n,'CURVE'); c.dimensions='3D'; c.bevel_depth=r*K*float(opt.get('thin',1)); c.bevel_resolution=2
    for l in lines:
        p=pos(np.c_[l,np.full(len(l),z)]) if l.shape[1]==2 else pos(l); p[:,2]+=lift; s=c.splines.new('POLY'); s.points.add(len(p)-1); s.points.foreach_set('co',np.c_[p,np.ones(len(p))].astype('f4').ravel())
    c.materials.append(m); o=bpy.data.objects.new(n,c); S.collection.objects.link(o); return o
white=emis('iso',COL['iso'],.15); gold=emis('charted',COL['charted'],.5)
LAID=.014  # flat sheets of the chart lie just above the low land, so the shore is the charted one and not the edge of the land model
flat=layer in('chart','band','gochart') or flat_bed; up=(.03 if K>.3 else .03*K)+.006*K if layer=='band' else LAID+.006*K if layer=='gochart' or name=='cooperport' and flat else .004*K
if 'lines' in opt:
    strike = opt.get('strike')
    accent = emis('strike off', COL['without'], 1.1) if strike == 'off' else white
    for l in CFG['ft'][::2 if 'without' in opt else 1]:
        s=D['ft%d'%l]; s=s[inside(s)]
        if len(s) and layer=='go': k_=np.load(name+'.go.npz')['need']; s=s if l*FT>k_ else s[:0]
        focus = strike is not None and l == 360
        if len(s):
            tubes('ft%d'%l, chain(s[...,:2]), 0. if flat_bed else -l*FT, .016 if focus else .0065,
                  accent if focus else white, .0015*K if flat_bed else (.02 if 'without' in opt else .004)*K)
if 'without' in opt:  # the same isobaths on the surface without the rule
    D2=np.load(opt['without']+'.npz'); red=emis('without',COL['without'],.6)
    for l in CFG['ft'][::2]:
        s=D2['ft%d'%l]; s=s[inside(s)]
        if len(s): tubes('w%d'%l,chain(s[...,:2]),-l*FT,.0055,red,.002*K)
def joined(C): # charted sides into lines, all of them, however short
    return [np.array([c[:2],c[2:4]]) for c in C]
for l in CFG['charted']:
    c=D['C'][D['C'][:,4]==l]
    if len(c) and 'no-chart-lines' not in opt:
        tubes('charted%g'%l,joined(c),0. if flat else -l,.013,gold,up if flat else .008*K)
if not name.startswith('cooper'): c=D['C'][D['C'][:,4]==0]; tubes('shore',joined(c),0,.011,emis('shore',COL['shore'],.35),.012*K if K<.3 else .012)
def sheet(n,T,m,z):
    T=T[inside(T)]; v=T.reshape(-1,2); u,inv=np.unique(np.round(v,2),axis=0,return_inverse=True); return obj(n,pos(np.c_[u,np.full(len(u),0.)])+[0,0,z],inv.reshape(-1,3),m,False)
def glass(n,col,al,em):
    m,t,b=mat(n); b.inputs['Base Color'].default_value=lin(col); b.inputs['Alpha'].default_value=al; b.inputs['Roughness'].default_value=.25; b.inputs['Emission Color'].default_value=lin(col); b.inputs['Emission Strength'].default_value=em; return m
if layer=='band':
    lift=.03 if K>.3 else .03*K; Tr=D['raw_t']; sr=D['raw_s']
    if name.startswith('cooper'):  # its land is low: keep the sheet off it
        c_=Tr.mean(1); ix=np.clip(((c_[:,0]-D['X'][0])/(D['X'][1]-D['X'][0])).round().astype(int),0,len(D['X'])-1); iy=np.clip(((c_[:,1]-D['Y'][0])/(D['Y'][1]-D['Y'][0])).round().astype(int),0,len(D['Y'])-1); w_=D['Z'][iy,ix]<0; Tr,sr=Tr[w_],sr[w_]
    g1=glass('red',COL['red'],.8,.10); t=g1.node_tree; b=t.nodes['Principled BSDF']; h_=hatch(t,None,COL['red_dark'],COL['red_light'],1.1); t.links.new(h_,b.inputs['Base Color']); t.links.new(h_,b.inputs['Emission Color'])
    sheet('refused',Tr[sr==0],g1,lift); sheet('open',Tr[sr>0],glass('teal',COL['open'],.84,.02),lift*.67)
if layer=='gochart':
    GO=np.load(name+'.go.npz')
    quiet = 'before-breaks' in opt
    denied = np.concatenate((GO['chart_no'],GO['chart_gap'])) if quiet else GO['chart_no']
    sheet('chart_no',denied,glass('chart_no',COL['nogo'],1.,.05),LAID*.82)
    sheet('chart_go',GO['chart_go'],glass('chart_go',COL['go'],1.,.08),LAID*.89)
    if not quiet:
        sheet('chart_gap',GO['chart_gap'],glass('chart_gap',COL['gap_lit'],1.,.12),LAID*.96)
if layer=='chart' and name=='cooperport': sheet('water',np.load(name+'.go.npz')['water'],glass('water_sheet',COL['blank'],1.,.02),LAID)
if layer=='go':  # the contour of this ship, at the depth it needs
    e=GO['edge']; e=[q_[(q_[:,0]>x0)&(q_[:,0]<x1)&(q_[:,1]>y0)&(q_[:,1]<y1)] for q_ in np.split(e,np.flatnonzero(np.isnan(e[:,0])))]; tubes('need',[q_[~np.isnan(q_[:,0])] for q_ in e if len(q_)>8],-nd,.016,white,.006*K) if 'low' not in opt else None
if 'track' in opt:
    # line: a real ship's AIS reports joined point to point, nothing smoothed or added; checked against refused faces
    import csv
    tid,TR=CFG['track']; state='before' if flat else 'after'
    W=np.array([[float(r['x']),float(r['y'])] for r in csv.DictReader(open(f'ais/{name}_tracks.csv')) if r['track_id']==tid]); W=W[np.r_[True,np.hypot(*np.diff(W,axis=0).T)>1.]]
    if name=='rudyerd': W=W[:W[:,0].argmax()+1]  # the way in only (author, 2026-12-31): up to the easternmost report
    lo_,hi_=np.asarray(V)[:,:2].min(0),np.asarray(V)[:,:2].max(0); W=W[((W>=lo_)&(W<=hi_)).all(1)]; print('ROUTE',tid,'reports in the frame box:',len(W))
    d=np.r_[0,np.cumsum(np.hypot(*np.diff(W,axis=0).T))]; print('ROUTE longest step m',round(np.diff(d).max())); g=np.arange(0,d[-1],20.); R=np.c_[np.interp(g,d,W[:,0]),np.interp(g,d,W[:,1])]
    md='raw' if state=='before' else 'advisory'; T=D[md+'_t'][D[md+'_s']==0]; bad=0
    for p in R[::3]:
        near=T[(np.abs(T[:,0]-p)).max(1)<600]; e=lambda a,b_:(b_[:,0]-a[:,0])*(p[1]-a[:,1])-(b_[:,1]-a[:,1])*(p[0]-a[:,0]); s1,s2,s3=e(near[:,0],near[:,1]),e(near[:,1],near[:,2]),e(near[:,2],near[:,0]); bad+=bool((((s1>=0)&(s2>=0)&(s3>=0))|((s1<=0)&(s2<=0)&(s3<=0))).any())
    print('ROUTE display points in refused faces:',bad,'of',len(R[::3]))
    bpy.context.view_layer.update(); r3=[]; miss=0
    for p in R:
        a=pos([p[0],p[1],0.]); hit,loc,_,_=sea.ray_cast(Vector((a[0],a[1],1.)),Vector((0,0,-1))); miss+=not hit; r3.append(loc.z if hit else np.nan)
    z=np.array(r3); print('ROUTE points off the seabed:',miss,'of',len(z)); g_=np.isfinite(z); z=np.interp(np.arange(len(z)),np.flatnonzero(g_),z[g_])
    print('ROUTE shallowest bed under the line m',round(z.max()/U/SEA,1)); z=np.full(len(z),z.max())  # one level, the shallowest bed under the line: a straight leg stays straight on screen
    if state=='before': z[:]=0.  # on top of the red layer
    run=[np.c_[R,z/U/SEA]]
    if layer=='gochart':  # inside a break of the go area the track is a thin dashed line, so that the break is seen
        L_=run[0]; d=np.r_[0,np.cumsum(np.hypot(*np.diff(R,axis=0).T))]; on_=lambda u,v:np.stack([np.interp(np.linspace(u,v,max(2,int((v-u)/10))),d,L_[:,i]) for i in range(3)],1); c_=0.; run=[]; thin=[]
        for b_ in json.load(open(name+'.go.json'))['chart']['breaks']:
            u,v=[d[np.hypot(*(R-q_).T).argmin()] for q_ in b_['at']]; run.append(on_(c_,u-8)); thin+=[on_(w,w+20) for w in np.arange(u+12,v-15,36.)]; c_=v+8
        run.append(on_(c_,d[-1])); o=tubes('dashes',thin,0,TR*.5,emis('dashes',COL['track'],.7),.03+TR*K); o.visible_shadow=False
    if name=='cooperport': o=tubes('casing',run,0,TR*1.55,emis('casing',COL['ink'],.1),(.03 if state=='after' else .03+TR*K)-TR*K); o.visible_shadow=False  # a dark edge: the river is narrow and full of gold
    o=tubes('route',run,0,TR,emis('track',COL['track'],.7),.03 if state=='after' else .03+TR*K); o.visible_shadow=False
if 'water' in opt:
    lv=float(opt['water']); w_=dep>lv; fw=F[ins_]; fw=fw[w_[fw].any(1)]; v=V.copy(); v[:,2]=-lv; g3=glass('water',COL['water'],.62,.05); g3.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value=.08; obj('water',pos(v),fw,g3,False)
    s=D['ft%d'%round(lv/FT)] if 'ft%d'%round(lv/FT) in D else D['iso%g'%lv]; s=s[inside(s)]; tubes('waterline',chain(s[...,:2]),-lv,.022,emis('waterline',COL['iso'],1.2),.006*K)
def water_pool(lv, material):
    # Clip the wet side of the TIN at this depth before flattening it to the water plane.
    wet_faces = F[ins_ & (dep[F] > lv).any(1)]
    pool = trim(obj('water', pos(V), wet_faces, material, False))
    import bmesh
    mesh = bmesh.new()
    mesh.from_mesh(pool.data)
    level_z = -lv * U * SEA
    bmesh.ops.bisect_plane(mesh, geom=mesh.verts[:]+mesh.edges[:]+mesh.faces[:],
                          plane_co=(0, 0, level_z), plane_no=(0, 0, 1), clear_outer=True)
    for vertex in mesh.verts:
        vertex.co.z = level_z
    mesh.to_mesh(pool.data)
    mesh.free()
    pool.visible_shadow = False
    return pool


def film_slice(level):
    """Display intersections of the original TIN edges with a water plane."""
    cuts = []
    crossing = V[F[ins_ & (dep[F] > level).any(1) & (dep[F] <= level).any(1)]]
    for tri in crossing:
        points = []
        for a, b in zip(tri, np.roll(tri, 1, axis=0)):
            if (a[2] < -level) != (b[2] < -level):
                points.append(a[:2] + (-level-a[2])/(b[2]-a[2])*(b[:2]-a[:2]))
        cuts.append(points)
    return np.asarray(cuts)


if 'drop' in opt:
    lv = water_depth
    g3 = glass('water', COL['water'], .76, .05)
    g3.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = .08
    pool = water_pool(lv, g3)
    if lv == 0:
        shore = D['C'][D['C'][:, 4] == 0, :4].reshape(-1, 2, 2)
        segments = np.concatenate((shore, np.zeros((*shore.shape[:2], 1))), axis=2)
    else:
        segments = D['ft' + opt['drop']]
    line_material = emis('waterline', COL['iso'], 1.2)
    waterline_obj = tubes('waterline', chain(segments[inside(segments), :, :2]), -lv, .022,
                         line_material, .006 * K)
axis_paths = []
if 'axis' in opt:
    for kind,al in((0,'axis'),(2,'axis')):
        L_=[np.array(q) for q in json.load(open(opt['axis']+'.axis.json'))[str(kind)] if len(q)>1]; out_=[]
        for q in L_:
            q=q[((q>=[x0,y0])&(q<=[x1,y1])).all(1)]
            if len(q)<2: continue
            d=np.r_[0,np.cumsum(np.hypot(*np.diff(q,axis=0).T))]; g=np.arange(0,d[-1],20.); r_=np.c_[np.interp(g,d,q[:,0]),np.interp(g,d,q[:,1])]; z=[]
            bpy.context.view_layer.update()
            for p in r_: a=pos([p[0],p[1],0.]); hit,loc,_,_=sea.ray_cast(Vector((a[0],a[1],1.)),Vector((0,0,-1))); z.append(loc.z/U/SEA if hit else 0.)
            r3=np.c_[r_,z]
            if kind == 0:
                axis_paths.append(r3.tolist())
            out_+=[r3] if kind==0 else [r3[i:i+5] for i in range(0,len(r3)-1,9) if len(r3[i:i+5])>1]  # dashes: told by the shape of the water only
        if out_ and 'no-axis' not in opt:
            tubes('axis%d'%kind,out_,0,.02,emis('axis%d'%kind,COL[al],.8),.012*K)
def bed_at(points):
    bpy.context.view_layer.update()
    depth = []
    for x, y in points:
        a = pos([x, y, 0.])
        hit, loc, _, _ = sea.ray_cast(Vector((a[0], a[1], 1.)), Vector((0, 0, -1)))
        depth.append(-loc.z / U / SEA if hit else np.nan)
    return np.array(depth)

notes, profiles, strokes, measurements = [], [], [], {}
if 'cut' in opt:
    from prof import crossings

    shore = D['C'][D['C'][:, 4] == 0]
    shore_vertices = np.concatenate((shore[:, :2], shore[:, 2:4]))
    cuts = []
    for cut, color in zip(opt['cut'].split(','), ('steep', 'gentle'), strict=True):
        title, *xy = cut.split(':')
        start, end = np.array(xy, float).reshape(2, 2)
        start = shore_vertices[np.linalg.norm(shore_vertices-start, axis=1).argmin()]
        sounding = D['S'][np.linalg.norm(D['S'][:, :2]-end, axis=1).argmin()]
        cuts.append((title, color, start, sounding))
    distance = min(np.linalg.norm(sounding[:2]-start) for _, _, start, sounding in cuts)
    measurements['distance_ft'] = distance / FT
    for title, color, start, sounding in cuts:
        direction = sounding[:2]-start
        points = start + direction/np.linalg.norm(direction)*np.linspace(0, distance, 161)[:, None]
        depth = bed_at(points)
        depth[0] = 0.  # the charted shore is the start of each transect
        if not np.isfinite(depth).all():
            raise ValueError(f'{title} transect leaves the seabed')
        strokes.append([color, np.c_[points, -depth]])
        notes.append([title, color, *points[0], 0., 'land'])
        notes.append([f'{depth[-1]/FT:.0f} ft', color, *points[-1], -depth[-1], 'cut-end'])
        charted = [[x/FT, z/FT] for x, z in crossings(D['C'], start, points[-1]) if z > 0]
        pinned_end = np.linalg.norm(points[-1]-sounding[:2]) < .01
        profiles.append(dict(name=title, color=color, depth_ft=(depth/FT).tolist(),
                             charted=charted, sounding_ft=sounding[2]/FT if pinned_end else None))
if 'transects' in opt:
    targets = np.array(opt['transects'].split(':'), float).reshape(5, 2)
    soundings = D['S'][:, :2]
    start, along, across = [soundings[np.linalg.norm(soundings-target, axis=1).argmin()]
                            for target in targets[:3]]
    along_bend, across_pole = targets[3:]
    length = np.linalg.norm(along_bend-start) + np.linalg.norm(along-along_bend)
    # The matching across-shore bend lies on the ellipse with both charted endpoints as foci.
    chord = across-start
    midpoint = (start+across)/2
    offset = across_pole-midpoint
    fraction = np.dot(offset, chord)/np.dot(chord, chord)
    normal = offset-fraction*chord
    if length <= np.linalg.norm(chord) or not np.any(normal):
        raise ValueError('Across-shore bend needs room between the charted endpoints')
    rise = np.sqrt(length**2-np.dot(chord, chord))/2
    across_bend = midpoint + normal*rise/np.linalg.norm(normal)
    measurements['distance_ft'] = length / FT
    paths = [np.r_[np.linspace(start, bend, 81), np.linspace(bend, end, 81)[1:]]
             for bend, end in ((along_bend, along), (across_bend, across))]
    for title, label, color, points in zip(('Along shore', 'Across shore'), ('Along the shore', 'Across it'),
                                          ('gentle', 'steep'), paths, strict=True):
        depth = bed_at(points)
        if not np.isfinite(depth).all():
            raise ValueError(f'{title} transect leaves the seabed')
        measurements[title] = float(np.ptp(depth)/FT)
        strokes.append([color, np.c_[points, -depth]])
        notes.append([f'{label}: {np.ptp(depth)/FT:.0f} ft', color, *points[-1], -depth[-1],
                      'left' if title == 'Along shore' else 'below'])
if 'post' in opt:
    x, y = map(float, opt['post'].split(':'))
    waterline = segments.reshape(-1, 3)
    x, y, _ = waterline[np.linalg.norm(waterline[:, :2]-[x, y], axis=1).argmin()]
    measurements['drop_ft'] = water_depth/FT
    strokes.append(['iso', np.array([[x, y, 0.], [x, y, -water_depth]])])
    shore = D['C'][D['C'][:, 4] == 0]
    a, b = shore[:, :2], shore[:, 2:4]
    edge = b-a
    usable = np.any(edge != 0., axis=1)
    a, edge = a[usable], edge[usable]
    t = np.clip(np.einsum('ij,ij->i', [x, y]-a, edge) / np.einsum('ij,ij->i', edge, edge), 0, 1)
    feet = a+t[:, None]*edge
    nearest = feet[np.linalg.norm(feet-[x, y], axis=1).argmin()]
    strokes.append(['shore', np.array([[*nearest, 0.], [x, y, 0.]])])
    notes.append([f'−{water_depth/FT:.0f} ft', 'iso', x, y, -water_depth/2, 'side'])
# block sides and table
m,t,b=mat('table'); b.inputs['Base Color'].default_value=lin(COL['table']); b.inputs['Roughness'].default_value=.7
zmin=min(pos(V)[:,2].min(),-1*min(1,K*3))-.3*K; 
bpy.ops.mesh.primitive_plane_add(size=400,location=(0,0,zmin-.2)); bpy.context.object.data.materials.append(m)
ms,t,b=mat('side'); b.inputs['Base Color'].default_value=lin(COL['side']); b.inputs['Roughness'].default_value=.8
for e in (G[0],G[-1],G[:,0],G[:,-1]):
    p=pos(e); q_=p.copy(); q_[:,2]=zmin-.2; nn=len(p); i=np.arange(nn-1); obj('side',np.r_[p,q_],np.c_[i,i+1,i+1+nn,i+nn],ms,False)
# light
az,el=map(math.radians,CFG.get('sun_of',{}).get(camera,CFG['sun'])); L=bpy.data.lights.new('sun','SUN'); L.energy=4.6; L.angle=math.radians(2.5); L.color=(1,.93,.82); o=bpy.data.objects.new('sun',L); S.collection.objects.link(o); dv=Vector((math.sin(az)*math.cos(el),math.cos(az)*math.cos(el),math.sin(el))); o.rotation_euler=dv.to_track_quat('Z','Y').to_euler()
wd=bpy.data.worlds.new('w'); S.world=wd; wd.use_nodes=True; wd.node_tree.nodes['Background'].inputs[0].default_value=(.55,.72,1,1); wd.node_tree.nodes['Background'].inputs[1].default_value=.6
# camera
lx,ly,dist,az_,el_=CFG['cam'][camera]; a,e=math.radians(az_),math.radians(el_); lk=Vector(((lx-cx)*U,(ly-cy)*U,0)); back=Vector((-math.sin(a)*math.cos(e),-math.cos(a)*math.cos(e),math.sin(e)))
cam=bpy.data.cameras.new('c'); cam.lens=50; cam.clip_start=.01; cam.clip_end=500; o=bpy.data.objects.new('c',cam); S.collection.objects.link(o); o.location=lk+back*dist; o.rotation_euler=back.to_track_quat('Z','Y').to_euler(); S.camera=o
if camera in CFG.get('orthographic', ()):
    cam.type = 'ORTHO'
    cam.ortho_scale = dist * cam.sensor_width / cam.lens
r=S.render; r.engine='CYCLES'; r.resolution_x,r.resolution_y,r.resolution_percentage=1920,1080,pct; r.filepath=out; r.image_settings.file_format='PNG'
p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices(); 
for d in p.devices: d.use=d.type=='OPTIX'
print('DEV',[(d.name,d.use) for d in p.devices]); C=S.cycles; C.device='GPU'; C.samples=spp; C.use_denoising=True; C.denoiser='OPENIMAGEDENOISE'; C.max_bounces=6
S.view_settings.view_transform='AgX'; S.view_settings.look='AgX - Medium High Contrast'; S.view_settings.exposure=.15
from bpy_extras.object_utils import world_to_camera_view as w2c
bpy.context.view_layer.update(); mk={}
for q_ in filter(None,opt.get('mark','').split(',')):
    n_,x_,y_=q_.split(':'); a=pos([float(x_),float(y_),0.]); hit,loc,_,_=sea.ray_cast(Vector((a[0],a[1],1.)),Vector((0,0,-1))); zz=0. if flat or not hit else loc.z; v_=w2c(S,o,Vector((a[0],a[1],zz))); mk[n_]=[v_.x*1920,(1-v_.y)*1080,loc.z/U/SEA if hit else None]
# the soundings in the picture, and where the charted isobaths may carry their depth
hidden_for_labels = [q for q in S.objects if q.name.startswith(('water', 'cut'))]
if 'drop' not in opt and 'cut' not in opt:
    hidden_for_labels = []
for q_ in hidden_for_labels:
    q_.hide_viewport = True
bpy.context.view_layer.update(); dg_=bpy.context.evaluated_depsgraph_get(); eye=o.location
def seen(p,z):
    a=pos([p[0],p[1],z]); a=Vector((a[0],a[1],a[2]+(up if flat else .02*K))); v_=w2c(S,o,a)
    if not(0<v_.x<1 and 0<v_.y<1 and v_.z>0): return None
    d_=a-eye; hit,loc,*_=S.ray_cast(dg_,eye,d_.normalized(),distance=d_.length-.02*K-.005); return None if hit else [v_.x*1920,(1-v_.y)*1080]
sd=[]; 
for x_,y_,z_ in D['S']:
    v_=seen((x_,y_),0. if flat else -z_)
    if v_: sd.append(v_+[z_/FT])
lb=[]
for l in CFG['charted']:
    c=D['C'][D['C'][:,4]==l]
    for k_ in range(0,len(c),max(1,len(c)//60)):
        v_=seen((c[k_][:2]+c[k_][2:4])/2,0. if flat else -l); 
        if v_: lb.append(v_+[l/FT])
print('SOUNDINGS in the picture',len(sd),'of',len(D['S'])); nt=[]
for t_,ck,x_,y_,z_,h_ in notes: v_=w2c(S,o,Vector(pos([x_,y_,z_]))); nt.append([t_,ck,v_.x*1920,(1-v_.y)*1080,h_])
def project(point):
    v = w2c(S, o, Vector(pos(point)))
    return [v.x*1920, (1-v.y)*1080]

if 'layers' in opt:
    extra = dict(axis=[[project(p) for p in path] for path in axis_paths],
                 contours={str(round(level/FT)): [[project((*p, 0. if flat else -level)) for p in segment]
                           for segment in joined(D['C'][D['C'][:,4]==level])] for level in CFG['charted']})
else:
    extra = {}
json.dump(dict(mark=mk, soundings=sd, labels=lb, notes=nt, profiles=profiles, measurements=measurements, **extra,
               strokes=[[color, [project(p) for p in points]] for color, points in strokes]),
          open(out.replace('.png','.json'), 'w'))
print('MEASUREMENTS', measurements, [(p['name'], p['depth_ft'][-1]) for p in profiles])
for q_ in hidden_for_labels:
    q_.hide_viewport = False
if 'water-sequence' in opt:
    # The inputs are level and output name for each frame. Keep the camera, gold data,
    # and scene lighting fixed. Commit each image after its render completes.
    from pathlib import Path
    for level, filename in json.loads(Path(opt['water-sequence']).read_text()):
        target = Path(filename)
        if target.is_file():
            continue
        for old in (pool, waterline_obj):
            data = old.data
            bpy.data.objects.remove(old, do_unlink=True)
            if isinstance(data, bpy.types.Mesh):
                bpy.data.meshes.remove(data)
            else:
                bpy.data.curves.remove(data)
        lv = level * FT
        x.inputs[1].default_value = exposed.inputs[1].default_value = lv
        pool = water_pool(lv, g3)
        waterline_obj = tubes('waterline', chain(film_slice(lv)), -lv, .022, line_material, .006 * K)
        temp = target.with_suffix('.part.png')
        r.filepath = str(temp)
        bpy.ops.render.render(write_still=True)
        temp.replace(target)
elif 'project-only' not in opt:
    bpy.ops.render.render(write_still=True)

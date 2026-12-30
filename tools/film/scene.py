# Style frame. blender -b -P scene.py -- NAME STATE(before|after) OUT PERCENT SAMPLES
import bpy,sys,math,numpy as np
from mathutils import Vector
name,state,out,pct,spp=sys.argv[sys.argv.index('--')+1:][:5]; pct=int(pct); spp=int(spp)
D=np.load(name+'.npz'); x0,x1,y0,y1=D['box']; cx,cy=(x0+x1)/2,(y0+y1)/2; U=1/1000.
CFG={'favorite':dict(sea=9.,land=1.7,look=(12000,23300),dist=22.,az=-8,el=62,lens=50,sun=(-72,48),tube=1.),
     'rudyerd':dict(sea=3.2,land=1.4,look=(31350,5500),dist=9.4,az=-7,el=58,lens=50,sun=(-75,66),tube=.42)}[name]
SEA,LAND,K=CFG['sea'],CFG['land'],CFG['tube']
def pos(p): p=np.asarray(p,float); return np.stack([(p[...,0]-cx)*U,(p[...,1]-cy)*U,p[...,2]*U*np.where(p[...,2]>0,LAND,SEA)],-1)
S=bpy.context.scene
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
def lin(h): c=[int(h[i:i+2],16)/255 for i in(1,3,5)]; return tuple(((v+.055)/1.055)**2.4 if v>.04045 else v/12.92 for v in c)+(1,)
def mat(n):
    m=bpy.data.materials.new(n); m.use_nodes=True; return m,m.node_tree,m.node_tree.nodes['Principled BSDF']
def obj(n,v,f,m,smooth=True,**at):
    me=bpy.data.meshes.new(n); k=f.shape[1]; me.vertices.add(len(v)); me.vertices.foreach_set('co',v.astype('f4').ravel()); me.loops.add(f.size); me.loops.foreach_set('vertex_index',f.astype('i4').ravel()); me.polygons.add(len(f)); me.polygons.foreach_set('loop_start',np.arange(0,f.size,k,dtype='i4'))
    for a,val in at.items(): me.attributes.new(a,'FLOAT','POINT').data.foreach_set('value',val.astype('f4'))
    me.update(calc_edges=True); me.validate(); me.polygons.foreach_set('use_smooth',np.full(len(me.polygons),smooth)); me.materials.append(m); o=bpy.data.objects.new(n,me); S.collection.objects.link(o); return o
def ramp(t,stops,src):
    r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
    while len(e)<len(stops): e.new(.5)
    for q,(p,c) in zip(e,stops): q.position=p; q.color=lin(c)
    t.links.new(src,r.inputs[0]); return r.outputs[0]
# seabed
m,t,b=mat('seabed'); a=t.nodes.new('ShaderNodeAttribute'); a.attribute_name='tone'
c=ramp(t,[(0,'#f3efcf'),(.16,'#bfe3c4'),(.32,'#74c6bd'),(.5,'#3798ad'),(.68,'#24689a'),(.84,'#253f78'),(1,'#1b1f45')],a.outputs['Fac'])
t.links.new(c,b.inputs['Base Color']); b.inputs['Roughness'].default_value=.55; b.inputs['Specular IOR Level'].default_value=.08
V=D['V']; dep=-V[:,2]; tone=np.clip(np.sqrt(dep/ (260 if name=='favorite' else 420)),0,1)
F=D['F']; q=V[F]; inside=lambda q:(q[...,0].min(1)>=x0)&(q[...,0].max(1)<=x1)&(q[...,1].min(1)>=y0)&(q[...,1].max(1)<=y1)
sea=obj('sea',pos(V),F[inside(q)],m,tone=tone)
# land
X,Y,Z=D['X'],D['Y'],D['Z']; G=np.stack([*np.meshgrid(X,Y),Z],-1); ok=(X>=x0)&(X<=x1); oy=(Y>=y0)&(Y<=y1); G=G[oy][:,ok]; h,w=G.shape[:2]; i=np.arange(h*w).reshape(h,w)
m,t,b=mat('land'); geo=t.nodes.new('ShaderNodeNewGeometry'); sep=t.nodes.new('ShaderNodeSeparateXYZ'); t.links.new(geo.outputs['Normal'],sep.inputs[0]); a=t.nodes.new('ShaderNodeAttribute'); a.attribute_name='h'
low=ramp(t,[(0,'#8d936f'),(.08,'#5d7253'),(.4,'#6f7a5f'),(.62,'#a39f8f'),(.8,'#f4f4f2')],a.outputs['Fac']); rock=t.nodes.new('ShaderNodeMix'); rock.data_type='RGBA'
mr=t.nodes.new('ShaderNodeMapRange'); mr.inputs[1].default_value=.45; mr.inputs[2].default_value=.85; t.links.new(sep.outputs[2],mr.inputs[0]); t.links.new(mr.outputs[0],rock.inputs[0]); rock.inputs[6].default_value=lin('#7f7a70'); t.links.new(low,rock.inputs[7]); t.links.new(rock.outputs[2],b.inputs['Base Color']); b.inputs['Roughness'].default_value=.9; b.inputs['Specular IOR Level'].default_value=.1
obj('land',pos(G.reshape(-1,3)),np.stack([i[:-1,:-1],i[:-1,1:],i[1:,1:],i[1:,:-1]],-1).reshape(-1,4),m,h=np.clip(G[...,2].ravel()/1100,0,1))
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
    c=bpy.data.curves.new(n,'CURVE'); c.dimensions='3D'; c.bevel_depth=r*K; c.bevel_resolution=2
    for l in lines:
        p=pos(np.c_[l,np.full(len(l),z)]) if l.shape[1]==2 else pos(l); p[:,2]+=lift; s=c.splines.new('POLY'); s.points.add(len(p)-1); s.points.foreach_set('co',np.c_[p,np.ones(len(p))].astype('f4').ravel())
    c.materials.append(m); o=bpy.data.objects.new(n,c); S.collection.objects.link(o); return o
white=emis('iso','#ffffff',.15); 
for l in (10,20,30,40,50,60,80,100,150,200,300):
    s=D[f'iso{l}']; s=s[inside(s)]
    if len(s) and state=='after': tubes(f'iso{l}',chain(s[...,:2]),-l,.0065 if l not in(10,) else .012,white,.004)
s=D['iso1']; s=s[inside(s)]; tubes('shore',chain(s[...,:2]),0,.013,emis('shore','#fff6dd',.35),.012)
def sheet(n,T,m,z):
    T=T[inside(T)]; v=T.reshape(-1,2); u,inv=np.unique(np.round(v,2),axis=0,return_inverse=True); return obj(n,pos(np.c_[u,np.full(len(u),0.)])+[0,0,z],inv.reshape(-1,3),m,False)
def glass(n,col,al,em):
    m,t,b=mat(n); b.inputs['Base Color'].default_value=lin(col); b.inputs['Alpha'].default_value=al; b.inputs['Roughness'].default_value=.25; b.inputs['Emission Color'].default_value=lin(col); b.inputs['Emission Strength'].default_value=em; return m
if state=='before':
    def hatch(m):
        t=m.node_tree; b=t.nodes['Principled BSDF']; c=t.nodes.new('ShaderNodeTexCoord'); w=t.nodes.new('ShaderNodeTexWave'); w.bands_direction='DIAGONAL'; w.inputs['Scale'].default_value=1.1/K; r=ramp(t,[(0,'#98170f'),(.42,'#98170f'),(.5,'#b01d15'),(1,'#b01d15')],w.outputs['Fac']); t.links.new(c.outputs['Object'],w.inputs['Vector']); t.links.new(r,b.inputs['Base Color']); t.links.new(r,b.inputs['Emission Color']); return m
    sheet('refused',D['raw_t'][D['raw_s']==0],hatch(glass('red','#a8160f',.8,.10)),.03)
    sheet('open',D['raw_t'][D['raw_s']>0],glass('teal','#1d5f78',.84,.02),.02)
if True:
    # line: a real ship's AIS reports joined point to point, nothing smoothed or added; checked against refused faces
    import csv
    TR={'favorite':.05,'rudyerd':.028}[name]; tid={'favorite':'F0040','rudyerd':'R0012'}[name]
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
    o=tubes('route',[np.c_[R,z/U/SEA]],0,TR,emis('gold','#ffc400',.7),.03 if state=='after' else .03+TR*K); o.visible_shadow=False
# block sides and table
m,t,b=mat('table'); b.inputs['Base Color'].default_value=lin('#16212b'); b.inputs['Roughness'].default_value=.7
zmin=min(pos(V)[:,2].min(),-1)-.3; 
bpy.ops.mesh.primitive_plane_add(size=400,location=(0,0,zmin-.2)); bpy.context.object.data.materials.append(m)
ms,t,b=mat('side'); b.inputs['Base Color'].default_value=lin('#2a3640'); b.inputs['Roughness'].default_value=.8
for e in (G[0],G[-1],G[:,0],G[:,-1]):
    p=pos(e); q_=p.copy(); q_[:,2]=zmin-.2; nn=len(p); i=np.arange(nn-1); obj('side',np.r_[p,q_],np.c_[i,i+1,i+1+nn,i+nn],ms,False)
# light
az,el=map(math.radians,CFG['sun']); L=bpy.data.lights.new('sun','SUN'); L.energy=4.6; L.angle=math.radians(2.5); L.color=(1,.93,.82); o=bpy.data.objects.new('sun',L); S.collection.objects.link(o); dv=Vector((math.sin(az)*math.cos(el),math.cos(az)*math.cos(el),math.sin(el))); o.rotation_euler=dv.to_track_quat('Z','Y').to_euler()
wd=bpy.data.worlds.new('w'); S.world=wd; wd.use_nodes=True; wd.node_tree.nodes['Background'].inputs[0].default_value=(.55,.72,1,1); wd.node_tree.nodes['Background'].inputs[1].default_value=.6
# camera
a,e=math.radians(CFG['az']),math.radians(CFG['el']); lk=Vector(((CFG['look'][0]-cx)*U,(CFG['look'][1]-cy)*U,0)); back=Vector((-math.sin(a)*math.cos(e),-math.cos(a)*math.cos(e),math.sin(e)))
cam=bpy.data.cameras.new('c'); cam.lens=CFG['lens']; cam.clip_end=500; o=bpy.data.objects.new('c',cam); S.collection.objects.link(o); o.location=lk+back*CFG['dist']; o.rotation_euler=back.to_track_quat('Z','Y').to_euler(); S.camera=o
r=S.render; r.engine='CYCLES'; r.resolution_x,r.resolution_y,r.resolution_percentage=1920,1080,pct; r.filepath=out; r.image_settings.file_format='PNG'
p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices(); 
for d in p.devices: d.use=d.type=='OPTIX'
print('DEV',[(d.name,d.use) for d in p.devices]); C=S.cycles; C.device='GPU'; C.samples=spp; C.use_denoising=True; C.denoiser='OPENIMAGEDENOISE'; C.max_bounces=6
S.view_settings.view_transform='AgX'; S.view_settings.look='AgX - Medium High Contrast'; S.view_settings.exposure=.15
bpy.ops.render.render(write_still=True)

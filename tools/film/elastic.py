# The elastic sheet between four charted points: the shot the author accepted, in the look of the films. Two states of one mesh, side by side.
# blender -b -P elastic.py -- sheet.npz OUT PERCENT SAMPLES
import bpy,sys,os,math,numpy as np; from mathutils import Vector
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from style import C as COL,DEPTH
d,out,pct,spp=sys.argv[sys.argv.index('--')+1:][:4]; D=np.load(d); XY,F,FX=D['P'],D['F'],D['fix']; S=bpy.context.scene
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
def lin(h): c=[int(h[i:i+2],16)/255 for i in(1,3,5)]; return tuple(((v+.055)/1.055)**2.4 if v>.04045 else v/12.92 for v in c)+(1,)
def mat(n,h=None,e=0,r=.5): m=bpy.data.materials.new(n); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Roughness'].default_value=r; b.inputs['Specular IOR Level'].default_value=.2; (h and (b.inputs['Base Color'].__setattr__('default_value',lin(h)),b.inputs['Emission Color'].__setattr__('default_value',lin(h)),b.inputs['Emission Strength'].__setattr__('default_value',e))); return m,b
gold,_=mat('gold',COL['charted'],.4,.3); white,_=mat('iso',COL['iso'],.15); bed,b=mat('bed',r=.55); t=bed.node_tree; a=t.nodes.new('ShaderNodeAttribute'); a.attribute_name='tone'; r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
while len(e)<len(DEPTH): e.new(.5)
for q,(p,c) in zip(e,DEPTH): q.position=p; q.color=lin(c)
t.links.new(a.outputs['Fac'],r.inputs[0]); t.links.new(r.outputs[0],b.inputs['Base Color'])
assert len(FX)==4
def put(q,side): R=math.radians(38); p=np.c_[(q[:,0]-500)*.0042,(q[:,1]-500)*.0042,(24-q[:,2])*.055]; p[:,:2]=p[:,:2]@np.array([[math.cos(R),math.sin(R)],[-math.sin(R),math.cos(R)]]); p[:,0]+=side*3.3; return p
for side,z in ((-1,D['a']),(1,D['b'])):
    P=put(np.c_[XY,z],side)
    me=bpy.data.meshes.new('sheet'); me.from_pydata(P.tolist(),[],F.tolist()); me.attributes.new('tone','FLOAT','POINT').data.foreach_set('value',(z/46).astype('f4')); me.polygons.foreach_set('use_smooth',[True]*len(F)); me.materials.append(bed); o=bpy.data.objects.new('sheet',me); S.collection.objects.link(o)
    for l in range(12,40,4):
        zz=z[F]+1e-6-l; cu=bpy.data.curves.new('iso','CURVE'); cu.dimensions='3D'; cu.bevel_depth=.013
        for f,q in zip(F,zz):
            c=[P[f[i]]+(P[f[j]]-P[f[i]])*q[i]/(q[i]-q[j]) for i,j in((0,1),(1,2),(2,0)) if (q[i]>0)!=(q[j]>0)]
            if len(c)==2: s=cu.splines.new('POLY'); s.points.add(1); [setattr(s.points[i],'co',(*(c[i]+[0,0,.006]),1)) for i in(0,1)]
        cu.materials.append(white); S.collection.objects.link(bpy.data.objects.new('iso',cu))
    for p in put(FX,side): bpy.ops.mesh.primitive_uv_sphere_add(radius=.12,location=p,segments=48,ring_count=24); q=bpy.context.object; q.data.materials.append(gold); bpy.ops.object.shade_smooth()
m,_=mat('table',COL['table'],0,.7); bpy.ops.mesh.primitive_plane_add(size=400,location=(0,0,-1.9)); bpy.context.object.data.materials.append(m)
L=bpy.data.lights.new('sun','SUN'); L.energy=4.6; L.angle=math.radians(3); L.color=(1,.93,.82); o=bpy.data.objects.new('sun',L); S.collection.objects.link(o); o.rotation_euler=Vector((-.75,.35,.62)).to_track_quat('Z','Y').to_euler()
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.55,.72,1,1); w.node_tree.nodes['Background'].inputs[1].default_value=.6
c=bpy.data.cameras.new('c'); c.lens=50; o=bpy.data.objects.new('c',c); S.collection.objects.link(o); back=Vector((0,-math.cos(math.radians(44)),math.sin(math.radians(44)))); o.location=Vector((0,0,-.25))+back*20.5; o.rotation_euler=back.to_track_quat('Z','Y').to_euler(); S.camera=o
r=S.render; r.engine='CYCLES'; r.resolution_x,r.resolution_y,r.resolution_percentage=1920,1080,int(pct); r.filepath=out; p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices()
for q in p.devices: q.use=q.type=='OPTIX'
S.cycles.device='GPU'; S.cycles.samples=int(spp); S.cycles.use_denoising=True; S.cycles.denoiser='OPENIMAGEDENOISE'; S.view_settings.view_transform='AgX'; S.view_settings.look='AgX - Medium High Contrast'; S.view_settings.exposure=.15; bpy.ops.render.render(write_still=True)

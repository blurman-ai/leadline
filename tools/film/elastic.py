# The elastic sheet between four charted points: the shot the author accepted, in the look of the films. Two states of one mesh, side by side.
# blender -b -P elastic.py -- sheet.npz OUT PERCENT SAMPLES [key=value ...]   keys of SHEET in style.py, for trying cameras; move=0..1 draws the right model on its way
import bpy,sys,os,math,json,ast,numpy as np; from mathutils import Vector; from bpy_extras.object_utils import world_to_camera_view as project
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from style import C as COL,DEPTH,SHEET,FT
from pathlib import Path
d,out,pct,spp,*more=sys.argv[sys.argv.index('--')+1:]
options = dict(m.split('=',1) for m in more)
sequence = options.pop('sequence', None)
movement = options.pop('movement', None)
K={**SHEET,**{k:ast.literal_eval(v) for k,v in options.items()}}
D=np.load(d); FX=D['fix']; S=bpy.context.scene
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
def lin(h): c=[int(h[i:i+2],16)/255 for i in(1,3,5)]; return tuple(((v+.055)/1.055)**2.4 if v>.04045 else v/12.92 for v in c)+(1,)
def mat(n,h=None,e=0,r=.5):
    m=bpy.data.materials.new(n); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Roughness'].default_value=r; b.inputs['Specular IOR Level'].default_value=.2
    if h: b.inputs['Base Color'].default_value=lin(h); b.inputs['Emission Color'].default_value=lin(h); b.inputs['Emission Strength'].default_value=e
    return m
gold=mat('gold',COL['charted'],.4,.3); white=mat('line',COL['iso'],.15); thread=mat('grid',COL['shade'],0,.8); bed=mat('bed',r=.55); t=bed.node_tree; b=t.nodes['Principled BSDF']; a=t.nodes.new('ShaderNodeAttribute'); a.attribute_name='tone'; r=t.nodes.new('ShaderNodeValToRGB'); e=r.color_ramp.elements
while len(e)<len(DEPTH): e.new(.5)
for q,(p,c) in zip(e,DEPTH): q.position=p; q.color=lin(c)
t.links.new(a.outputs['Fac'],r.inputs[0]); t.links.new(r.outputs[0],b.inputs['Base Color'])
fold=D['fold'][1]-D['fold'][0]; R=math.radians(K['azimuth'])-math.atan2(fold[1],fold[0]); T=np.array([[math.cos(R),math.sin(R)],[-math.sin(R),math.cos(R)]]); mid=(FX[:,:2].min(0)+FX[:,:2].max(0))/2; low=FX[:,2].max()
def put(xy,z,side): p=np.c_[(xy-mid)*K['plan']@T,(low-z)*K['height']]; p[:,0]+=side*K['apart']; return p
def tube(paths,radius,m):
    cu=bpy.data.curves.new('line','CURVE'); cu.dimensions='3D'; cu.bevel_depth=radius; cu.bevel_resolution=3; cu.use_fill_caps=True
    for q in paths:
        s=cu.splines.new('POLY'); s.points.add(len(q)-1)
        for i,c in enumerate(q): s.points[i].co=(*c,1)
    cu.materials.append(m); S.collection.objects.link(bpy.data.objects.new('line',cu))
def cross(P,F,v): # where the plane v=0 cuts the mesh, face by face
    for f,q in zip(F,v[F]+1e-7):
        c=[P[f[i]]+(P[f[j]]-P[f[i]])*q[i]/(q[i]-q[j]) for i,j in((0,1),(1,2),(2,0)) if (q[i]>0)!=(q[j]>0)]
        if len(c)==2: yield [p+[0,0,K['lift']] for p in c]
def draw_sheet(data, side, k):
    # A sequence supplies full solved meshes. The static two-state illustration also
    # uses the flat depth field of the same film fixture.
    before = set(S.objects)
    XY, F = data['xy'], data['F']
    z=(1-k)*data['flat']+k*data['sheet']; P=put(XY,z,side); me=bpy.data.meshes.new('sheet'); me.from_pydata(P.tolist(),[],F.tolist()); me.attributes.new('tone','FLOAT','POINT').data.foreach_set('value',(z/K['deep']).astype('f4'))
    g=(1-k)*data['flat_slope'][:,None,:]+k*data['sheet_slope'][F]; n=np.concatenate([(g@T)*K['height']/K['plan'],np.ones(g.shape[:2]+(1,))],-1); n/=np.linalg.norm(n,axis=-1,keepdims=True)
    me.polygons.foreach_set('use_smooth',[True]*len(F)); me.normals_split_custom_set(n.reshape(-1,3).tolist()); me.materials.append(bed); o=bpy.data.objects.new('sheet',me); S.collection.objects.link(o)
    if K['grid']: tube([q for i in(0,1) for l in np.linspace(XY[:,i].min(),XY[:,i].max(),K['grid']+1)[1:-1] for q in cross(P,F,XY[:,i]-l)],K['grid_width'],thread)
    if K['ridge']: n=np.array([-fold[1],fold[0]])/np.hypot(*fold[:2]); tube(list(cross(P,F,(XY-data['fold'][0,:2])@n)),K['ridge'],white)
    return set(S.objects) - before


shown=[]
for side,k in((-1,0.),(1,K['move'])):
    if side == -1 or (sequence is None and movement is None):
        draw_sheet(D, side, k)
    G=put(FX[:,:2],FX[:,2],side)
    for p in G: bpy.ops.mesh.primitive_uv_sphere_add(radius=K['dot'],location=p,segments=48,ring_count=24); q=bpy.context.object; q.data.materials.append(gold); q.visible_shadow=False; bpy.ops.object.shade_smooth()
    if K['post']: tube([[p,(p[0],p[1],-K['floor'])] for p in G],K['post'],gold)
    shown+=[(p,v/FT) for p,v in zip(G,FX[:,2])]
bpy.ops.mesh.primitive_plane_add(size=400,location=(0,0,-K['floor'])); bpy.context.object.data.materials.append(mat('table',COL['table'],0,.7))
def sky(az,el): a,e=math.radians(az),math.radians(el); return Vector((math.sin(a)*math.cos(e),math.cos(a)*math.cos(e),math.sin(e)))
L=bpy.data.lights.new('sun','SUN'); L.energy=K['sun'][2]; L.angle=math.radians(3); L.color=(1,.93,.82); o=bpy.data.objects.new('sun',L); S.collection.objects.link(o); o.rotation_euler=sky(*K['sun'][:2]).to_track_quat('Z','Y').to_euler()
w=bpy.data.worlds.new('w'); S.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.55,.72,1,1); w.node_tree.nodes['Background'].inputs[1].default_value=K['sky']
c=bpy.data.cameras.new('c'); c.lens=K['lens']; o=bpy.data.objects.new('c',c); S.collection.objects.link(o); back=sky(180,K['elevation']); o.location=Vector((0,0,K['aim']))+back*K['distance']; o.rotation_euler=back.to_track_quat('Z','Y').to_euler(); S.camera=o
r=S.render; r.engine='CYCLES'; r.resolution_x,r.resolution_y,r.resolution_percentage=1920,1080,int(pct); r.filepath=out; bpy.context.view_layer.update()
px=[(*project(S,o,Vector(p)),v) for p,v in shown]; json.dump(dict(soundings=[[round(x*1920,1),round((1-y)*1080,1),round(v,1)] for x,y,_,v in px],labels=[],mark={}),open(os.path.splitext(out)[0]+'.json','w'))
p=bpy.context.preferences.addons['cycles'].preferences; p.compute_device_type='OPTIX'; p.get_devices()
for q in p.devices: q.use=q.type=='OPTIX'
S.cycles.device='GPU'; S.cycles.samples=int(spp); S.cycles.use_denoising=True; S.cycles.denoiser='OPENIMAGEDENOISE'; S.view_settings.view_transform='AgX'; S.view_settings.look='AgX - Medium High Contrast'; S.view_settings.exposure=.15
if sequence is None and movement is None:
    bpy.ops.render.render(write_still=True)
else:
    assert K['move'] == 1.0, 'The sequence uses the solved surfaces'
    # The left panel stays on the approved card. Render the moving panel with
    # padding for the compositor while retaining its original image coordinates.
    r.use_border = True
    r.use_crop_to_border = False
    r.border_min_x, r.border_max_x = .49, 1.0
    r.border_min_y, r.border_max_y = .06, .85
    states = json.loads(Path(movement or sequence).read_text())
    for value, image in states:
        target = Path(image)
        if target.is_file():
            continue
        if movement:
            moving = draw_sheet(D, 1, float(value))
        else:
            with np.load(value) as state:
                if not np.array_equal(state['fix'], FX):
                    raise ValueError(f'Changed fixture soundings in {value}')
                moving = draw_sheet(state, 1, 1.0)
        temp = target.with_suffix('.part.png')
        r.filepath = str(temp)
        bpy.ops.render.render(write_still=True)
        temp.replace(target)
        for old in moving:
            data = old.data
            bpy.data.objects.remove(old, do_unlink=True)
            if isinstance(data, bpy.types.Mesh):
                bpy.data.meshes.remove(data)
            else:
                bpy.data.curves.remove(data)

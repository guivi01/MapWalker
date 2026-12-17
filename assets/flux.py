"""Build Flux in Blender. Run with blender --background --factory-startup --python assets/flux.py."""
import bpy, bmesh
from math import pi, sin, cos
from pathlib import Path
from mathutils import Vector

folder = Path(__file__).resolve().parent
if not bpy.app.background:
    raise RuntimeError("Use a fresh background Blender process to generate Flux.")
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_end = 24
scene.unit_settings.system = 'METRIC'
bpy.context.preferences.filepaths.save_version = 0
coat = 0x1d1e22
panel = 0x2b2c31
edge = 0x52545a
black = 0x101114
boot = 0x212124
skin = 0xb66d4d
gold = 0xffcf87
lens = 0x080a0e
mats = {}
joints = []

# Design coordinates in metres: lateral, forward, up.
def pos(p):
    return Vector((p[0], -p[1], p[2]))

def joint(name, centre, parent=None):
    o = bpy.data.objects.new(name, None)
    scene.collection.objects.link(o)
    o.empty_display_type = 'PLAIN_AXES'
    o.empty_display_size = .04
    if parent is not None:
        o.parent = joints[parent][0]
        o.location = pos(centre) - pos(joints[parent][1])
    else:
        o.location = pos(centre)
    o["flux_index"]=len(joints)
    o["flux_rest"]=list(pos(centre))
    joints.append((o, centre))

joint('Pelvis', (0,0,.99))
joint('Head', (0,0,1.64), 0)
for name,x,y,z,parent in [('Hip',.112,0,.99,0), ('Knee',.112,0,.55,2),
                           ('Ankle',.112,0,.11,4), ('Shoulder',.265,0,1.522,0),
                           ('Elbow',.313,-.035,1.185,8), ('Tail',.125,0,1.065,0)]:
    for k,s in enumerate((-1,1)):
        joint(name+('.L' if k==0 else '.R'),(s*x,y,z),parent+k if parent else 0)

def mesh(name,j,col,verts,faces):
    if j==1:
        verts=[(.86*x,.88*y,1.64+.87*(z-1.64)) for x,y,z in verts]
    data=bpy.data.meshes.new(name)
    pivot=pos(joints[j][1])
    data.from_pydata([pos(v)-pivot for v in verts],[],faces)
    bm=bmesh.new()
    bm.from_mesh(data)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(data)
    bm.free()
    if name=='Pleated trench coat' or len(verts)>16:
        for face in data.polygons:
            face.use_smooth=len(face.vertices)==4
    data.update()
    obj=bpy.data.objects.new(name,data)
    scene.collection.objects.link(obj)
    obj.parent=joints[j][0]
    if col not in mats:
        m=bpy.data.materials.new(f'Flux {col:06X}')
        m.diffuse_color=tuple((((col>>i)&255)/255)**2.2 for i in (16,8,0))+(1,)
        m.roughness=.23 if col in (lens,boot) else .68
        mats[col]=m
    data.materials.append(mats[col])

def loft(name,j,col,rows,n=20):
    vs=[]; fs=[]
    for x,y,z,w,d in rows:
        for i in range(n):
            a=2*pi*(i+.5)/n
            vs.append((x+w*sin(a), y+d*cos(a),z))
    for k in range(len(rows)-1):
        for i in range(n):
            a=k*n+i; b=k*n+(i+1)%n
            fs.append((a,b,b+n,a+n))
    fs.extend([tuple(range(n)),tuple(range(len(vs)-n,len(vs)))])
    mesh(name,j,col,vs,fs)

def patch(name,j,col,vs,depth=.009):
    n=len(vs)
    fs=[tuple(range(n)),tuple(range(n,2*n))]
    for i in range(n):
        k=(i+1)%n
        fs.append((i,k,k+n,i+n))
    mesh(name,j,col,vs+[(x,y-depth,z) for x,y,z in vs],fs)

def band(name,j,col,x,y,z,w,h,depth=.012):
    patch(name,j,col,[(x-w,y,z-h),(x+w,y,z-h),(x+w,y,z+h),(x-w,y,z+h)],depth)

loft('Fitted overcoat',0,coat,[(0,0,.925,.25,.153),(0,0,1.12,.199,.138),
    (0,0,1.43,.272,.168),(0,-.012,1.53,.29,.14),(0,0,1.598,.155,.109)],16)
loft('Roll neck',0,black,[(0,0,1.54,.142,.127),(0,0,1.596,.111,.106),(0,0,1.637,.1,.098)])
loft('Turned collar',0,panel,[(0,-.039,1.53,.166,.097),(0,-.054,1.626,.15,.104)])
loft('Neck',1,skin,[(0,0,1.55,.088,.078),(0,.018,1.77,.086,.086)])
loft('Utility belt',0,black,[(0,0,1.043,.234,.156),(0,0,1.11,.218,.151)])
band('Buckle',0,edge,0,.158,1.076,.052,.027)
band('Buckle inset',0,black,0,.162,1.076,.04,.017)
band('Buckle pin',0,edge,.019,.165,1.076,.006,.017)
patch('Knit shirt',0,black,[(-.105,.123,1.573),(0,.144,1.56),(.105,.123,1.573),
    (.102,.16,1.475),(0,.177,1.306),(-.102,.16,1.475)])
for z,d in [(1.17,.145),(1.26,.154),(1.35,.161)]:
    for side in (-1,1):
        band('Horn button',0,edge,.083*side,d,z,.009,.009)
patch('Back yoke',0,panel,[(-.237,-.079,1.534),(0,-.161,1.407),(.237,-.079,1.534),(0,-.156,1.578)])
for k,s in enumerate((-1,1)):
    patch('Notched lapel',0,panel,[(s*.018,.169,1.30),(s*.18,.136,1.464),
        (s*.139,.149,1.493),(s*.202,.109,1.542),(s*.108,.147,1.57)],.026)
    # Open, flared coat panels, each independently hinged at the waist.
    rows=[]
    segments=24
    for z,w,d,f,opening in [(1.09,.223,.145,0,.14),(.93,.263,.18,-.005,.24),
                             (.69,.285,.22,-.024,.49),(.435,.315,.244,-.045,.7),
                             (.206,.343,.26,-.066,.81)]:
        row=[]
        for i in range(segments+1):
            u=i/segments
            a=opening+(pi-opening)*u
            fold=(1.09-z)*(.018*sin(9*a)+.008*sin(15*a))
            row.append((s*((w+fold)*sin(a)+(.006 if i==segments else 0)),
                        f+(d+fold)*cos(a),z+(.038*(1-u) if z<.3 else 0)))
        rows.append(row)
    # Sew adjacent panels together along shared edges, with a dark inner lining.
    outer=sum(rows,[])
    inner=[(x*.976,y*.975,z) for x,y,z in outer]
    n=len(outer)
    stride=segments+1
    quads=[]
    for r in range(len(rows)-1):
        for i in range(segments):
            a=r*stride+i
            quads.append((a,a+1,a+1+stride,a+stride))
    boundary=list(range(stride))+list(range(2*stride-1,n,stride))
    boundary+=list(range(n-2,n-stride-1,-1))+list(range(n-2*stride,0,-stride))
    faces=quads+[tuple(n+i for i in reversed(q)) for q in quads]
    faces+=[(a,b,b+n,a+n) for a,b in zip(boundary,boundary[1:]+boundary[:1])]
    mesh('Pleated trench coat',12+k,coat,outer+inner,faces)
    x=s*.112
    loft('Trouser',2+k,black,[(x,0,.50,.081,.085),(x,.014,.62,.094,.097),
        (x,0,.862,.114,.121),(x,0,1.032,.109,.118)])
    loft('Trouser crease',4+k,black,[(x,0,.38,.086,.096),(x,.01,.51,.096,.104),(x,.012,.59,.091,.095)])
    loft('Boot shaft',4+k,boot,[(x,0,.076,.072,.087),(x,0,.22,.074,.083),(x,-.009,.39,.09,.103),(x,0,.55,.081,.087)])
    loft('Sole',6+k,black,[(x,.058,.009,.087,.175),(x,.058,.053,.09,.178)])
    loft('Boot',6+k,boot,[(x,.057,.051,.087,.171),(x,.061,.098,.084,.167),(x,0,.168,.071,.097)])
    loft('Sleeve',8+k,coat,[(s*.311,-.035,1.14,.078,.086),(s*.315,-.026,1.23,.091,.092),
         (s*.28,0,1.46,.105,.12),(s*.266,0,1.535,.096,.1),(s*.25,0,1.572,.057,.057)])
    loft('Lower sleeve',10+k,coat,[(s*.329,.051,.882,.058,.065),(s*.332,.027,.994,.078,.084),
        (s*.322,-.018,1.125,.082,.091),(s*.311,-.035,1.217,.068,.074)])
    loft('Cuff',10+k,panel,[(s*.33,.05,.91,.07,.074),(s*.33,.05,.939,.073,.077)])
    loft('Glove',10+k,black,[(s*.32,.077,.747,.04,.05),(s*.331,.079,.805,.061,.074),
        (s*.332,.06,.85,.058,.07),(s*.33,.045,.918,.047,.056)])
    loft('Thumb',10+k,boot,[(s*.30,.125,.79,.022,.03),(s*.302,.126,.861,.033,.033)])

loft('Face',1,skin,[(0,.062,1.649,.061,.071),(0,.04,1.684,.104,.11),
    (0,.017,1.761,.139,.144),(0,.007,1.864,.14,.142),(0,-.01,1.924,.109,.111),(0,-.022,1.955,.065,.064)],16)
loft('Nose',1,0xc77c58,[(0,.156,1.72,.024,.02),(0,.168,1.737,.028,.025),(0,.147,1.80,.017,.017)],7)
band('Mouth',1,0x64372e,0,.154,1.699,.034,.004)
# Close-cropped fade with a slightly irregular hairline.
loft('Fade',1,0x221d1c,[(0,-.065,1.735,.106,.109),(0,-.048,1.811,.143,.133),
    (0,-.036,1.876,.147,.155),(0,-.034,1.923,.128,.142)],28)
loft('Short black crop',1,0x171719,[(0,-.013,1.878,.144,.154),(0,-.018,1.894,.147,.164),
    (0,-.02,1.929,.135,.155),(0,-.021,1.96,.102,.121),(0,-.02,1.977,.045,.059)],32)
for i in range(32):
    a=2*pi*i/32
    x,y=.135*sin(a),.151*cos(a)-.017
    h=1.911+.007*sin(17*a)
    loft('Edge curls',1,[0x151517,0x101012,0x19191b][i%3],
         [(x,y,1.867+.004*sin(7*a)+.012*cos(a),.011,.012),(x,y,1.883,.017,.018),
          (x*.94,y*.95,h,.016,.018),(x*.83,y*.85,h+.021,.008,.009)],7)
loft('Trimmed beard',1,0x352622,[(0,.062,1.638,.056,.068),(0,.052,1.651,.08,.093),
     (0,.04,1.678,.109,.116),(0,.033,1.692,.116,.119)],24)
band('Bridge',1,black,0,.184,1.802,.028,.007)
for s in (-1,1):
    loft('Ear',1,skin,[(s*.133,0,1.722,.017,.029),(s*.142,0,1.78,.024,.033),(s*.136,0,1.811,.019,.024)],12)
    band('Stud',1,gold,s*.146,.02,1.73,.008,.008,.018)
    shape=[(.012,1.807),(.02,1.817),(.117,1.818),(.139,1.809),(.129,1.763),
           (.115,1.749),(.048,1.748),(.026,1.759)]
    def lens_shape(scale,depth):
        return [(s*(.075+(x-.075)*scale),depth-.32*x,1.784+(z-1.784)*scale) for x,z in shape]
    patch('Black acetate frame',1,black,lens_shape(1,.19),.013)
    patch('Smoked lens',1,lens,lens_shape(.84,.193),.005)
    patch('Sky reflection',1,0x394049,[(s*.033,.186,1.807),(s*.111,.161,1.808),
          (s*.096,.166,1.802),(s*.037,.185,1.799)],.002)
    band('Temple arm',1,black,s*.138,.15,1.801,.007,.008,.171)

# Joint hierarchy and a loop for inspecting the gait in Blender.
for frame in range(1,26,3):
    phase=(frame-1)*pi/12
    for k,s in enumerate((-1,1)):
        for index,angle in [(2,s*.48*sin(phase)),(4,-.12-.58*max(0,s*cos(phase))),
                            (6,.11),(8,-s*.39*sin(phase)),(10,.22),(12,-.21+s*.13*sin(phase-.6))]:
            o=joints[index+k][0]
            o.rotation_euler.x=angle
            o.keyframe_insert(data_path='rotation_euler',frame=frame)
scene.frame_set(1)
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        v=area.spaces.active
        v.shading.color_type='MATERIAL'
        v.overlay.show_overlays=False
        v.region_3d.view_location=(0,0,1)
        v.region_3d.view_distance=3
        v.region_3d.view_rotation=Vector((-.45,1,-.24)).to_track_quat('-Z','Y')
bpy.ops.wm.save_as_mainfile(filepath=str(folder/'Flux.blend'))

exec((folder/"export_flux.py").read_text())

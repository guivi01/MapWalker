"""Generate the rigged models and their looping actions in Blender 5.3."""
import bpy, bmesh, sys
from math import sin, cos, pi, atan2, acos, hypot
from mathutils import Vector, Quaternion
from pathlib import Path

if not bpy.app.background:
    raise RuntimeError('Run in a fresh background Blender process')
folder=Path(__file__).resolve().parent/'zombies'
folder.mkdir(exist_ok=True)
# Name, breadth, height, skin, jacket, trousers, accent, cycle lengths at 30 fps
cast=[
    ('Shiver',1.12,1.01,0x84957a,0xd26325,0x364350,0xffdb64,(42,21,45)),
    ('Haze',.83,.93,0xa6b7aa,0x348d8a,0x23605f,0xd1ede3,(32,16,27)),
    ('Chime',.94,1.08,0x9b978a,0x363644,0x292933,0xafe0dc,(48,24,54)),
    ('Shroud',.97,.97,0x989874,0x903244,0x303544,0xe95255,(34,15,30)),
    ('Murk',1.25,1.04,0x768765,0x67603e,0x35433a,0xe1a463,(52,27,48)),
    ('MunicipalPatrol',.96,.99,0x9fa983,0x238885,0x263940,0x64e9cb,(37,18,34)),
    ('MetropolitanResponse',1.14,1.055,0x7c9285,0x963747,0x392f44,0xff943b,(39,17,41)),
    ('RuralGuard',1.025,1.02,0xa2a084,0xbd8744,0x513b36,0xdf5a30,(45,23,39))]
dark=0x202027
socket=0x343332
bone=0xe5d6aa
rust=0x652933
steel=0x98a49d

# Coordinates are lateral, forward and up in metres.
def point(x,f,h):
    return Vector((x*width,-f,h*height))

def joint(name,parent,x,f,h):
    pivots[name]=point(x,f,h)
    parents[name]=parent

def loft(part,color,rows,n=12,rag=0):
    start=len(verts)
    for r,(x,f,h,w,d) in enumerate(rows):
        for i in range(n):
            a=2*pi*(i+.5)/n
            z=h+(rag*(sin(i*7.4)+.4*sin(i*15)) if r==0 else 0)
            verts.append(point(x+w*sin(a),f+d*cos(a),z))
            groups[part].append(len(verts)-1)
            colors.append(color)
    for j in range(len(rows)-1):
        for i in range(n):
            a=start+j*n+i
            b=start+j*n+(i+1)%n
            faces.append((a,b,b+n,a+n))
    faces.extend([tuple(range(start,start+n)),tuple(range(len(verts)-n,len(verts)))])

def box(part,color,x,f,h,w,d,t):
    loft(part,color,[(x,f,h-t,w*1.414,d*1.414),(x,f,h+t,w*1.414,d*1.414)],4)

def build():
    joint('Hips',None,0,0,.94)
    joint('Spine','Hips',0,0,.96)
    joint('Head','Spine',0,.014,1.54)
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        joint('Thigh'+suffix,'Hips',s*.105,0,.94)
        joint('Shin'+suffix,'Thigh'+suffix,s*.105,0,.52)
        joint('Foot'+suffix,'Shin'+suffix,s*.105,0,.10)
        joint('Arm'+suffix,'Spine',s*.245,0,1.43)
        joint('Forearm'+suffix,'Arm'+suffix,s*.245,0,1.11)
        joint('Hand'+suffix,'Forearm'+suffix,s*.245,0,.81)
    groups.update((j,[]) for j in pivots)
    loft('Hips',pants,[(0,0,.84,.2,.12),(0,0,.94,.217,.153),(0,0,1.04,.19,.14)])
    loft('Spine',shirt,[(0,0,.9,.228,.167),(0,0,1.05,.196,.152),(0,0,1.34,.245,.173),
        (0,0,1.45,.261,.135),(0,0,1.51,.135,.096)],18,.033)
    loft('Spine',skin,[(0,0,1.46,.08,.078),(0,.035,1.63,.074,.081)])
    loft('Head',skin,[(0,.069,1.54,.065,.075),(0,.052,1.596,.099,.108),
         (0,.027,1.676,.12,.138),(0,.014,1.76,.118,.131),(0,0,1.817,.075,.09)],16)
    loft('Head',0x6b7461,[(0,.155,1.618,.021,.019),(0,.169,1.638,.02,.021),(0,.154,1.683,.012,.01)],7)
    box('Head',socket,0,.16,1.592,.051,.006,.023)
    for t in (-2,-1,0,2):
        box('Head',bone,t*.017,.168,1.604,.007,.004,.008)
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        x=s*.105
        a=s*.245
        thigh,shin,foot,arm,fore,hand=[j+suffix for j in ('Thigh','Shin','Foot','Arm','Forearm','Hand')]
        loft(thigh,pants,[(x,0,.49,.079,.088),(x,0,.62,.092,.103),(x,0,.89,.11,.127),(x,0,.99,.098,.108)],12,.022)
        loft(shin,skin,[(x,0,.085,.055,.06),(x,0,.37,.075,.086),(x,0,.553,.08,.09)])
        end=.32 if (s<0)==(index%2==0) else .135
        loft(shin,pants,[(x,0,end,.081,.084),(x,0,.417,.086,.095),(x,0,.55,.08,.089)],12,.036)
        loft(foot,dark,[(x,.05,.011,.086,.166),(x,.056,.081,.087,.166),(x,0,.16,.074,.094)])
        loft(foot,0x535251,[(x,.054,.012,.089,.167),(x,.054,.035,.089,.169)])
        loft(arm,skin,[(a,0,1.075,.061,.069),(a,0,1.34,.073,.078),(a,0,1.47,.072,.081)])
        loft(arm,shirt,[(a,0,1.18 if index in (1,3) else 1.08,.079,.085),
            (a,0,1.36,.099,.104),(a,0,1.448,.088,.093),(a,0,1.493,.055,.065)],12,.035)
        loft(fore,skin,[(a,0,.783,.043,.046),(a,0,1.01,.064,.067),(a,0,1.15,.058,.058)])
        if index in (0,2,4) and s==1:
            loft(fore,shirt,[(a,0,.848,.059,.056),(a,0,1.04,.073,.078),(a,0,1.14,.066,.065)],10,.027)
        else:
            loft(fore,rust,[(a,0,.967,.063,.067),(a,0,1.018,.066,.069)],10,.018)
        loft(hand,skin,[(a,.018,.711,.046,.035),(a,0,.805,.048,.042),(a,0,.84,.044,.043)],8)
        for t in range(4):
            tip=.633+.01*abs(t-1)
            loft(hand,skin,[(a+(t-1.5)*.031,.049,tip,.009,.011),
                (a+(t-1.5)*.025,.017,.694,.012,.013),(a+(t-1.5)*.022,.016,.735,.012,.015)],6)
        box(hand,skin,a-s*.05,.033,.733,.015,.018,.035)
        box('Head',socket,s*.054,.152,1.68,.04,.013,.029)
        box('Head',0xffe69a,s*.052,.166,1.68,.015,.004,.009)
        box('Head',skin,s*.119,.024,1.652,.016,.023,.032)
        box('Head',rust,s*.081,.139,1.628,.009,.008,.021)
        if index==0:
            box('Spine',accent,s*.128,.132,1.287,.031,.022,.176)
        if index==4:
            box('Spine',pants,s*.132,.123,1.368,.036,.024,.122)
            box('Spine',accent,s*.132,.151,1.32,.019,.012,.018)
            loft(shin,0x292e23,[(x,0,.08,.085,.09),(x,0,.31,.095,.103)])
    # Silhouettes and personal effects.
    if index==0:
        loft('Head',accent,[(0,.019,1.744,.155,.188),(0,.019,1.767,.158,.191),
            (0,.014,1.772,.139,.152),(0,.014,1.857,.116,.134),(0,.014,1.892,.066,.082)])
        box('Head',0xe1a130,0,.015,1.871,.021,.104,.024)
        for z in (1.062,1.183):
            loft('Spine',accent,[(0,0,z,.229,.17),(0,0,z+.039,.23,.172)])
        box('Spine',dark,-.123,.166,1.337,.038,.02,.062)
        box('Spine',steel,-.123,.187,1.365,.028,.004,.012)
    elif index==1:
        loft('Head',dark,[(0,-.048,1.574,.134,.097),(0,-.021,1.735,.14,.14),
            (0,.016,1.793,.13,.141),(0,.012,1.848,.081,.085)],14,.027)
        loft('Head',dark,[(-.105,.062,1.485,.043,.037),(-.124,.057,1.71,.046,.084),(-.081,.051,1.808,.06,.075)],9,.03)
        box('Head',accent,0,.157,1.581,.088,.023,.032)
        box('Spine',accent,.105,.162,1.33,.055,.01,.038)
        box('Spine',rust,.105,.176,1.33,.012,.005,.026)
        box('Spine',rust,.105,.176,1.33,.032,.005,.01)
    elif index==2:
        loft('Spine',bone,[(0,.151,1.21,.02,.017),(0,.143,1.465,.114,.029)],8)
        loft('Spine',rust,[(0,.191,1.03,.008,.01),(0,.19,1.085,.043,.013),(0,.174,1.46,.023,.018)])
        loft('Head',0xc2c1aa,[(0,-.043,1.67,.129,.091),(0,-.027,1.749,.135,.134),
             (0,.003,1.823,.11,.127),(-.028,.002,1.862,.063,.082)])
        for s in (-1,1):
            box('Head',dark,s*.056,.17,1.666,.046,.006,.005)
    elif index==3:
        loft('Head',accent,[(0,.01,1.775,.048,.156),(0,.014,1.902,.031,.129),(0,.032,1.966,.014,.086)],10)
        loft('Spine',dark,[(0,0,1.449,.165,.139),(0,0,1.541,.15,.143)])
        box('Spine',dark,0,.166,1.22,.037,.015,.251)
        for t in range(5):
            box('Spine',steel,.069,.171,1.146+t*.063,.012,.009,.012)
        for s in (-1,1):
            box('Head',accent,s*.13,.03,1.609,.012,.014,.023)
    elif index==4:
        loft('Spine',pants,[(0,0,.92,.23,.167),(0,0,1.117,.215,.166),(0,0,1.31,.249,.178)])
        box('Spine',0x465849,0,.176,1.207,.086,.016,.064)
        loft('Head',0x372e29,[(0,.105,1.451,.051,.069),(0,.067,1.565,.115,.127),(0,.032,1.61,.123,.132)],12,.028)
        loft('Head',0x736039,[(0,.018,1.743,.144,.161),(0,.013,1.851,.131,.14),(0,.006,1.883,.06,.07)])
        box('Head',0x52432d,0,.155,1.752,.126,.093,.012)

    if officer:
        # Keep the original boot and equipment contact envelope for all 16 clips.
        # Decorative layers must not lift the hips when crawling or falling.
        for s,side in [(-1,'.L'),(1,'.R')]:
            loft('Shin'+side,dark,[(s*.105,0,.08,.084,.088),(s*.105,0,.24,.09,.103)],10,.018)
        for key,indices in groups.items():
            contacts[key]=[verts[j] for j in indices]
        # Support points on the headgear, rear harness and front pockets, in
        # unscaled rig coordinates. These points are never exported as geometry.
        if name=='MunicipalPatrol':
            contacts['Head'].extend(point(.13098021,.25498747,z) for z in (1.714,1.740))
            contacts['Spine'].extend(point(s*.0997992,-.2029997,1.2672) for s in (-1,1))
        else:
            for s in (-1,1):
                for x in (.09200559,.16599441):
                    contacts['Spine'].extend(point(s*x,.21399879,z) for z in (1.153,1.203))
            if name=='MetropolitanResponse':
                contacts['Head'].append(point(-.1890016,.112780495,1.784))
                contacts['Spine'].append(point(.1627992,-.2029997,1.2672))
            else:
                contacts['Head'].extend([point(-.20696874,-.14199622,1.935),
                                         point(-.20596889,-.13999668,1.723)])
        uniform()

def uniform():
    # The three fictional districts use a skyline, a beacon and a mountain.
    patrol=name=='MunicipalPatrol'
    metro=name=='MetropolitanResponse'
    shell=0x183e45 if patrol else 0x332337 if metro else 0x49352e
    trim=0xfaedcf if patrol else 0xffc59a if metro else 0xf9dea1
    loft('Hips',dark,[(0,0,.925,.237,.178),(0,0,1.015,.231,.175)],18)
    box('Hips',steel,0,.179,.968,.043,.008,.027)
    box('Hips',shell,0,.19,.968,.024,.005,.014)
    for s,side in [(-1,'.L'),(1,'.R')]:
        a=s*.245
        box('Hips',shell,s*.206,.055,.94,.054,.07,.084)
        box('Hips',dark,s*.206,.128,.965,.056,.012,.036)
        box('Hips',steel,s*.206,.142,.953,.009,.004,.009)
        loft('Arm'+side,shell,[(a,0,1.30,.103,.108),(a,0,1.395,.104,.108),
                              (a,0,1.49,.082,.084),(a,0,1.508,.051,.063)],10)
        loft('Arm'+side,accent,[(a,0,1.318,.107,.112),(a,0,1.344,.107,.112)],10)
        box('Arm'+side,trim,a,.108,1.402,.023,.005,.012)
        # Broad harness straps follow the chest, with inset fasteners.
        for f in (-1,1):
            loft('Spine',shell,[(s*.12,f*.136,1.05,.032,.023),
                                (s*.12,f*.156,1.346,.037,.028),
                                (s*.12,f*.104,1.462,.036,.028),
                                (s*.12,0,1.503,.036,.043)],8)
            box('Spine',steel,s*.12,f*.18,1.291,.031,.008,.017)
            box('Spine',dark,s*.12,f*.19,1.291,.018,.003,.009)
        box('Spine',shell,s*.09,.166,1.137,.076,.034,.065)
        box('Spine',accent,s*.09,.204,1.17,.064,.008,.009)
    for i in range(3):
        box('Arm.L',rust,-.244+i*.022,.086,1.248-i*.011,.008,.007,.046-i*.009)

    if patrol:
        # Turquoise street jacket, ribbed watch cap and a one-sided radio.
        loft('Head',shell,[(0,.01,1.732,.141,.16),(0,.008,1.811,.143,.16),
                          (0,0,1.86,.115,.118),(0,0,1.884,.048,.06)],16)
        loft('Head',accent,[(0,.01,1.737,.149,.17),(0,.01,1.786,.149,.17)],16)
        box('Head',shell,0,.18,1.76,.036,.005,.022)
        box('Head',trim,0,.187,1.76,.02,.003,.007)
        box('Head',shell,0,.172,1.727,.131,.083,.013)
        box('Head',dark,.138,.012,1.66,.025,.044,.06)
        box('Head',accent,.161,.012,1.66,.006,.027,.032)
        box('Spine',dark,-.16,.138,1.399,.039,.033,.062)
        box('Spine',dark,-.174,.142,1.49,.007,.007,.048)
        for i in range(3):
            box('Spine',steel,-.16,.174,1.398+i*.013,.026,.004,.003)
    elif metro:
        # Plum impact armour and a rescue helmet with a raised amber visor.
        loft('Head',shell,[(0,0,1.718,.149,.168),(0,.006,1.809,.156,.175),
                           (0,0,1.862,.124,.134),(0,0,1.884,.07,.089)],12)
        loft('Head',0xc14d39,[(0,.006,1.783,.157,.179),(0,0,1.846,.149,.154),
                               (0,0,1.889,.081,.095)],12)
        box('Head',dark,0,.173,1.753,.118,.019,.036)
        box('Head',accent,0,.194,1.753,.108,.005,.024)
        box('Head',trim,-.054,.201,1.768,.04,.002,.004)
        for s in (-1,1):
            box('Head',shell,s*.132,0,1.688,.031,.082,.074)
            box('Head',accent,s*.164,0,1.694,.006,.046,.014)
        for i in range(3):
            box('Spine',shell,0,.164,1.196+i*.042,.137,.022,.018)
    else:
        # Ochre field coat, rust scarf and a soft, round, wide-brimmed hat.
        loft('Head',shell,[(0,.014,1.731,.142,.162),(0,.005,1.825,.131,.139),
                           (0,0,1.867,.089,.102)],14)
        loft('Head',accent,[(0,.012,1.748,.145,.166),(0,.008,1.781,.14,.159)],14)
        loft('Head',0x775334,[(0,.012,1.721,.221,.209),(0,.012,1.735,.225,.212),
                               (0,.01,1.752,.143,.161)],18)
        loft('Spine',accent,[(0,.003,1.444,.138,.133),(0,.022,1.495,.179,.138),
                             (0,.038,1.544,.132,.113)],14)
        loft('Spine',0xa8442e,[(.176,.145,1.162,.041,.019),(.163,.153,1.357,.046,.024),
                                (.084,.112,1.502,.054,.029)],8,.025)

    # Raised emblems on both sides, readable without textures or real insignia.
    for f in (-1,1):
        box('Spine',shell,0,f*.178,1.37,.09,.014,.076)
        if patrol:
            for i,h in enumerate((.030,.052,.018)):
                box('Spine',trim,(i-1)*.039,f*.198,1.323+h,.013,.005,h)
        elif metro:
            for i in range(3):
                box('Spine',accent,0,f*.198,1.332+.036*i,.024+i*.018,.005,.011)
        else:
            for s in (-1,1):
                loft('Spine',trim,[(s*.053,f*.198,1.335,.016,.006),
                                   (0,f*.198,1.414,.016,.006)],6)
            box('Spine',accent,0,f*.199,1.342,.012,.005,.012)

def rig_model():
    arm=bpy.data.armatures.new(name)
    rig=bpy.data.objects.new(name,arm)
    scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    for key,p in pivots.items():
        b=arm.edit_bones.new(key)
        b.head=p
        b.tail=p+Vector((0,.09,0))
        if parents[key]:
            b.parent=arm.edit_bones[parents[key]]
    bpy.ops.object.mode_set(mode='OBJECT')
    mesh=bpy.data.meshes.new(name+' body')
    mesh.from_pydata(verts,[],faces)
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    mesh.uv_layers.new(name='UVMap')
    attr=mesh.color_attributes.new(name='Pigment',type='FLOAT_COLOR',domain='POINT')
    for v,c in zip(attr.data,colors):
        v.color_srgb=tuple(((c>>i)&255)/255 for i in (16,8,0))+(1,)
    mat=bpy.data.materials.new('Pigment')
    mat.use_nodes=True
    node=mat.node_tree.nodes.new('ShaderNodeVertexColor')
    node.layer_name='Pigment'
    mat.node_tree.links.new(node.outputs['Color'],mat.node_tree.nodes['Principled BSDF'].inputs['Base Color'])
    mesh.materials.append(mat)
    obj=bpy.data.objects.new(name+' body',mesh)
    scene.collection.objects.link(obj)
    obj.parent=rig
    for key,indices in groups.items():
        obj.vertex_groups.new(name=key).add(indices,1,'REPLACE')
    obj.modifiers.new('Pose','ARMATURE').object=rig
    return rig

def rot(key,pitch,roll=0,twist=0):
    q=Quaternion((0,0,1),twist) @ Quaternion((0,1,0),roll) @ Quaternion((1,0,0),pitch)
    pose[key].rotation_quaternion=q

def solve(fwd,down,a,b):
    length=max(abs(a-b)+.001,min(a+b-.0001,hypot(fwd,down)))
    angle=atan2(fwd,down)
    shoulder=acos((a*a+length*length-b*b)/(2*a*length))
    bend=acos((length*length-a*a-b*b)/(2*a*b))
    return angle,shoulder,bend

def upright(t,run):
    # Stagger, skitter, stiff shuffle, lunging sprint, heavy stomp.
    p=2*pi*t
    i=profile
    beat=p+([.26,-.08,.19,-.17,.12] if run else [.47,-.14,.28,-.21,.18])[i]*sin(p)
    lean=([.39,.54,.24,.62,.48] if run else [.28,.39,.14,.32,.35])[i]
    rock=[.11,.047,.03,.09,.136][i]*sin(beat)
    jolt=[.8*max(0,sin(p)),sin(3*p)*.4,sin(2*p),sin(p+.9),-cos(2*p)][i]
    if officer:
        beat+=[.21*sin(2*p),.12*sin(p),-.31*sin(p)][index-5]
        rock+=[.06*sin(p),-.05*sin(p),.04*cos(p)][index-5]
        lean+=[-.05,.07,-.09][index-5]
    lean+=.06*jolt
    drop=([.109,.103,.069,.125,.129] if run else [.072,.052,.033,.076,.106])[i]
    bob=drop+(.039 if run else -.019)*cos(2*beat)
    if i==0: bob+=.046*max(0,sin(p))
    # Keep the feet at constant ground speed while the upper body lurches.
    transfer=-.032*cos(p-pi*(.335 if run else .585))
    pose['Hips'].location=point(rock*.35+transfer,0,-bob)
    rot('Spine',lean,rock,-.12*sin(beat)*[1,1.4,.4,1.8,1.25][i])
    rot('Head',-.6*lean+.07*jolt,[.24,-.18,.31,-.09,.06][i]-rock,.11*sin(p+i))
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        step=(t+(.5 if s>0 else 0))%1
        stance=.335 if run else .585
        u=max(0,(step-stance)/(1-stance))
        arc=sin(pi*u)
        reach=([.349,.332,.292,.356,.318] if run else [.268,.246,.181,.282,.218])[i]
        lift=([.297,.33,.173,.364,.255] if run else [.106,.128,.052,.155,.094])[i]
        if i==0 and s<0:
            reach*=.69
            lift*=.36
        fwd=reach*(1-2*step/stance+2*u*u*(3-2*u)/stance)
        if run:
            fwd-=.095*arc
        heel=.16*(1-smooth(step,0,stance*.32))
        toe=smooth(step,.65*stance,stance)*(.47 if run else .26)
        pitch=heel-toe*(1-u)-arc*(.42 if run else .18)+.16*u*u
        rise=lift*arc*(1+.36*cos(pi*u))+max(.1*sin(pitch),-.202*sin(pitch))
        angle,knee,bend=solve(fwd,.84-bob-rise,.42,.42)
        rot('Thigh'+suffix,-angle-knee)
        rot('Shin'+suffix,bend)
        rot('Foot'+suffix,angle+knee-bend-pitch)
        swing=s*cos(beat-.55)
        if i==0:
            arm,elbow=(.07+.13*swing,.12) if s<0 else (.8+.34*swing,.43)
        elif i==1:
            arm,elbow=.46+.54*sin(beat+s*1.35),.79+.28*sin(beat+s)
        elif i==2:
            arm,elbow=1.17+.09*swing+.09*s,.13+.08*swing
        elif i==3:
            arm,elbow=.45+.71*swing,.6+.29*sin(beat+s)
        else:
            arm,elbow=.12+.42*swing,.32+.16*swing
        if name=='MunicipalPatrol':
            arm,elbow=(.99+.25*swing,.24) if s<0 else (.08+.38*swing,.59)
        elif name=='MetropolitanResponse':
            arm,elbow=.48+.46*swing,.95+.2*sin(beat+s)
        elif name=='RuralGuard':
            arm,elbow=(.26+.33*swing,.21) if s<0 else (.84+.58*swing,.41)
        if run:
            arm+=[.31,.45,.24,.52,.42][i]*swing-.28
            elbow+=[.28,.25,.19,.42,.46][i]
        rot('Arm'+suffix,-arm-lean,-s*(.14+.065*sin(beat+s)))
        rot('Forearm'+suffix,-elbow)
        rot('Hand'+suffix,.39+.24*cos(beat+s-.58),s*.08*sin(beat-.6))

def crawl(t):
    i=profile
    p=2*pi*t
    # Each crawl uses a different base of support, hand spacing and pull timing.
    beat=p+[.38*sin(p),.12*sin(2*p),.5*sin(2*p),-.21*cos(p),.3*cos(2*p)][i]
    hip=[.295,.4,.205,.355,.268][i]+.023*cos(2*beat)
    lean=[1.12,1.245,1.32,1.19,1.09][i]+.064*sin(2*beat+i)
    sway=[.063,.038,.018,.054,.084][i]*sin(beat)
    pose['Hips'].location=point(sway,0,hip-.94)
    rot('Spine',lean,.04*sin(beat),-.12*sin(beat))
    rot('Head',-.84*lean+.11*cos(beat+i),-.14*sin(beat),.14*sin(beat+i))
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        wave=s*cos(beat)
        # Swing forward off the ground, pull backward on a planted palm.
        lift=max(0,-s*sin(beat))
        if i==2:
            wave=cos(2*beat+s*.29)
            lift=max(0,-sin(2*beat+s*.29))
        if i==0 and s<0:
            wave*=.44
            lift*=.3
        stride=[.179,.22,.138,.263,.174][i]
        if officer:
            stride*=(1.0+s*.23, .83, 1.15-s*.18)[index-5]
            lift*=(.88, .72, 1.24)[index-5]
        down=hip+.02+.47*cos(lean)-.044-lift*[.08,.119,.052,.148,.076][i]
        # Arms brace on the palms with elbows flexing behind the wrists.
        angle,a,b=solve(.077+stride*wave,down,.32,.3)
        rot('Arm'+suffix,-lean-angle+a,-s*[.19,.11,.235,.16,.28][i])
        rot('Forearm'+suffix,-b)
        rot('Hand'+suffix,-pi/2+angle-a+b+.22*lift)
        # A folded knee supports the pelvis while the opposite hand reaches.
        drag=(i==0 and s<0) or i==2
        spread=.08 if drag else .32+.24*wave
        knee=.092+(.012 if drag else .093)*max(0,s*sin(beat))
        thigh=acos(max(-1,min(1,(hip-knee)/(.42*cos(spread)))))
        rot('Thigh'+suffix,thigh,-s*spread)
        shin=acos((knee-.103)/(.42*cos(spread)))
        rot('Shin'+suffix,shin-thigh)
        rot('Foot'+suffix,pi-.395-shin)

# Attacks use a one-second timeline. Frame 14 is the damage event in game.
attacks=('Swipe','Slam','Bite','Rake','Snap')
def smooth(frame,start,end):
    u=max(0,min(1,(frame-start)/(end-start)))
    return u*u*(3-2*u)

def officer_arms(mode,s,lead,load,hit,follow,arm,elbow):
    # Poses are shoulder elevation, elbow bend, abduction and axial turn.
    # Each pair has a wind-up, contact pose and follow-through for the two arms.
    key=(name,mode)
    poses={
        # Local: left backhand, diagonal hammer, collar snatch.
        ('MunicipalPatrol','Swipe'):(
            ((1.1,1.54,.12,-.85),(1.52,.19,.25,.12),(1.18,.32,.73,.86)),
            ((.4,.57,.34,.22),(.16,.46,.45,.52),(.05,.38,.31,.18))),
        ('MunicipalPatrol','Slam'):(
            ((2.64,.79,.44,.41),(1.28,.11,.18,-.21),(.44,.29,.30,-.64)),
            ((.92,.94,.25,-.14),(1.24,.34,.38,.1),(.66,.61,.4,.23))),
        ('MunicipalPatrol','Bite'):(
            ((.75,.92,.56,.63),(1.4,.37,.17,-.17),(1.02,1.04,.18,-.28)),
            ((.25,.51,.19,.26),(.91,.86,.15,-.28),(.51,.98,.15,-.37))),
        # Nacional: compact elbow hook, double-arm shove, high clinch.
        ('MetropolitanResponse','Swipe'):(
            ((.51,1.7,.88,.86),(1.57,.79,.42,-.14),(1.12,1.33,.32,-.89)),
            ((1.07,.95,.12,-.22),(.48,1.23,.16,-.26),(.69,.85,.23,.04))),
        ('MetropolitanResponse','Slam'):(
            ((.24,1.68,.49,.12),(1.55,.11,.19,-.06),(1.42,.43,.21,.12)),)*2,
        ('MetropolitanResponse','Bite'):(
            ((1.83,.81,.64,.33),(1.26,.54,.22,-.26),(.82,1.35,.16,-.31)),)*2,
        # Civil: low scooping slash, delayed two-fist chop, twisting side bite.
        ('RuralGuard','Swipe'):(
            ((-.36,.31,.31,.57),(1.24,.38,.23,.04),(1.93,.68,.28,-.47)),
            ((1.04,.55,.3,.2),(.12,.64,.52,.58),(-.19,.28,.39,.31))),
        ('RuralGuard','Slam'):(
            ((2.92,.44,.17,-.1),(1.18,.19,.22,-.11),(.25,.31,.22,.13)),
            ((2.33,.68,.41,.29),(1.57,.24,.26,-.18),(.48,.26,.35,-.35))),
        ('RuralGuard','Bite'):(
            ((1.38,.77,.31,-.25),(1.57,.26,.29,.12),(1.18,.95,.24,-.22)),
            ((-.22,.19,.73,.58),(.23,.5,.83,.74),(.47,.68,.54,.42)))}
    start,impact,end=poses[key][int(s!=lead)]
    rest=(arm,elbow,.16,0)
    # Blend through contact rather than adding two full poses at the peak.
    v=[(1-load)*a+load*b for a,b in zip(rest,start)]
    v=[(1-hit)*a+hit*b for a,b in zip(v,impact)]
    v=[(1-follow)*a+follow*b for a,b in zip(v,end)]
    return v[0],v[1],v[2],s*v[3]

def strike(mode,f):
    i=profile
    # Shiver favours his good arm, Haze darts, Chime holds a rigid reach,
    # Shroud twists into a fast hook, and Murk throws his weight forward.
    lead=[1,-1,1,-1,1][i]
    power=[1.03,.91,.86,1.14,1.22][i]
    prep=[8,10,7,11,8][i]
    bias=[.18,-.12,.24,-.08,.05][i]
    if officer:
        lead,prep,power,bias=((-1,9,1.06,-.22),(1,11,1.19,.04),(-1,7,1.12,.18))[index-5]
    load=smooth(f,0,prep)*(1-smooth(f,prep,14))
    hit=smooth(f,prep,14)*(1-smooth(f,15,[25,22,27,23,28][i]))
    follow=smooth(f,14,18)*(1-smooth(f,18,30))
    effort=power*(.45*load+hit+.35*follow)
    if mode in ('Rake','Snap'):
        crawl_strike(mode,lead,load,hit,follow,effort,bias)
        return
    swipe=mode=='Swipe'
    slam=mode=='Slam'
    bite=mode=='Bite'
    lead=lead if swipe else -lead
    lean=[.29,.39,.14,.32,.35][i]-.23*load
    lean+=(.28 if swipe else .45 if slam else .74)*hit+.19*follow
    twist=lead*(.46*load-.51*hit-.62*follow) if swipe else lead*(.14*load-.12*hit)
    roll=lead*(.08*load-.11*hit)*power
    drop=[.09,.077,.058,.08,.12][i]+(.07 if not slam else -.025)*load+.065*hit+.046*follow
    if officer:
        if name=='MunicipalPatrol':
            twist+=lead*(.45*hit-.63*load+.5*follow) if swipe else .34*(load-hit)
        elif name=='MetropolitanResponse':
            lean+=.18*load-.15*hit if slam else .12*hit
            drop+=.07*load
        else:
            roll+=.26*(hit-load) if bite else -.17*load
            twist+=.31*(load-hit)
    # Lead the striking arm with the pelvis and absorb the overshoot in the knees.
    drive=smooth(f,prep-2,13)*(1-smooth(f,15,26))
    thrust=-.077*load+(.21 if bite else .137)*drive+.045*follow
    drop+=.026*smooth(f,14,18)*(1-smooth(f,18,26))
    pose['Hips'].location=point(-roll*.49,thrust,-drop)
    rot('Spine',lean,roll,twist)
    rot('Head',-.57*lean-.21*load+(.49 if bite else .12)*hit,bias-.55*roll,-.67*twist)
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        # Shift onto the leading leg and solve both knees over planted feet.
        angle,knee,bend=solve(.141*s*lead-thrust,.84-drop,.42,.42)
        rot('Thigh'+suffix,-angle-knee,-s*.078)
        rot('Shin'+suffix,bend)
        rot('Foot'+suffix,angle+knee-bend)
        arm=[.34,.55,1.02,.51,.27][i]+.09*s
        elbow=[.33,.77,.22,.57,.42][i]
        spread=.16
        yaw=0
        if officer:
            arm,elbow,spread,yaw=officer_arms(mode,s,lead,load,hit,follow,arm,elbow)
        elif swipe:
            if s==lead:
                arm+=(-.53*load+(1.54-arm)*hit+.78*follow)
                elbow+=.71*load+(.18-elbow)*hit+.24*follow
                spread+=power*.68*load
                yaw=s*(1.03*load+.25*hit-.49*follow)
            else:
                arm+=.63*load-.67*hit-.33*follow
                spread+=.39*effort
        elif slam:
            # An overhead blow. The second arm follows in a lower arc.
            strength=1 if s==lead else [.45,.83,1,.32,.97][i]
            arm+=strength*((2.81-arm)*load+(1.33-arm)*hit+.16*follow)
            elbow+=strength*(.52*load+(.13-elbow)*hit-.13*follow)
            yaw=-s*.19*hit
            spread+=.21*load
        else:
            arm+=(1.1-arm)*hit+.45*load+.28*follow
            elbow+=.32*load+.48*hit
            yaw=s*(.62*load-.32*hit-.24*follow)
            spread+=.21*load
        rot('Arm'+suffix,-arm-lean,-s*spread,yaw)
        rot('Forearm'+suffix,-elbow)
        snap=smooth(f,prep+1,14)*(1-smooth(f,16,22))
        rot('Hand'+suffix,.34+.45*load-.54*snap+.42*follow,-s*.2*effort)

def crawl_strike(mode,lead,load,hit,follow,effort,bias):
    i=profile
    rake=mode=='Rake'
    hip=[.295,.4,.205,.355,.268][i]-.048*load+.053*hit
    lean=[1.12,1.245,1.32,1.19,1.09][i]-.21*load+(.015 if rake else .23)*hit
    thrust=-.094*load+(.084 if rake else .29)*hit+.066*follow
    # Prone attacks: lateral ankle grab, planted straight thrust, rising claw.
    if officer:
        hip+=(.029,-.044,.057)[index-5]*hit
        thrust+=(.044,.072,-.025)[index-5]*hit
        lean+=(.11,-.14,.05)[index-5]*hit
    hip-=.034*follow
    pose['Hips'].location=point(-lead*.066*effort,thrust,hip-.94)
    roll=-lead*.064*effort
    twist=lead*(.19*load-.16*hit)
    turn=.11*effort
    if officer and not rake:
        # A sideways snap, centred headlong bite or corkscrew lunge.
        roll+=(-.18,.02,.22)[index-5]*hit
        twist+=(.36,-.15,-.44)[index-5]*(hit-load)
        turn+=(-.41,.05,.54)[index-5]*(hit-follow)
    rot('Spine',lean,roll,twist)
    rot('Head',-.83*lean-.26*load+(.16 if rake else .62)*hit,bias,turn)
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        if officer and rake and s==lead:
            angle,spread,turn=((1.37,.48,-.61),(1.84,.09,.07),(2.18,.31,-.17))[index-5]
            arm=.62-.42*load+(angle-.62)*hit+.3*follow
            rot('Arm'+suffix,-arm-lean,-s*(.15+spread*hit),s*(.34*load+turn*hit-.43*follow))
            rot('Forearm'+suffix,-.45-.47*load+.31*hit)
            rot('Hand'+suffix,-.38+.31*hit)
        elif rake and s==lead:
            arm=.65-.48*load+1.21*hit+.41*follow
            rot('Arm'+suffix,-arm-lean,-s*(.24+.38*load),s*(.68*load-.18*hit-.58*follow))
            rot('Forearm'+suffix,-.41-.52*load+.34*hit)
            rot('Hand'+suffix,-.39+.53*hit)
        else:
            down=hip+.02+.47*cos(lean)-.045
            angle,a,b=solve(.14-thrust,down,.32,.30)
            rot('Arm'+suffix,-lean-angle+a,-s*(.14+.12*effort))
            rot('Forearm'+suffix,-b)
            rot('Hand'+suffix,-pi/2+angle-a+b)
        spread=.26+s*.11*effort
        thigh=acos(max(-1,min(1,(hip-.09)/(.42*cos(spread)))))
        rot('Thigh'+suffix,thigh,-s*spread)
        rot('Shin'+suffix,pi/2-thigh)
        rot('Foot'+suffix,pi/2-.39)

# Impact reactions and terminal poses. All timing is in frames at 30 fps.
reactions={'Recoil':15,'Stagger':15,'Flinch':15,'Fall':36,'Buckle':36,'Collapse':27}

def ground_pose():
    # Solve the lowest point of the rigid mesh in the current pose. The bones
    # have parallel rest axes, so only the relative joint pivots are needed.
    transforms={}
    bottom=10
    for key,pivot in pivots.items():
        parent=parents[key]
        rot_local=pose[key].rotation_quaternion.copy()
        if parent:
            base,q=transforms[parent]
            origin=base+q @ (pivot-pivots[parent])
            rotation=q @ rot_local
        else:
            origin=pivot+pose[key].location
            rotation=rot_local
        transforms[key]=(origin,rotation)
        up=rotation.inverted() @ Vector((0,0,1))
        points=contacts[key] if officer else (verts[j] for j in groups[key])
        bottom=min(bottom,origin.z-up.dot(pivot)+min(up.dot(v) for v in points))
    pose['Hips'].location.z+=.008-bottom

def reaction(mode,f):
    i=profile
    side=[1,-1,-1,1,1,-1,1,-1][index]
    weight=[.98,1.14,.85,1.23,.91,1.06,.94,1.16][index]
    if mode in ('Recoil','Stagger'):
        # Head snaps first, arms follow, knees absorb the impact.
        heavy=mode=='Stagger'
        if heavy: side=-side
        pulse=smooth(f,0,3)*(1-smooth(f,4,15))*weight
        lag=smooth(f,1,6)*(1-smooth(f,6,15))
        recovery=smooth(f,6,10)*(1-smooth(f,10,15))
        bob=.082+.08*lag-.018*recovery
        back=.097*pulse
        lean=.24+(.53 if heavy else -.55)*(pulse-.18*recovery)
        pose['Hips'].location=point(side*.06*pulse,-back,-bob)
        rot('Spine',lean,side*.24*lag,side*.63*pulse)
        rot('Head',-.13-.47*pulse+.29*lag,.28*side*pulse,-side*.33*lag)
        for s,suffix in [(-1,'.L'),(1,'.R')]:
            angle,a,b=solve(back+.10*s,.84-bob,.42,.42)
            rot('Thigh'+suffix,-angle-a)
            rot('Shin'+suffix,b)
            rot('Foot'+suffix,angle+a-b)
            rot('Arm'+suffix,-lean-.5+(.62 if s==side else -.41)*lag,-s*(.16+.47*pulse))
            rot('Forearm'+suffix,-.5-(.81 if heavy else -.25)*lag)
            rot('Hand'+suffix,.27+.41*lag)
        return

    if mode=='Flinch':
        recoil=smooth(f,0,3)*(1-smooth(f,4,15))
        crawl_strike('Snap',side,.74*recoil,0,0,recoil,.09*side)
        rot('Head',-1.04-.46*recoil,side*.4*recoil)
        return
    prone=mode=='Collapse'
    front=mode=='Buckle' or prone
    # On the forward fall the knees hit first, then the chest, then the head.
    # On the backward fall the pelvis drops with the heels still forward.
    delay=[0,-2,2,-1,1,1,-2,0][index]
    drop=smooth(f,1,13+delay) if not prone else smooth(f,0,7)
    land=13+delay if prone else 25+delay if front else 21+delay
    fall=smooth(f,4 if prone else 11 if front else 3,land)
    loose=smooth(f,land-6,land+5)
    shock=smooth(f,0,4)*(1-smooth(f,5,land))
    bounce=smooth(f,land,land+2)*(1-smooth(f,land+2,land+7))
    if front:
        lean=(1.14 if prone else .23)*(1-fall)+1.575*fall-.086*bounce
        shift=-.19*drop if prone else -.14*drop+.14*fall
        thigh=(.97 if prone else -.19)*(1-fall)+1.58*fall
        shin=(1.55 if prone else .48+1.09*drop)+.04*fall
    else:
        lean=.24*(1-fall)-1.565*fall-.29*shock+.123*bounce
        shift=-.74*fall
        thigh=-.24-1.23*fall-.59*shock
        shin=.44-2.07*fall+.31*shock
    pose['Hips'].location=point(.12*side*fall,shift,0)
    rot('Spine',lean,side*.12*shock,side*(.21*shock+.055*fall))
    settle=smooth(f,land,land+2)*(1-smooth(f,land+2,land+7))
    rot('Head',-.13*(1-fall)-.39*shock+.21*settle,side*.105*fall,side*(.87*loose-.11*settle))
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        spread=.07+.11*fall+.055*s*side*fall
        leg=thigh+.045*s*fall
        rot('Thigh'+suffix,leg,-s*spread)
        rot('Shin'+suffix,shin-leg)
        foot=(2.77 if front else -1.29)*(drop if front else fall)
        if prone: foot=2.77
        rot('Foot'+suffix,foot-shin,-s*.23*fall)
        if front:
            # One hand reaches out, the other folds beside the face.
            arm=.75 if prone else .48
            end=1.52 if s==side else 1.24
            brace=smooth(f,0 if prone else 5,land-3)
            pitch=-lean-arm*(1-brace)-end*brace-.12*shock
            elbow=-.83*(1-brace)-(.13 if s==side else .91)*brace
        else:
            pitch=-.78*(1-loose)-1.16*shock+.055*loose
            elbow=-.53*(1-loose)-.19*loose
        rot('Arm'+suffix,pitch,-s*(.19+.83*shock+(.30+.15*s*side)*loose))
        rot('Forearm'+suffix,elbow,-s*.16*loose)
        rot('Hand'+suffix,.32*(1-loose)-.05*loose)

def idle(t,prone):
    i=profile
    p=2*pi*t
    breath=sin(2*p+.4*i)
    scan=sin(p+.8*i)+.22*sin(3*p)
    if prone:
        # Shift pressure between the palms without lifting a supporting hand.
        lean=[1.12,1.245,1.32,1.19,1.09][i]
        crawl_strike('Snap',1,.18*breath,0,0,.31*sin(p),.08*scan)
        rot('Head',-.83*lean+.06*breath,.08*scan,.28*scan)
        return
    lean=[.28,.39,.14,.32,.35][i]+.026*breath+.035*sin(p)
    drop=[.09,.077,.058,.08,.12][i]+.009*breath
    sway=.035*sin(p)
    pose['Hips'].location=point(sway,0,-drop)
    rot('Spine',lean,-.55*sway,.08*sin(p-.3))
    rot('Head',-.58*lean+.055*cos(2*p),.11*sin(p+i),.29*scan)
    for s,suffix in [(-1,'.L'),(1,'.R')]:
        angle,knee,bend=solve(.115*s,.84-drop,.42,.42)
        rot('Thigh'+suffix,-angle-knee,-s*.085+sway/.84)
        rot('Shin'+suffix,bend)
        rot('Foot'+suffix,angle+knee-bend)
        arm=[.34,.55,1.02,.51,.27][i]+.13*s+.074*sin(p-.6+s)
        rot('Arm'+suffix,-arm-lean,-s*(.17+.028*breath))
        rot('Forearm'+suffix,-[.33,.77,.22,.57,.42][i]+.075*sin(p-1+s))
        rot('Hand'+suffix,.39+.13*sin(p-1.4+s))

def animate():
    rig.animation_data_create()
    actions=[]
    for mode,duration in zip(('Walk','Run','Crawl')+attacks+tuple(reactions)+('Idle','Rest'),frames+(30,)*len(attacks)+tuple(reactions.values())+(96+index*4,84+index*3)):
        action=bpy.data.actions.new(mode)
        action.use_fake_user=True
        rig.animation_data.action=action
        actions.append(action)
        for f in range(duration+1):
            if mode in reactions: reaction(mode,f)
            elif mode in attacks: strike(mode,f)
            elif mode in ('Idle','Rest'): idle(f/duration,mode=='Rest')
            elif mode=='Crawl': crawl(f/duration)
            else: upright(f/duration,mode=='Run')
            # Preserve the flight phase of running. All other poses are supported.
            if mode!='Run': ground_pose()
            for b in pose:
                b.keyframe_insert(data_path='rotation_quaternion',frame=f)
            pose['Hips'].keyframe_insert(data_path='location',frame=f)
    rig.animation_data.action=actions[0]
    scene.frame_start=0
    scene.frame_end=frames[0]
    scene.frame_set(0)

for index,(name,width,height,skin,shirt,pants,accent,frames) in enumerate(cast):
    if '--' in sys.argv and name not in sys.argv[sys.argv.index('--')+1:]:
        continue
    # Reuse the base leg IK and reaction families, then layer in each officer's gait.
    officer=index>=5
    profile=(0,1,2,3,4,1,3,4)[index]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version=0
    scene=bpy.context.scene
    scene.render.fps=30
    pivots,parents,groups,contacts={},{},{},{}
    verts,faces,colors=[],[],[]
    build()
    rig=rig_model()
    pose=rig.pose.bones
    animate()
    for area in bpy.context.screen.areas:
        if area.type=='VIEW_3D':
            v=area.spaces.active
            v.shading.color_type='VERTEX'
            v.overlay.show_overlays=False
            v.region_3d.view_location=(0,0,.93)
            v.region_3d.view_distance=3.3
            v.region_3d.view_rotation=Vector((-.49,1,-.21)).to_track_quat('-Z','Y')
    bpy.ops.wm.save_as_mainfile(filepath=str(folder/(name+'.blend')))
    bpy.ops.export_scene.gltf(filepath=str(folder/(name+'.glb')),export_format='GLB',
        export_animation_mode='ACTIONS',export_merge_animation='ACTION',
        export_frame_range=False,export_force_sampling=True,export_vertex_color='ACTIVE',
        export_optimize_animation_size=False)

"""Build the infected set with Blender 4.3 and DragonFF.

blender -b --python-exit-code 1 --python tools/build_infected_models.py -- /path/to/dragonff
The pinned MakeHuman anatomical mesh and weights are CC0. Clothing surfaces,
face shaping, colors and the GTA bone mapping are authored for this mod.
"""
import json
import math
import sys
import tarfile
from collections import defaultdict
from pathlib import Path

import bmesh
import bpy
from mathutils import Quaternion, Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[1]
MODELS = ROOT / "client/models"
ASSETS = ROOT / "launcher/assets/infected"
if not ASSETS.is_dir():
    ASSETS = ROOT / "assets/infected"
ARGS = sys.argv[sys.argv.index("--") + 1:]
sys.path.insert(0, str(Path(ARGS[0]).resolve().parent))
import dragonff
dragonff.register()
from dragonff.ops.dff_exporter import export_dff
from dragonff.ops.dff_importer import import_dff

# shirt, trousers, boots, trim, skin, garment type
VARIANTS = {
    "swmotr3": ((65, 78, 72), (64, 70, 79), (37, 35, 32), (142, 138, 111), (154, 144, 122), "jacket"),
    "wmoprea": ((78, 51, 47), (68, 65, 61), (45, 37, 34), (128, 96, 81), (146, 132, 113), "coat"),
    "swmotr5": ((66, 92, 105), (44, 50, 54), (66, 67, 60), (166, 148, 99), (137, 136, 116), "track"),
    "wmoice": ((91, 90, 73), (67, 70, 59), (44, 42, 35), (143, 127, 84), (153, 142, 123), "armor"),
    "wmosci": ((90, 122, 118), (113, 120, 113), (67, 75, 71), (181, 191, 175), (155, 143, 124), "medic"),
    "wmyconb": ((73, 69, 61), (73, 76, 83), (53, 45, 32), (187, 116, 42), (130, 119, 99), "dock"),
    "cwmofr": ((96, 79, 62), (69, 76, 63), (56, 49, 40), (119, 126, 91), (161, 141, 115), "forest"),
}

def smooth(low, high, value):
    t = max(0.0, min(1.0, (value - low) / (high - low)))
    return t * t * (3 - 2 * t)

def mix(a, b, amount):
    return tuple(x * (1 - amount) + y * amount for x, y in zip(a, b))

def spot(x, z, cx, cz, size_x, size_z):
    distance = ((x-cx)/size_x)**2 + ((z-cz)/size_z)**2
    return 1 - smooth(.15, 1, distance)

def grid(x, y, z):
    return math.sin(x*117 + z*95) * math.sin(y*163 + z*207) * .57 + math.sin(z*58-x*37) * .43

def source_mesh():
    with tarfile.open(MODELS / "source/makehuman-hm08.tar.gz", "r:gz") as archive:
        with archive.extractfile("base.obj") as mesh:
            raw = mesh.read().decode("utf-8")
        with archive.extractfile("default_weights.mhw") as data:
            weights = json.load(data)["weights"]
    coordinates, groups = [], defaultdict(list)
    for line in raw.splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "v":
            x, z, y = map(float, fields[1:])
            coordinates.append(Vector((x * .105, -(y-.145) * .105, (z-.727)*.105)))
        elif fields[0] == "g":
            group = fields[1]
        elif fields[0] == "f":
            groups[group].append(tuple(int(item.split("/")[0])-1 for item in fields[1:]))
    return coordinates, groups, weights

def gta_bone(name):
    segment, _, side = name.partition(".")
    # In the existing SA mesh convention the positive X side uses tags 21–26.
    if side in ("L", "R"):
        prefix = "r" if side == "L" else "l"
        for source, target in (
            ("upperarm", "arm"), ("lowerarm", "fore"), ("wrist", "hand"),
            ("finger", "hand"), ("metacarpal", "hand"), ("clavicle", "clav"),
            ("shoulder", "clav"), ("upperleg", "thigh"), ("lowerleg", "calf"),
            ("foot", "foot"), ("toe", "toe"),
        ):
            if segment.startswith(source):
                return prefix + target
    if segment.startswith(("neck",)):
        return "neck"
    if segment in ("spine01", "spine02", "spine03", "breast"):
        return "chest"
    if segment in ("spine04", "spine05"):
        return "spine"
    if segment.startswith(("pelvis", "special")) or segment == "root":
        return "pelvis"
    return "head"

def skeleton(coords, groups):
    def center(name):
        indices = {i for face in groups["joint-" + name] for i in face}
        return sum((coords[i] for i in indices), Vector()) / len(indices)
    pelvis, neck, head = center("pelvis"), center("neck"), center("head")
    spine, chest = center("spine-3"), center("spine-1")
    # The skull pivot is at the base of the skull, below the sculpting marker.
    head.z -= .055
    result = [
        ("root", 0, None, pelvis, pelvis+Vector((0,0,.08))),
        ("pelvis1", 1, "root", pelvis, pelvis+Vector((0,0,.08))),
        ("pelvis", 2, "pelvis1", pelvis-Vector((0,0,.07)), spine),
        ("spine", 3, "pelvis1", spine, chest),
        ("chest", 4, "spine", chest, neck),
        ("neck", 5, "chest", neck, head),
        ("head", 6, "neck", head, head+Vector((0,0,.17))),
    ]
    for label, prefix, arm_id, leg_id in (("l", "r", 20, 50), ("r", "l", 30, 40)):
        clavicle = center(label+"-clavicle")
        shoulder = center(label+"-shoulder")
        elbow = center(label+"-elbow")
        wrist = center(label+"-hand")
        palm = center(label+"-finger-2-1")
        hip = center(label+"-upper-leg")
        knee = center(label+"-knee")
        ankle = center(label+"-ankle")
        toe = center(label+"-foot-1")
        result.extend([
            (prefix+"clav", arm_id+1, "chest", clavicle, shoulder),
            (prefix+"arm", arm_id+2, prefix+"clav", shoulder, elbow),
            (prefix+"fore", arm_id+3, prefix+"arm", elbow, wrist),
            (prefix+"hand", arm_id+4, prefix+"fore", wrist, palm),
            # Finger tag makes the wrist's retargeting direction explicit while
            # all individual finger surfaces follow the stock hand animation.
            (prefix+"finger", arm_id+5, prefix+"hand", palm, palm+Vector((0,-.045,0))),
            (prefix+"thigh", leg_id+1, "pelvis", hip, knee),
            (prefix+"calf", leg_id+2, prefix+"thigh", knee, ankle),
            (prefix+"foot", leg_id+3, prefix+"calf", ankle, toe),
            (prefix+"toe", leg_id+4, prefix+"foot", toe, toe+Vector((0,-.04,0))),
        ])
    return result

def cloth_at(x, y, z, style):
    if z > .530:
        return "skin"
    if z < -.70:
        return "boot"
    hem = {"coat": -.154, "jacket": -.096, "medic": -.130}.get(style, -.055)
    if z < hem + .007 * math.sin(x*73):
        return "trouser"
    abs_x = abs(x)
    arm = abs_x > .245 and z < .47
    cuff = {"track": .31, "jacket": .385, "coat": .36, "armor": .28, "medic": .35, "dock": .29, "forest": .39}[style]
    if arm and abs_x > cuff + .015 * math.sin(z*107):
        return "skin"
    if abs_x < .067 and z > .455 + .040*abs_x/.067:
        return "skin"
    return "shirt"

def sculpt(point, normal, settings, group):
    _, _, _, _, _, style = settings
    x,y,z = point
    result = point.copy()
    if group in ("helper-l-eye", "helper-r-eye"):
        center_x=math.copysign(.0324,x)
        result.x=center_x+(x-center_x)*.89
        result.z=.689+(z-.689)*.91
        result.y+=.008
        return result
    clothing = cloth_at(x,y,z,style)
    if clothing == "skin":
        if z > .57:
            # Hollow the cheeks and sockets. Keep the author mesh's eyelids,
            # lips and ears continuous with the rest of the head.
            front = smooth(.04,.12,-y)
            eye = spot(abs(x),z,.033,.692,.035,.026)
            hollow = spot(abs(x),z,.058,.642,.025,.048)
            brow = spot(abs(x),z,.038,.722,.033,.014)
            result.y += front*(.004*eye + .016*hollow - .006*brow)
            if style == "coat":
                result.z -= .024*spot(x,z,.002,.583,.057,.050)*front
            result.x *= 1 + ({"armor": .08, "coat": -.065, "track": -.045}.get(style,0))*smooth(.57,.67,z)
            if style in ("armor","dock"):
                shell=smooth(.729,.763,z)
                result += normal * shell * (.025 if style=="armor" else .018)
                result.y -= .022 * front * spot(x,z,0,.751,.105,.023)
        return result
    folds = .0030*math.sin(z*72 + math.sin(x*43)*1.9) * math.sin(y*31+x*15)
    if clothing == "shirt":
        amount = .012 + folds
        if style == "armor":
            amount += .019*spot(x,z,0,.28,.205,.24) + .013*spot(abs(x),z,.19,.44,.077,.087)
        elif style == "coat":
            amount += .010*spot(x,z,0,.02,.16,.14)
        elif style == "dock":
            amount += .006
        amount += .005*spot(abs(x),z,.105,.23,.05,.063)
    elif clothing == "trouser":
        amount = .011 + folds + .006*spot(abs(x),z,.148,-.30,.076,.15)
    else:
        # Tongue, welt and cuff visible in profile on the stock-model scale.
        amount = .011 + .006*spot(abs(x),z,.22,-.845,.075,.074)
        if z < -.909:
            result.z = -.916
    torso=smooth(-.12,.19,z)*smooth(.52,.31,z)*smooth(.32,.17,abs(x))
    result.x *= 1 + {"armor":.29, "track":-.13, "coat":-.06}.get(style,0)*torso
    if z<.48 and z>-.11 and abs(x)<.26:
        result.y+=normal.y * ({"armor":.019,"jacket":.011}.get(style,.006))
    return result + normal * amount

def paint(point, normal, settings, group):
    shirt,trouser,boot,trim,skin,style = settings
    x,y,z=point
    ax,front=abs(x),smooth(.005,.095,-y)
    if group in ("helper-l-eye", "helper-r-eye"):
        iris = spot(ax,z,.0325,.689,.0067,.0080)*smooth(.115,.131,-y)
        core = spot(ax,z,.0325,.689,.0030,.0039)*smooth(.117,.131,-y)
        color=mix(mix((177,174,147),(97,105,92),iris),(31,37,32),core)
        return tuple(channel/255 for channel in color)+(1,)
    part = cloth_at(x,y,z,style)
    noise = grid(x,y,z)
    if part == "skin":
        color = skin
        if z > .540:
            eye = spot(ax,z,.033,.691,.036,.027)*front
            cheek = spot(ax,z,.054,.636,.026,.044)*front
            lip = spot(x,z,.002,.621,.041,.012)*front
            beard = spot(x,z,.0,.593,.079,.041)*front
            color = mix(color,(48,45,48),.78*eye)
            color = mix(color,(86,74,66),.53*cheek + .23*beard)
            color = mix(color,(67,41,37),(.79 if style=="coat" else .48)*lip)
            cap = smooth(.743,.783,z)
            if style in ("armor", "dock", "medic", "forest"):
                cap = smooth(.730 + .020*front,.752 + .014*front,z)
                color = mix(color,trim if style=="dock" else shirt,cap)
            else:
                hair = cap*(1-.74*front)
                color = mix(color,(51,45,40),hair)
            color = mix(color,(72,53,47),.55*spot(x,z,-.065,.665,.024,.057)*front)
            delta = noise*11
        else:
            color = mix(color,(89,76,65),.3 + noise*.14)
            delta = noise*8
    elif part == "shirt":
        color=shirt
        seam=(1-smooth(.003,.010,abs(x-.004)))*front
        pocket=spot(ax,z,.107,.242,.073,.048)*front
        tear=spot(x,z,-.107,.135,.040,.067)*front
        color=mix(color,(35,32,29),.46*seam + .24*pocket + .47*tear)
        if style=="medic":
            collar=(1-smooth(.007,.018,abs(z-(.37+ax*.92))))*front*smooth(.17,.10,ax)
            color=mix(color,trim,.72*collar)
            color=mix(color,trim,.84*spot(x,z,.101,.281,.028,.015)*front)
        elif style=="dock":
            strip=1-smooth(.020,.035,abs(ax-(.093+.014*math.sin(z*13))))
            vest=front*strip*smooth(.08,.20,z)*smooth(.47,.38,z)
            color=mix(color,trim,.90*vest)
            stripe=1-smooth(.009,.020,abs(z-.20))
            color=mix(color,(184,175,137),.65*stripe*front*smooth(.20,.13,ax))
        elif style=="armor":
            plate=front*smooth(.21,.15,ax)*smooth(.065,.112,z)*smooth(.45,.382,z)
            color=mix(color,(66,72,68),plate)
            bands=abs(math.sin(z*47))*plate
            color=mix(color,trim,.36*bands)
        elif style=="forest":
            pattern=math.sin(x*55+z*42)+math.cos(z*81-y*39)
            color=mix(color,trim,.76*smooth(.2,1.55,pattern))
        elif style=="track":
            stripe=(1-smooth(.003,.012,abs(ax-.172)))*front
            color=mix(color,trim,.70*stripe)
        elif style=="coat":
            lapel=1-smooth(.012,.032,abs(ax-(.11+(z-.26)*.24)))
            color=mix(color,trim,.57*lapel*front*smooth(.22,.29,z))
        delta=noise*11-7*math.sin(z*76+x*17)*front
    else:
        color=trouser if part=="trouser" else boot
        weathering=spot(ax,z,.167,-.44,.106,.13) + spot(ax,z,.230,-.86,.087,.10)
        color=mix(color,(97,86,65),.35*min(1,weathering)*front)
        delta=noise*10+5*math.sin(z*78+ax*29)
    shade = 2*(normal.z if normal else 0)
    return tuple(max(.025,min(.92,(channel+delta+shade)/255)) for channel in color) + (1,)

def add_gear(mesh_object, style, settings):
    mesh=mesh_object.data
    tree=BVHTree.FromPolygons([v.co for v in mesh.vertices],[p.vertices[:] for p in mesh.polygons])
    bm=bmesh.new()
    bm.from_mesh(mesh)
    skin=bm.verts.layers.deform.verify()
    paint_layer=bm.verts.layers.color.get("Day paint")
    if paint_layer is None:
        raise RuntimeError("Missing gear paint layer")
    groups={group.name:group.index for group in mesh_object.vertex_groups}

    def vertex(point,color,weight):
        item=bm.verts.new(point)
        item[paint_layer]=tuple(c/255 for c in color)+(1,)
        for bone,amount in weight:
            item[skin][groups[bone]]=amount
        return item

    def face(items):
        result=bm.faces.new(items)
        result.smooth=True

    def boot(sign):
        side="r" if sign>0 else "l"
        # Sections follow the foot from the heel to the toe. The closed toe
        # box and flat sole hide the separate toes in the source anatomy.
        sections=[(.055,-.831,.054,.103),(.016,-.825,.072,.116),
                  (-.059,-.843,.076,.084),(-.122,-.875,.073,.042),
                  (-.166,-.892,.057,.025)]
        rows=[]
        segments=12
        brown=settings[2]
        for row,(y,z,width,height) in enumerate(sections):
            ring=[]
            for i in range(segments):
                angle=2*math.pi*i/segments
                height_on_round=math.sin(angle)*height
                dz=max(-.920-z,height_on_round)
                color=mix(brown,(102,86,66),.21+.25*max(0,math.sin(i*2.3+row)))
                if z+dz<=-.914:
                    color=(31,29,25)
                elif row in (0,2) and math.sin(angle)>.4:
                    color=mix(color,(125,109,86),.44)
                weight=[(side+"foot",1)] if row<3 else [(side+"foot",.53),(side+"toe",.47)]
                ring.append(vertex((sign*.226+math.cos(angle)*width,y,z+dz),color,weight))
            rows.append(ring)
        for previous,current in zip(rows,rows[1:]):
            for i in range(segments):
                j=(i+1)%segments
                face((previous[i],previous[j],current[j],current[i]))
        face(tuple(reversed(rows[0])))
        face(tuple(rows[-1]))

    def panel(z0,z1,band,shade,back=False,offset=.006):
        nx,nz=5,11
        rows=[]
        for iz in range(nz):
            z=z0+(z1-z0)*iz/(nz-1)
            left,right=band(z)
            row=[]
            for ix in range(nx):
                x=left+(right-left)*ix/(nx-1)
                direction=Vector((0,-1 if back else 1,0))
                hit,norm,_,_=tree.ray_cast(Vector((x,.80 if back else -.80,z)),direction,1.3)
                if hit is None:
                    row.append(None)
                    continue
                bulge=offset+.0045*math.sin(math.pi*ix/(nx-1))*math.sin(math.pi*iz/(nz-1))
                point=hit+norm*bulge
                color=shade(ix/(nx-1),iz/(nz-1),x,z)
                bound=smooth(.135,.29,z)
                row.append(vertex(point,color,[("spine",1-bound),("chest",bound)]))
            rows.append(row)
        for a,b in zip(rows,rows[1:]):
            for ix in range(nx-1):
                quad=(a[ix],a[ix+1],b[ix+1],b[ix])
                if None not in quad:
                    face(tuple(reversed(quad)) if back else quad)

    def constant(color):
        return lambda u,v,x,z:mix(color,(120,106,82),(.13+.15*abs(math.sin(z*66+x*35)))*(1-u))

    boot(-1)
    boot(1)
    if style in ("jacket","coat","track"):
        panel(.008,.416,lambda z:(-.008,.008),constant((66,58,48)),offset=.006)
        if style!="track":
            for sign in (-1,1):
                panel(.235,.436,lambda z,s=sign:tuple(sorted((s*(.036+.25*(z-.235)),s*(.085+.25*(z-.235))))),
                      constant((88,71,60) if style=="coat" else (74,84,72)),offset=.010)
    if style in ("jacket","medic","dock","armor","forest"):
        for sign in (-1,1):
            pos=.11*sign
            panel(.177,.267,lambda z,c=pos:(c-.051,c+.051),
                lambda u,v,x,z:mix(settings[0],settings[3],.32 if v<.79 else .56),offset=.009)
    if style in ("armor","dock","forest"):
        for sign in (-1,1):
            center=.125*sign
            panel(.075,.442,lambda z,c=center:(c-.023,c+.023),
                  constant((163,113,52) if style=="dock" else (80,74,57)),offset=.020)
    if style in ("armor","forest"):
        panel(.05,.366,lambda z:(-.125,.125),constant((58,65,52)),back=True,offset=.045)
    if style=="armor":
        for z in (.14,.22,.30):
            panel(z,z+.057,lambda z:(-.113,.113),constant((67,75,68)),offset=.027)

    # Face topology is still smooth at original joints. Accessory normals
    # should face outward independently of which side supplied the projection.
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()


def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)

def build(name, coords, groups, weights, bones):
    clear_scene()
    settings=VARIANTS[name]
    armature=bpy.data.armatures.new("SA humanoid")
    rig=bpy.data.objects.new("SA humanoid",armature)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for label, tag, parent, point, end in bones:
        bone=armature.edit_bones.new(label)
        bone.head,bone.tail=point,end
        if parent:
            bone.parent=armature.edit_bones[parent]
        bone["bone_id"],bone["type"]=tag,0
    bpy.ops.object.mode_set(mode="OBJECT")

    face_list, vertex_ids, index, roles=[], [], {}, {}
    for group in ("body", "helper-l-eye", "helper-r-eye"):
        for face in groups[group]:
            if group=="body" and max(coords[vertex].z for vertex in face)<-.845:
                continue   # Enclosed boots cover the lower source foot.
            for vertex in face:
                if vertex not in index:
                    index[vertex]=len(vertex_ids)
                    vertex_ids.append(vertex)
                    roles[vertex]=group
            face_list.append(tuple(index[vertex] for vertex in face))
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata([coords[vertex] for vertex in vertex_ids],[],face_list)
    mesh.update()
    mesh_object=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(mesh_object)
    mesh_object.parent=rig
    material=bpy.data.materials.new("Opaque painted clothing and skin")
    material.diffuse_color=(.76,.76,.76,1)
    material.dff.ambient=.48
    material.dff.diffuse=.87
    material.dff.specular=0
    mesh.materials.append(material)
    for face in mesh.polygons:
        face.use_smooth=True

    mapped=defaultdict(lambda: defaultdict(float))
    for label, assignments in weights.items():
        target=gta_bone(label)
        for vertex, value in assignments:
            if vertex in index and value>0:
                mapped[vertex][target]+=value
    vertex_groups={label:mesh_object.vertex_groups.new(name=label).index for label,*_ in bones}
    vertex_weights=[]
    paint_layer=mesh.color_attributes.new(name="Day paint",type="BYTE_COLOR",domain="POINT")
    normals=[vertex.normal.copy() for vertex in mesh.vertices]
    for i,vid in enumerate(vertex_ids):
        point=coords[vid]
        group=roles[vid]
        normal=normals[i]
        mesh.vertices[i].co=sculpt(point, normal,settings,group)
        paint_layer.data[i].color_srgb=paint(point,normal,settings,group)
        joints=sorted(mapped[vid].items(),key=lambda item:-item[1])[:4] if group=="body" else [("head",1)]
        if not joints:
            raise RuntimeError(f"Missing source body weights for {vid}")
        total=sum(weight for _,weight in joints)
        vertex_weights.append([(vertex_groups[label],weight/total) for label,weight in joints])

    bm=bmesh.new()
    bm.from_mesh(mesh)
    weights_layer=bm.verts.layers.deform.verify()
    bm.verts.ensure_lookup_table()
    for i, joints in enumerate(vertex_weights):
        for index, weight in joints:
            bm.verts[i][weights_layer][index]=weight
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()

    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active=mesh_object
    mesh_object.select_set(True)
    decimate=mesh_object.modifiers.new("Game mesh budget","DECIMATE")
    decimate.ratio=.285
    decimate.use_collapse_triangulate=True
    bpy.ops.object.modifier_apply(modifier=decimate.name)
    # Decimation interpolates weights. Renormalize before DragonFF packs them.
    bm=bmesh.new()
    bm.from_mesh(mesh_object.data)
    weights_layer=bm.verts.layers.deform.verify()
    for vertex in bm.verts:
        deform=vertex[weights_layer]
        joints=sorted([(index,weight) for index,weight in deform.items() if weight>.0001],key=lambda item:-item[1])[:4]
        if not joints:
            raise RuntimeError("Decimation left an unweighted vertex")
        total=sum(weight for _,weight in joints)
        deform.clear()
        for index,weight in joints:
            deform[index]=weight/total
    bm.to_mesh(mesh_object.data)
    bm.free()
    add_gear(mesh_object,settings[-1],settings)
    skin=mesh_object.modifiers.new("GTA skin","ARMATURE")
    skin.object=rig
    rig.dff.frame_index,mesh_object.dff.frame_index=0,1
    mesh_object.dff.export_normals=True
    mesh_object.dff.day_cols=True
    bpy.ops.object.select_all(action="DESELECT")
    mesh_object.select_set(True)
    rig.select_set(True)
    options=dict(selected=True,export_frame_names=True,exclude_geo_faces=False,mass_export=False,
                 preserve_positions=True,preserve_rotations=True,directory=str(MODELS),version=0x36003,
                 export_coll=False,coll_ext_type="COLL",apply_coll_trans=False,from_outliner=False,
                 file_name=str(MODELS/(name+".dff")))
    if not 3000 <= len(mesh_object.data.polygons) <= 9200:
        raise RuntimeError(f"Unexpected polygon budget for {name}")
    export_dff(options)
    print(f"{name}: {len(mesh_object.data.polygons)} triangles including full face and hands",flush=True)

def stage_pose(rig,index):
    # Rotate in the imported rest axes to inspect shoulder deformation on
    # the exported skeleton. The preview pose is independent of the DFF.
    bones=rig.pose.bones
    for label,axis,angle in (
        ("rarm",(0,1,0),.35 + .06*(index%3)),
        ("larm",(0,1,0),-.38 + .04*(index%2)),
        ("rfore",(1,0,0),-.16 - .04*(index%2)),
        ("lfore",(1,0,0),-.14 - .05*(index%3)),
        ("chest",(1,0,0),.045 if index!=1 else .095),
        ("head",(0,0,1),-.12 + .043*index),
    ):
        pose=bones.get(label)
        if pose is None:
            raise RuntimeError(f"Export did not preserve pose joint {label}")
        rest=pose.bone.matrix_local.to_quaternion()
        pose.rotation_mode="QUATERNION"
        pose.rotation_quaternion=rest.inverted() @ Quaternion(axis,angle) @ rest


def preview():
    clear_scene()
    for i,name in enumerate(VARIANTS):
        before=set(bpy.data.objects)
        import_dff(dict(file_name=str(MODELS/(name+".dff")),txd_images={},create_backfaces=False,
                        materials_naming="DEF",image_ext="PNG",connect_bones=False,use_mat_split=False,
                        import_normals=True,group_materials=True,remove_doubles=False))
        placement=Vector(((i-3)*.98,0,0))
        for obj in set(bpy.data.objects)-before:
            if not obj.parent:
                obj.location+=placement
                obj.rotation_euler.z=(i%3-1)*.13
            if obj.type=="ARMATURE":
                stage_pose(obj,i)
            if obj.type!="MESH":
                continue
            attrs=obj.data.color_attributes
            if not attrs:
                raise RuntimeError(f"DFF vertex paint missing on {name}")
            for material in obj.data.materials:
                material.use_nodes=True
                nodes=material.node_tree.nodes
                bsdf=nodes.get("Principled BSDF")
                if not bsdf:
                    continue
                color=nodes.new("ShaderNodeVertexColor")
                color.layer_name=attrs[0].name
                material.node_tree.links.new(color.outputs["Color"],bsdf.inputs["Base Color"])
                bsdf.inputs["Roughness"].default_value=.84

    bpy.ops.object.camera_add(location=(.28,-9.0,1.08))
    camera=bpy.context.object
    camera.data.type="ORTHO"
    camera.data.ortho_scale=6.98
    camera.rotation_euler=(Vector((0,0,-.04))-camera.location).to_track_quat("-Z","Y").to_euler()
    scene=bpy.context.scene
    scene.camera=camera
    for location,energy,size,color in (((-2,-4,4),540,5,(1.0,.88,.76)),
                                       ((3,-1,1),190,4,(.64,.77,1)),
                                       ((0,3,3),450,4,(.80,.90,1))):
        bpy.ops.object.light_add(type="AREA",location=location)
        light=bpy.context.object
        light.data.energy,light.data.shape,light.data.size,light.data.color=energy,"DISK",size,color
        light.rotation_euler=(-light.location).to_track_quat("-Z","Y").to_euler()
    bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.937))
    floor=bpy.context.object
    ground=bpy.data.materials.new("Dull charcoal")
    ground.diffuse_color=(.035,.046,.055,1)
    floor.data.materials.append(ground)
    scene.render.engine="CYCLES"
    scene.cycles.samples=30
    scene.cycles.use_denoising=False
    scene.render.resolution_x,scene.render.resolution_y,scene.render.resolution_percentage=1750,700,100
    scene.world.color=(.050,.060,.070)
    scene.render.filepath=str(ROOT/"client/infected-preview.png")
    bpy.ops.render.render(write_still=True)

if "--review-only" not in ARGS:
    coords,groups,weights=source_mesh()
    bones=skeleton(coords,groups)
    for name in VARIANTS:
        build(name,coords,groups,weights,bones)
    for name in VARIANTS:
        (ASSETS/(name+".dff")).write_bytes((MODELS/(name+".dff")).read_bytes())
if "--export-only" not in ARGS:
    preview()

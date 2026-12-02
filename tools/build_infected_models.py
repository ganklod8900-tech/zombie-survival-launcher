"""Run in Blender 4.3: blender -b --python this_file -- /path/to/DragonFF.
Original meshes only. Installer rebinds skin weights to the user's own skeleton.
"""
import bpy,sys,math,json
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(sys.argv[sys.argv.index('--')+1]).resolve().parent))
import dragonff
dragonff.register()
from dragonff.ops.dff_exporter import export_dff
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'client/models';out.mkdir(parents=True,exist_ok=True)
# GTA bone tags, a neutral modelling pose; no Rockstar meshes or textures.
bones=[('root',0,None,(0,0,0),(0,0,.1)),('pelvis1',1,'root',(0,0,0),(0,0,.1)),('pelvis',2,'pelvis1',(0,0,-.08),(0,0,.05)),('spine',3,'pelvis1',(0,0,.08),(0,0,.25)),('chest',4,'spine',(0,0,.28),(0,0,.48)),('neck',5,'chest',(0,0,.49),(0,0,.60)),('head',6,'neck',(0,0,.62),(0,0,.84)),('jaw',7,'head',(0,-.04,.66),(0,-.09,.67)),('face',8,'head',(0,-.08,.75),(0,-.13,.75))]
for sign,prefix,base in [(1,'r',20),(-1,'l',30)]:
 bones += [(prefix+'clav',base+1,'chest',(sign*.10,0,.43),(sign*.26,0,.43)),(prefix+'arm',base+2,prefix+'clav',(sign*.26,0,.43),(sign*.47,0,.27)),(prefix+'fore',base+3,prefix+'arm',(sign*.47,0,.27),(sign*.65,-.03,.10)),(prefix+'hand',base+4,prefix+'fore',(sign*.65,-.03,.10),(sign*.74,-.06,.02)),(prefix+'finger',base+5,prefix+'hand',(sign*.74,-.06,.02),(sign*.78,-.06,-.03)),(prefix+'thumb',base+6,prefix+'hand',(sign*.70,-.07,.06),(sign*.72,-.12,.01))]
for sign,prefix,base in [(-1,'l',40),(1,'r',50)]:
 bones += [(prefix+'thigh',base+1,'pelvis',(sign*.105,0,-.12),(sign*.12,0,-.47)),(prefix+'calf',base+2,prefix+'thigh',(sign*.12,0,-.47),(sign*.12,0,-.84)),(prefix+'foot',base+3,prefix+'calf',(sign*.12,0,-.84),(sign*.12,-.15,-.88)),(prefix+'toe',base+4,prefix+'foot',(sign*.12,-.15,-.88),(sign*.12,-.23,-.88))]

def material(name,color):
 m=bpy.data.materials.new(name);m.diffuse_color=(*color,1);m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*color,1);m.dff.ambient=.65;m.dff.diffuse=.9;m.dff.specular=0
 return m

def build(name,kind,region=0):
 bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
 arm=bpy.data.armatures.new('infected_rig');rig=bpy.data.objects.new('infected_rig',arm);bpy.context.collection.objects.link(rig);bpy.context.view_layer.objects.active=rig;rig.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
 for n,tag,parent,head,tail in bones:
  b=arm.edit_bones.new(n);b.head=head;b.tail=tail
  if parent:b.parent=arm.edit_bones[parent]
  b['bone_id']=tag;b['type']=0
 bpy.ops.object.mode_set(mode='OBJECT')
 verts=[];faces=[];face_mats=[];weights=[]
 palette=[material('ashen_skin',(.35,.42,.31)),material('dead_eyes',(.78,.83,.58)),material('blood',(.25,.025,.025)),material('rags',[(.12,.17,.15),(.29,.13,.09),(.20,.26,.31),(.23,.23,.16)][kind]),material('dark',(.045,.05,.045)),material('bone',(.72,.66,.46)),material('metal',(.20,.23,.22)),material('worn_marking',(.43,.34,.16))]
 if region:
  clothes=[None,(.43,.49,.46),(.30,.22,.15),(.19,.25,.17)][region]
  palette[3]=material('regional_workwear',clothes)
 # Ellipsoid segments, triangulated and weighted. Local asymmetry gives torn silhouettes.
 def blob(center,scale,bone,mat,rings=5,segs=8,rag=False):
  start=len(verts)
  for j in range(rings+1):
   theta=math.pi*(.015+.97*j/rings)
   for i in range(segs):
    phi=2*math.pi*i/segs;noise=1+(.10*math.sin(i*11+j*7) if rag else 0)
    verts.append((center[0]+scale[0]*math.sin(theta)*math.cos(phi)*noise,center[1]+scale[1]*math.sin(theta)*math.sin(phi)*noise,center[2]+scale[2]*math.cos(theta)*noise));weights.append(bone)
  for j in range(rings):
   for i in range(segs):
    a=start+j*segs+i;b=start+j*segs+(i+1)%segs;c=a+segs;d=b+segs
    faces.extend([(a,b,c),(b,d,c)]);face_mats.extend([mat,mat])
 def limb(a,b,r,bone,mat):
  # Mesh in the common model coordinate system; bind matrices supplied at install.
  centre=tuple((x+y)/2 for x,y in zip(a,b));length=(Vector(b)-Vector(a)).length
  old=len(verts)
  for j in range(6):
   zz=-length*.53+length*1.06*j/5
   rr=r*(1.0-.20*j/5)
   for k in range(10):
    angle=2*math.pi*k/10;verts.append((rr*math.cos(angle),rr*math.sin(angle),zz));weights.append(bone)
  for j in range(5):
   for k in range(10):
    ia=old+j*10+k;ib=old+j*10+(k+1)%10;ic=ia+10;id=ib+10
    faces.extend([(ia,ib,ic),(ib,id,ic)]);face_mats.extend([mat,mat])
  rotation=Vector((0,0,1)).rotation_difference(Vector(b)-Vector(a))
  for i in range(old,len(verts)):verts[i]=tuple(rotation@Vector(verts[i])+Vector(centre))
 bulk=1.32 if kind==3 else .84 if kind==2 else 1.0
 # Shaped shirt profile: broad shoulders, narrow waist, ragged hem.
 start=len(verts);profile=[(-.13,.17,.115),(-.045,.165,.12),(.10,.18,.125),(.28,.225,.14),(.405,.25,.12),(.455,.14,.09)]
 for row,(z,width,depth) in enumerate(profile):
  for k in range(12):
   phi=k*math.pi/6;zz=z+(.018*math.sin(k*7) if row==0 else 0)
   verts.append((width*bulk*math.cos(phi),depth*math.sin(phi),zz));weights.append('pelvis' if row<2 else 'spine' if row<4 else 'chest')
 for row in range(len(profile)-1):
  for k in range(12):
   a=start+row*12+k;b=start+row*12+(k+1)%12;c=a+12;d=b+12;faces.extend([(a,b,c),(b,d,c)]);face_mats.extend([3,3])
 blob((0,0,-.035),(.18*bulk,.12,.20),'pelvis',3)
 for sign,prefix in [(1,'r'),(-1,'l')]:
  blob((sign*.235,0,.425),(.09*bulk,.09,.09),prefix+'arm',3)
  blob((sign*.47,0,.27),(.055*bulk,.055,.055),prefix+'fore',0)
  blob((sign*.12,0,-.47),(.075*bulk,.075,.075),prefix+'calf',3)
  blob((sign*.105,0,-.15),(.105*bulk,.10,.10),prefix+'thigh',3)
 blob((0,-.01,-.10),(.18*bulk,.13,.16),'pelvis',3)
 blob((0,0,.54),(.07,.065,.10),'neck',0)
 blob((.025 if kind==1 else 0,-.015,.73),(.115,.105,.15),'head',0,7,12,True)
 # Sunken eye sockets, pale eyes, nose, torn mouth, exposed teeth and wound patches.
 for x in [-.045,.045]:
  blob((x,-.103,.765),(.032,.012,.019),'head',4,3,8)
  blob((x,-.114,.766),(.007,.004,.006),'head',1,3,6)
 blob((0,-.112,.726),(.021,.028,.034),'head',0)
 blob((0,-.103,.682),(.054,.014,.015 if kind!=1 else .042),'head',2,4,10)
 for x in [-.035,-.018,0,.018,.035]:blob((x,-.121,.690),(.006,.006,.008),'head',5,2,4)
 blob((-.08,-.09,.72),(.018,.003,.030),'head',4)
 blob((-.08,-.137,.25),(.04,.003,.06),'chest',2)
 blob((.09,-.13,.12),(.04,.003,.08),'chest',0)
 for sign,prefix in [(1,'r'),(-1,'l')]:
  limb((sign*.22,0,.43),(sign*.47,0,.27),.082*bulk,prefix+'arm',3)
  limb((sign*.47,0,.27),(sign*.65,-.03,.10),.055*bulk,prefix+'fore',0)
  blob((sign*.70,-.055,.055),(.075,.043,.060),prefix+'hand',0)
  for finger in range(3):limb((sign*.70,-.06+finger*.022,.035),(sign*.78,-.06+finger*.022,-.015),.012,prefix+'hand',0)
  limb((sign*.105,0,-.12),(sign*.12,0,-.47),.105*bulk,prefix+'thigh',3)
  limb((sign*.12,0,-.47),(sign*.12,0,-.82),.069*bulk,prefix+'calf',0 if kind==2 else 3)
  blob((sign*.12,-.075,-.835),(.08,.145,.07),prefix+'foot',4)
  blob((sign*.12,-.066,-.47),(.025,.003,.035),prefix+'calf',2)
 if kind==3:
  blob((0,-.13,.22),(.22,.025,.24),'chest',6,5,10)
  for sign in [-1,1]:blob((sign*.24,0,.42),(.13,.16,.10),'rarm' if sign>0 else 'larm',6)
  for z in (.08,.21,.34):blob((0,-.16,z),(.163,.018,.045),'chest',4,3,10)
  blob((0,.014,.825),(.132,.119,.078),'head',6,4,10)
 elif kind==1:
  for sign in [-1,1]:blob((sign*.055,-.02,.55),(.018,.022,.045),'neck',2)
  blob((-.01,-.108,.656),(.058,.026,.052),'head',4,4,10)
  for z in (.627,.649,.671):blob((-.01,-.135,z),(.049,.018,.009),'head',5,2,8)
  blob((-.192,.026,.473),(.062,.048,.092),'chest',7,3,8)
 elif kind==2:
  limb((.13,-.14,.429),(-.131,-.146,.105),.029,'chest',7)
  limb((-.17,-.034,.415),(-.33,-.036,.364),.089,'larm',7)
 else:
  blob((0,.029,.773),(.129,.093,.113),'head',3,4,10)
  blob((.022,.094,.25),(.132,.078,.168),'chest',4,4,10)
 # Frayed seams, chest pockets and cuffs remain visible at gameplay distance.
 for sign,prefix in [(-1,'l'),(1,'r')]:
  blob((sign*.110,-.118,.203),(.067,.019,.061),'spine',4,4,8)
  blob((sign*.109,-.129,.242),(.062,.012,.017),'spine',7 if region in (2,3) else 3,3,8)
  blob((sign*.119,-.071,-.635),(.052,.018,.078),prefix+'calf',4 if kind==3 else 3,4,9,True)
  blob((sign*.357,-.065,.346),(.045,.012,.064),prefix+'arm',7 if kind==2 else 3,4,8,True)
 if region==3:
  for x,z in [(-.14,.338),(.11,.16),(-.09,.083)]:
   blob((x,-.126,z),(.028,.012,.040),'spine',7,3,8,True)
 if region==1: # hospital apron and broken nameplate
  blob((0,-.127,.20),(.17,.027,.21),'chest',5,4,10)
  blob((.085,-.159,.33),(.037,.014,.023),'chest',4,3,8)
 elif region==2: # port safety vest and hard hat
  blob((0,-.145,.245),(.175,.037,.18),'chest',7,4,10)
  blob((0,.012,.826),(.135,.12,.061),'head',7,5,12)
 elif region==3: # forestry cap and pack
  blob((.008,.11,.25),(.154,.096,.20),'chest',6,5,10)
  blob((0,.015,.815),(.128,.108,.055),'head',3,4,10)
 if kind==2:
  blob((.012,-.116,.809),(.105,.02,.022),'head',7,3,10)
 elif kind==3:
  limb((-.23,-.14,.32),(.23,-.14,.34),.039,'chest',6)
 mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],faces);mesh.update();obj=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(obj)
 for m in palette:mesh.materials.append(m)
 for poly,mi in zip(mesh.polygons,face_mats):poly.material_index=mi;poly.use_smooth=False
 for n,tag,parent,head,tail in bones:obj.vertex_groups.new(name=n)
 for i,bone in enumerate(weights):obj.vertex_groups[bone].add([i],1,'REPLACE')
 mod=obj.modifiers.new('skin','ARMATURE');mod.object=rig;obj.parent=rig;rig.dff.frame_index=0;obj.dff.frame_index=1;obj.dff.export_normals=True
 bpy.context.view_layer.objects.active=obj;bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);rig.select_set(True)
 options=dict(selected=True,export_frame_names=True,exclude_geo_faces=False,mass_export=False,preserve_positions=True,preserve_rotations=True,directory=str(out),version=0x36003,export_coll=False,coll_ext_type='COLL',apply_coll_trans=False,from_outliner=False,file_name=str(out/(name+'.dff')))
 export_dff(options)
 if '--export-only' not in sys.argv:bpy.ops.wm.save_as_mainfile(filepath=str(out/(name+'.blend')))
 return obj

names=['swmotr3','wmoprea','swmotr5','wmoice']
bpy.context.preferences.filepaths.save_version=0
regional=('wmosci','wmyconb','cwmofr')
if '--review-only' not in sys.argv:
 for kind,name in enumerate(names):build(name,kind)
 for region,name in enumerate(regional,1):build(name,0,region)
if '--export-only' in sys.argv:sys.exit(0)
names+=list(regional)
# A review render of the actual authored mesh, independent of GTA.
bpy.ops.object.select_all(action='SELECT');bpy.ops.object.delete(use_global=False)
# Import four exported DFFs through DragonFF to validate the export and render the models.
from dragonff.ops.dff_importer import import_dff
for i,name in enumerate(names):
 before=set(bpy.data.objects)
 import_dff({'file_name':str(out/(name+'.dff')),'txd_images':{},'create_backfaces':False,'materials_naming':'DEF','image_ext':'PNG','connect_bones':False,'use_mat_split':False,'import_normals':True,'group_materials':True,'remove_doubles':False})
 for ob in set(bpy.data.objects)-before:
  if ob.parent is None:ob.location.x+=(i-(len(names)-1)/2)*1.10
bpy.ops.object.camera_add(location=(1.5,-11.0,2.8));cam=bpy.context.object;cam.data.type='ORTHO';cam.data.ortho_scale=8.9;direction=Vector((0,0,.05))-cam.location;cam.rotation_euler=direction.to_track_quat('-Z','Y').to_euler();bpy.context.scene.camera=cam
for pos,power,size in [((0,-4,5),600,6),((-4,1,3),350,5),((4,2,3),500,4)]:
 bpy.ops.object.light_add(type='AREA',location=pos);light=bpy.context.object;light.data.energy=power;light.data.shape='DISK';light.data.size=size;light.rotation_euler=(Vector((0,0,0))-light.location).to_track_quat('-Z','Y').to_euler()
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=32;scene.cycles.use_denoising=False;scene.render.resolution_x=1540;scene.render.resolution_y=640;scene.render.resolution_percentage=100;scene.world.color=(.07,.08,.09);scene.render.filepath=str(ROOT/'client/infected-preview.png');bpy.ops.render.render(write_still=True)

"""Déplier une copie du décor. La pose, les UV source et les cartes de matière restent dans le .blend livré."""
from pathlib import Path
import bpy,math,sys,numpy as np
from collections import defaultdict
from mathutils import Matrix
from importer import verifier, MODELE
C=Path("cache").resolve()
C.mkdir(exist_ok=True)
modele=Path(sys.argv[1]).resolve()
verifier(modele, MODELE)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.open_mainfile(filepath=str(modele), load_ui=False, use_scripts=False)
sc=bpy.context.scene
objs=[o for o in sc.objects if o.type in ('MESH','CURVE') and not o.hide_render]
def select(oo):
    bpy.ops.object.select_all(action='DESELECT')
    for o in oo:o.select_set(True)
    bpy.context.view_layer.objects.active=oo[0]
for o in objs:
    if o.name.startswith('old_bed'):
        # Maillage du jeu : écarter uniquement le treillis devenu invisible sous le matelas.
        import bmesh
        b=bmesh.new();b.from_mesh(o.data)
        def cache(v):
            x,y,z=o.matrix_world@v.co
            return -.001+(-1.673)<x<.194 and .206<y<1.014 and .143<z<.209
        bmesh.ops.delete(b,geom=[v for v in b.verts if cache(v)],context='VERTS')
        b.to_mesh(o.data);b.free();o.data.update()
    if o.name=='Human':
        for m in o.modifiers:
            if m.type=='SUBSURF':m.levels=m.render_levels=1
    for n,r in [('Human.male',.72),('potted',.043),('old_bed',.70),('desk_lamp',.85),('Panneau',.5)]:
        if o.name.startswith(n):
            red=o.modifiers.new('Jeu','DECIMATE');red.ratio=r
    if o.name.startswith(('Tapis','Couvre-lit')):
        o.modifiers.clear()
        if o.name.startswith('Tapis'):
            red=o.modifiers.new('Jeu','DECIMATE');red.ratio=.26
select(objs)
bpy.ops.object.convert(target='MESH')
bpy.ops.object.parent_clear(type='CLEAR_KEEP_TRANSFORM')
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
groupes=defaultdict(list)
for o in bpy.context.selected_objects:
    assert o.type=='MESH'
    n=o.name
    if n=='Human' or n.startswith(('Human.high','Incisive')):k='peau'
    elif n.startswith('Human.male'):k='denim'
    elif n.startswith('Human.eyebrow'):k='sourcils'
    elif n.startswith('Tapis'):k='tapis'
    elif n.startswith('Couvre-lit'):k='couverture'
    elif n=='Papier peint':k='papier'
    elif n=='Parquet':k='parquet'
    elif n.startswith(('Ciel','Tour','Lumière','Phare','Baies','Trafic')):k='ville'
    elif n.startswith(('Mur','Plafond','Plinthe','Huisserie','Traverse','Appui','Tringle','Panneau')):k='murs'
    elif n.startswith(('old_bed','Matelas','throw_pillow')):k='lit'
    elif n.startswith(('Console','Fond','Séparations','Pied','Disque','Tranche')):k='meuble'
    elif n.startswith(('Lave','Magma','Cordon','boombox','desk_lamp','potted','Affiche','Cadre')):k='radio'
    else:k='sol'
    groupes[k].append(o)
    d=o.data
    # Classe par triangle, en parallèle du format sommet portable.
    tag=0
    if n.startswith('Magma '):tag=10+int(n.split()[1])
    if n.startswith('Trafic'):tag=18 if o.data.materials[0].name=='Baie 1' else 19
    if n.startswith('Lave • globe'):tag=20
    if n.startswith('Phare aviation'):tag=21
    if n.startswith('Baies'):tag=30
    if n.startswith('Affiche'):tag=40
    if n.startswith('Tour'):tag=50
    if tag:d.attributes.new('identite','INT','FACE').data.foreach_set('value',np.full(len(d.polygons),tag,np.int32))
    if not d.uv_layers:d.uv_layers.new(name='UVMap')
    d.uv_layers[0].name='UVMap'
    # Conserver les volumes locaux pour le grain procédural après l'assemblage.
    co=np.empty((len(d.vertices),3),np.float32);d.vertices.foreach_get('co',co.ravel())
    d.attributes.new('grain_local','FLOAT_VECTOR','POINT').data.foreach_set('vector',((co-co.min(0))/np.maximum(np.ptp(co,axis=0),.0001)).ravel())
for m in bpy.data.materials:
    if not m.node_tree:continue
    nodes=m.node_tree.nodes
    for x in list(nodes):
        if x.type=='TEX_NOISE' and not x.inputs['Vector'].links:
            a=nodes.new('ShaderNodeAttribute');a.attribute_name='grain_local'
            m.node_tree.links.new(a.outputs['Vector'],x.inputs['Vector'])
        if x.type=='NORMAL_MAP' and not x.uv_map:x.uv_map='UVMap'
# Rectangles en pixels. Les grandes surfaces régulières ont leurs propres coutures.
zones={
 'peau':(0,0,0,1110,1170),'denim':(0,1110,0,938,1170),
 'tapis':(0,0,1170,1598,878),'sol':(0,1598,1170,450,748),'sourcils':(0,1598,1918,450,130),
 'couverture':(1,0,0,1050,638),'papier':(1,0,638,1050,475),'parquet':(1,0,1113,1050,667),
 'murs':(1,0,1780,736,268),'ville':(1,736,1780,314,268),
 'lit':(1,1050,0,998,700),'meuble':(1,1050,700,998,598),'radio':(1,1050,1298,998,750)}
groupes_fin=[[],[]]
for k,li in groupes.items():
    i,x,y,w,h=zones[k];select(li)
    if len(li)>1:bpy.ops.object.join()
    o=bpy.context.object;o.name=k;d=o.data
    print(k,len(d.loop_triangles),flush=True)
    a=d.uv_layers.new(name='Atlas')
    d.uv_layers.active_index=len(d.uv_layers)-1
    d.uv_layers['UVMap'].active_render=True
    if k in ('tapis','couverture','parquet','papier','sourcils'):
        uv=np.empty((len(d.loops),2),np.float32);d.uv_layers['UVMap'].data.foreach_get('uv',uv.ravel())
    else:
        bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(65),island_margin=.0032 if k in ('peau','denim','lit') else .0045,margin_method='FRACTION',correct_aspect=False,scale_to_bounds=True)
        bpy.ops.object.mode_set(mode='OBJECT')
        uv=np.empty((len(d.loops),2),np.float32);d.uv_layers['Atlas'].data.foreach_get('uv',uv.ravel())
    if k=='sourcils':print('UV source',uv.min(0),uv.max(0),flush=True)
    uv=(uv-uv.min(0))/np.maximum(np.ptp(uv,axis=0),1e-6)
    uv[:,0]=(x+5+uv[:,0]*(w-10))/2048
    uv[:,1]=(y+5+uv[:,1]*(h-10))/2048
    d.uv_layers['Atlas'].data.foreach_set('uv',uv.ravel())
    d.uv_layers['UVMap'].active_render=True
    groupes_fin[i].append(o)
for i,li in enumerate(groupes_fin):
    select(li);bpy.ops.object.join();o=bpy.context.object;o.name=['Proche','Fond'][i]
    d=o.data;d.uv_layers['UVMap'].active_render=True
    d.uv_layers.active_index=d.uv_layers.find('Atlas')
    print(o.name,len(d.loop_triangles),len(d.materials),flush=True)
    assert len(d.loop_triangles)<666666 and o.matrix_world==Matrix.Identity(4)
bpy.ops.wm.save_as_mainfile(filepath=str(C/'deplie.blend'),compress=True)

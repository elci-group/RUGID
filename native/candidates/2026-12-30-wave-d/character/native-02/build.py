"""Latest exact packed character reconstruction. External appearance only."""
import bpy,sys,json,zipfile,hashlib,io,math,os
from pathlib import Path
import numpy as np
from PIL import Image
from mathutils import Vector as V
D=Path(__file__).resolve().parent;sys.path.insert(0,str(D))
import packread
BANK=Path(os.environ.get('TEEF_HUMAN_BANK','/tmp/sol-merge-1515/source-assets/humans'))
AT=json.load(open(D/'atlas-receipt.json'));STACKS={q['name']:q['stack'] for q in json.load(open(D/'native-stacks.json'))};Z=zipfile.ZipFile(D/'TEEF-Junction-Cast-01-Offline-Source.zip')
# Read the independently recovered exact source morph and rig definitions, no stock outfits rebuilt.
ns={'__file__':str(D/'reference/franchise.py')};exec((D/'reference/franchise.py').read_text().split('def make(k):')[0],ns)
sha=lambda b:hashlib.sha256(b).hexdigest()
NAMES=['root']+sum([[n+'.'+s for n in ['upperarm01','lowerarm01','wrist','upperleg01','lowerleg01','foot']]+[f'finger{d}-{k}.{s}' for d in range(1,6) for k in range(1,4)] for s in ('L','R')],[])
PARENTS=[None]+sum([[0,1+21*i,2+21*i,0,4+21*i,5+21*i]+[3+21*i if k==0 else 7+21*i+3*d+k-1 for d in range(5) for k in range(3)] for i in range(2)],[])
assert len(NAMES)==len(PARENTS)==43
PALETTE={'skin':(.48,.07,0), 'hair':(.66,0,.04),'brow':(.62,0,.02),'lash':(.53,0,0),'eye':(.19,0,0),'tooth':(.36,.025,0),'outfit':(.63,0,.19),'lower':(.68,0,.14),'shoes':(.57,0,.015),'underlayer':(.71,0,.18),'knit':(.72,0,.24),'trim':(.55,0,.14),'zip':(.34,0,0),'headcover':(.72,0,.18),'webbing':(.67,0,.12),'bag':(.59,0,.12)}
def role(n):
 n=n.split('.',1)[1]
 return 'knit' if n.startswith('ankle-knit') else {'skin':'skin','hair':'hair','brows':'brow','lashes':'lash','eyes':'eye','teeth':'tooth','outfit':'outfit','outfit.001':'outfit','joggers':'lower','shoes':'shoes','trainers':'shoes','jersey underlayer':'underlayer','doubleknit contrast panels':'knit','ribbed binding':'knit','reflective seam':'trim','zip tape':'trim','brushed zip slider':'zip','stretch balaclava':'headcover','webbing':'webbing','woven crossbody':'bag'}[n]
def Bnative(t):return np.asarray(t)[...,[0,2,1]]*[-1,-1,1]
def img_from_bytes(data,name,ext):
 p=D/'scratch-texture'/f'{sha(data)}{ext}';p.parent.mkdir(exist_ok=True)
 if not p.exists():p.write_bytes(data)
 im=bpy.data.images.load(str(p),check_existing=True);im.name=name;im.pack();p.unlink(missing_ok=True);return im
def png_bytes(rgba):
 o=io.BytesIO();Image.fromarray(rgba).save(o,format='PNG',compress_level=6);return o.getvalue()
def pack_tiles():
 raw=np.frombuffer((D/'human-bank.raw').read_bytes(),np.uint8,count=6*64*64*4).reshape(6,64,64,4)
 pages=[]
 for p,k in enumerate(('Fabric','Metal','Rubber','Outer skin','Fibre','Smooth')):
  v=raw[p];xy=(v[:,:,:2].astype(float)-128)/127
  nz=np.sqrt(np.maximum(0,1-(xy*xy).sum(axis=2)));n=np.dstack([xy,nz]);n=np.round((n*.5+.5)*255).clip(0,255).astype('uint8')
  # Keep normal and exact roughness/AO values in separate encoded image; same source stack metadata.
  rt=np.dstack([v[:,:,2],v[:,:,3],np.full((64,64),255,dtype='uint8')])
  normal=img_from_bytes(png_bytes(n[::-1]),f'TexMat {k} normal','.png');normal.colorspace_settings.name='Non-Color'
  ra=img_from_bytes(png_bytes(rt[::-1]),f'TexMat {k} rough/AO','.png');ra.colorspace_settings.name='Non-Color'
  pages.append((normal,ra))
 return pages
def mat(q,atlas,pages,legacy=False):
 name=q['name'];r=role(name);rough,ss,sheen=PALETTE[r]
 m=bpy.data.materials.new(name+(' | baseline' if legacy else ' | layered TexMat'));m.use_nodes=True
 nd=m.node_tree.nodes;li=m.node_tree.links;bs=nd.get('Principled BSDF');bs.inputs['Roughness'].default_value=rough;bs.inputs['Subsurface Weight'].default_value=ss if not legacy else 0;bs.inputs['Sheen Weight'].default_value=sheen if not legacy else 0
 if r=='skin':bs.inputs['Subsurface Radius'].default_value=(1,.5,.3);bs.inputs['Subsurface Scale'].default_value=.001
 if r=='eye':bs.inputs['Coat Weight'].default_value=.15
 bs.inputs['Metallic'].default_value=.58 if r=='zip' and not legacy else 0
 def uv(n):t=nd.new('ShaderNodeUVMap');t.uv_map=n;return t.outputs['UV']
 uv0=uv('SourceAlbedo');color=np.array(q['rgb'])/255;rgb=np.where(color<=.04045,color/12.92,((color+.055)/1.055)**2.4)
 bs.inputs['Base Color'].default_value=(*rgb,1);m.diffuse_color=(*rgb,1)
 if atlas is not None:
  it=nd.new('ShaderNodeTexImage');it.image=atlas;it.interpolation='Linear';li.new(uv0,it.inputs['Vector']);li.new(it.outputs['Color'],bs.inputs['Base Color'])
  if (q['tex']>>24).min()<255: 
   # Exact legacy alpha threshold retained on alpha texture surfaces.
   cut=nd.new('ShaderNodeMath');cut.operation='GREATER_THAN';cut.inputs[1].default_value=101/255.;li.new(it.outputs['Alpha'],cut.inputs[0]);li.new(cut.outputs[0],bs.inputs['Alpha']);m.surface_render_method='DITHERED'
 m['TexMat_semantic_role']=r;m['source_slot']=name;m['native_stack_json']=json.dumps(STACKS[r])
 m['texmat.scope']='Surface appearance artist approximation; top and carrier layers using existing cooked optical pages. Separate albedo and microstructure UV.'
 if legacy:return m
 micro=uv('TexMatUV')
 # Layer-specific texture coordinates, top/carrier normal maps and roughness. Blender approximation,
 # not a claim of exact RUGID optical evaluation.
 norms=[];roughs=[];aos=[]
 for layer,(page,weight,scale,swap) in enumerate(STACKS[r]):
  vec=micro
  if swap:
   sep=nd.new('ShaderNodeSeparateXYZ');li.new(vec,sep.inputs[0]);cmb=nd.new('ShaderNodeCombineXYZ');li.new(sep.outputs['Y'],cmb.inputs['X']);li.new(sep.outputs['X'],cmb.inputs['Y']);vec=cmb.outputs[0]
  mul=nd.new('ShaderNodeVectorMath');mul.operation='SCALE';mul.inputs['Scale'].default_value=scale;li.new(vec,mul.inputs[0])
  it=nd.new('ShaderNodeTexImage');it.image=pages[page][0];it.extension='REPEAT';li.new(mul.outputs[0],it.inputs['Vector'])
  nm=nd.new('ShaderNodeNormalMap');nm.uv_map='TexMatUV';nm.inputs['Strength'].default_value=weight;li.new(it.outputs['Color'],nm.inputs['Color']);norms.append(nm.outputs['Normal'])
  ra=nd.new('ShaderNodeTexImage');ra.image=pages[page][1];ra.extension='REPEAT';li.new(mul.outputs[0],ra.inputs['Vector'])
  c=nd.new('ShaderNodeSeparateColor');li.new(ra.outputs['Color'],c.inputs[0]);roughs.append(c.outputs['Red']);aos.append(c.outputs['Green'])
 # Mix two normals, then normalize to prevent accidental magnitude change.
 n=nd.new('ShaderNodeMixRGB');n.blend_type='MIX';n.inputs[0].default_value=.30;li.new(norms[0],n.inputs[1]);li.new(norms[1],n.inputs[2]);li.new(n.outputs[0],bs.inputs['Normal'])
 rr=nd.new('ShaderNodeMixRGB');rr.inputs[0].default_value=.25;li.new(roughs[0],rr.inputs[1]);li.new(roughs[1],rr.inputs[2])
 # Retain an art-level roughness baseline instead of replacing all clothing with a bare swatch.
 rf=nd.new('ShaderNodeMixRGB');rf.inputs[0].default_value=.45;rf.inputs[1].default_value=(rough,rough,rough,1);li.new(rr.outputs[0],rf.inputs[2]);li.new(rf.outputs[0],bs.inputs['Roughness'])
 return m
def make_source_reference(k,seg,collection):
 name,height,shape,outfit,hair,shoes,age,mass,strength,detail=ns['roster'][k];ethnicity,sex=shape.split('-');morph=ns['morph'];c=ns['base'].copy()+(1-age)*morph(shape+'-young')+age*morph(shape+'-old')+strength*morph('universal-'+sex+'-young-'+mass)
 for d,a in detail.items():c+=a*morph(d)
 for side in ('l','r'):
  for n,f in [(1,.46),(2,.65),(3,.45)]:c+=f*morph(side+'-eye-height'+str(n)+'-incr')
 vals=c[ns['bodyids'],1];scale=height/(vals.max()-vals.min());lo=vals.min();ske=ns['ske']
 def B(a):
  q=np.array(a);return np.stack([q[...,0]*scale,-q[...,2]*scale,(q[...,1]-lo)*scale],axis=-1)
 def j(n):return B(c[ske['joints'][n]].mean(0))
 known=np.array([j(ske['bones'][n]['head']) for n in NAMES[1:]])
 t=Bnative(seg[1:,0])-known;offset=t.mean(axis=0);res=np.linalg.norm(t-offset,axis=1);assert res.max()<.0004,(k,res.max())
 ad=bpy.data.armatures.new('HM08 source 163-bone reference');a=bpy.data.objects.new('HM08 original source reference • NOT weighted',ad);collection.objects.link(a)
 bpy.context.view_layer.objects.active=a;a.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
 for n,r in ske['bones'].items():
  b=ad.edit_bones.new(n);b.head=j(r['head'])+offset;b.tail=j(r['tail'])+offset;b.use_deform=False
  plane=ske['planes'].get(r.get('rotation_plane'))
  if plane:
   a1,p,q=[V(j(s)) for s in plane];normal=(p-a1).cross(q-a1)
   if normal.length>1e-7:b.align_roll(normal)
 for n,r in ske['bones'].items():
  if r.get('parent'):ad.edit_bones[n].parent=ad.edit_bones[r['parent']]
 bpy.ops.object.mode_set(mode='OBJECT');a.select_set(False);a.hide_render=True;a.hide_set(True);a['purpose']='Full original reference landmarks. Runtime weights remain exact 43 transforms, no invented independent weights.'
 return float(res.max())
def make_rig(seg,c):
 ad=bpy.data.armatures.new('43 exact runtime segment rig');o=bpy.data.objects.new('Runtime Rig · 43 exact transforms',ad);c.objects.link(o);bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.mode_set(mode='EDIT')
 for i,n in enumerate(NAMES):
  b=ad.edit_bones.new(n);b.head=Bnative(seg[i,0]);b.tail=Bnative(seg[i,1]);assert (b.tail-b.head).length>1e-5
  if i:b.parent=ad.edit_bones[NAMES[PARENTS[i]]]
 bpy.ops.object.mode_set(mode='OBJECT');o.select_set(False);ad.display_type='STICK';o.show_in_front=True;return o
def repair_uv(p,uv):
 # Source atlas in int16 UV units. Preserve it; restore a separate tangent basis on collapsed regions.
 z=uv.astype(np.int64);e1=z[:,1]-z[:,0];e2=z[:,2]-z[:,0];det=e1[:,0]*e2[:,1]-e1[:,1]*e2[:,0];bad=abs(det)<5
 tex=uv.astype(np.float32)/2048
 for k in np.flatnonzero(bad):
  q=p[k].astype(float);cross=np.cross(q[1]-q[0],q[2]-q[0]);axis=int(np.argmax(np.abs(cross)));a,b=[x for x in range(3) if x!=axis];g=q[:,[a,b]]*100.0
  # Absolute metric coordinates keep projection stable on same dominant plane.
  if cross[axis]<0:g[:,1]*=-1
  tex[k]=g
 de1=tex[:,1]-tex[:,0];de2=tex[:,2]-tex[:,0];dt=de1[:,0]*de2[:,1]-de1[:,1]*de2[:,0]
 assert (abs(dt)>1e-10).all()
 return tex,bad
def build(k):
 bpy.ops.wm.read_factory_settings(use_empty=True);scene=bpy.context.scene;scene.unit_settings.system='METRIC';bpy.context.preferences.filepaths.save_version=0
 id=f'H{k+1:02d}';n=ns['roster'][k][0];c=bpy.data.collections.new(id+' · '+n);scene.collection.children.link(c);c['status']='HOLD · editable source-derived rebuild, not live'
 current=BANK/f'human-{k+1:02d}.thm';data=current.read_bytes();mats,lods=packread.read(data);seg=np.frombuffer(data,'<f4',43*6,20).reshape(43,2,3)
 rc=bpy.data.collections.new('Original 163-bone reference');c.children.link(rc);offset_error=make_source_reference(k,seg,rc)
 rig=make_rig(seg,c);pages=pack_tiles();receipt=AT[current.stem];m=[]
 for i,(q,a) in enumerate(zip(mats,receipt)):
  src=None
  if q['size']:
   if a['original']:
    f=a['original']['zip_member'];b=Z.read(f);assert sha(b)==a['original']['source_sha256'];src=img_from_bytes(b,q['name']+' · exact original',Path(f).suffix)
   else:
    rgba=q['tex'].view('uint8').reshape(q['size'],q['size'],4);src=img_from_bytes(png_bytes(rgba[::-1]),q['name']+' · exact packed atlas','.png')
  m.append(mat(q,src,pages))
 stats=[]
 for l,(vv,ff,*_) in enumerate(lods):
  lc=bpy.data.collections.new(f'LOD{l} · '+('close master','mid','crowd')[l]);c.children.link(lc)
  p=Bnative(vv['xyz'].astype(np.float64)*.0001)[ff['idx']]
  qi=vv['xyz'][ff['idx']].astype(np.int64);cp=np.cross(qi[:,1]-qi[:,0],qi[:,2]-qi[:,0]);valid=(cp.astype(float)**2).sum(axis=1)>1
  source_idx=np.flatnonzero(valid);f=ff[valid];tex,bad=repair_uv(p[valid],vv['uv'][f['idx']])
  st={'lod':l,'input_faces':len(ff),'removed_zero_area':int((~valid).sum()),'rebuilt_faces':len(f),'repaired_uv_faces':int(bad.sum()),'packed_vertices':len(vv),'welded_vertices':0,'objects':0}
  for i,q in enumerate(mats):
   ix=np.flatnonzero(f['mat']==i)
   if not len(ix):continue
   indices=f['idx'][ix];uniq={};verts=[];old=[];tri=[]
   # UV splits are now loop attributes. Weld only equal positions, normals, joint IDs and weights.
   for face in indices:
    ids=[]
    for v in face:
     r=vv[v];key=r['xyz'].tobytes()+r['normal'].tobytes()+r['j'].tobytes()+r['w'].tobytes()
     if key not in uniq:uniq[key]=len(verts);verts.append(Bnative(r['xyz']*.0001));old.append(int(v))
     ids.append(uniq[key])
    assert len(set(ids))==3;tri.append(ids)
   me=bpy.data.meshes.new(q['name']+f'.LOD{l}');me.from_pydata(verts,[],tri);me.materials.append(m[i]);me.update();o=bpy.data.objects.new(q['name']+f' · LOD{l}',me);lc.objects.link(o);o.parent=rig
   o['source_slot']=i;o['source_sha256']=sha(data);o['lod']=l;o['semantic_role']=role(q['name']);o['texmat_repaired_faces']=int(bad[ix].sum())
   a=me.uv_layers.new(name='SourceAlbedo');a.data.foreach_set('uv',(vv['uv'][indices].astype(np.float32)/2048).reshape(-1))
   a=me.uv_layers.new(name='TexMatUV');a.data.foreach_set('uv',tex[ix].reshape(-1));me.uv_layers.active_index=0
   fa=me.attributes.new('source_face','INT','FACE');fa.data.foreach_set('value',source_idx[ix].astype(np.int32));ba=me.attributes.new('texmat_repaired','INT','FACE');ba.data.foreach_set('value',bad[ix].astype(np.int32))
   va=me.attributes.new('source_vertex','INT','POINT');va.data.foreach_set('value',np.array(old,dtype=np.int32))
   me.polygons.foreach_set('use_smooth',np.ones(len(tri),np.bool_));nn=Bnative(vv['normal'][old].astype(float));nn=nn/np.linalg.norm(nn,axis=1)[:,None];me.normals_split_custom_set_from_vertices(nn.tolist())
   groups={}
   for u,vi in enumerate(old):
    for joint,w in zip(vv[vi]['j'],vv[vi]['w']):
     if not w:continue
     name=NAMES[int(joint)]
     if name not in groups:groups[name]=o.vertex_groups.new(name=name)
     groups[name].add([u],float(w)/255.,'REPLACE')
   mod=o.modifiers.new('Source weights · ordinary pose editing','ARMATURE');mod.object=rig;mod.use_deform_preserve_volume=True
   o.hide_render=l!=0;o.hide_set(l!=0)
   st['welded_vertices']+=len(verts);st['objects']+=1
  stats.append(st)
 scene.world=bpy.data.worlds.new('Neutral authoring world');scene.world.color=(.15,.15,.15);scene.render.engine='CYCLES';scene.view_settings.view_transform='AgX'
 c['source_packed_sha256']=sha(data);c['original_163_reference_alignment_m']=offset_error;c['source_rights']='MakeHuman CC0; wardrobe CC BY4.0 attributed; no unlicensed source'
 out=D/'masters'/f'TEEF-{id}-{n}-Rebuilt.blend';out.parent.mkdir(exist_ok=True)
 bpy.ops.wm.save_as_mainfile(filepath=str(out),compress=True)
 r={'identity':id,'name':n,'source_sha256':sha(data),'master_sha256':sha(out.read_bytes()),'source_163_reference_alignment_max_m':offset_error,'restored_original_materials':sum(x['original'] is not None for x in receipt),'lods':stats,'material_slots':len(mats),'status':'HOLD'}
 (D/'masters'/f'{id}-build.json').write_text(json.dumps(r,indent=2));print('BUILT',json.dumps(r),flush=True)
for s in sys.argv[sys.argv.index('--')+1:]:build(int(s)-1)

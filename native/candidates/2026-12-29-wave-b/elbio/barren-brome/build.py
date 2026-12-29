"""ELBIO T017 barren brome: morphology-based geometry, independent of texture/photo pixels."""
import bpy,math,random,json,os
from pathlib import Path
from mathutils import Vector as V
from math import sin,cos,pi
R=random.Random(170022);D=Path('/tmp/elbio-wave22-brome');bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene;scene.unit_settings.system='METRIC';scene.unit_settings.length_unit='METERS'
root=bpy.data.collections.new('ELBIO-T017-V01 | flowering barren brome');scene.collection.children.link(root);root.asset_mark()
root['asset_id']='ELBIO-T017-V01';root['scientific_name']='Bromus sterilis L. (Anisantha sterilis)';root['growth_stage']='flowering annual loose tuft; source-informed not specimen reconstruction';root['material_scope']='external geometric proxy volumes; not measured tissues';root['quality']='HOLD'
review=bpy.data.collections.new('REVIEW STUDIO | excluded from native stream');scene.collection.children.link(review)
roles={
71:('Green culm and drooping pedicels',(.10,.21,.044),.49,.00018,'culm_pedicel'),
72:('Soft hairy narrow green blade',(.07,.23,.045),.48,.00013,'lamina'),
73:('Sheath ligule and purple-suffused nodes',(.18,.16,.075),.55,.00013,'sheath_ligule'),
74:('Unequal lanceolate glumes',(.18,.31,.068),.55,.00009,'glume'),
75:('Overlapping green lemma and palea',(.20,.33,.09),.57,.000075,'lemma_palea'),
76:('Fine long straw-green awns and sparse hair',(.37,.39,.15),.62,.000032,'awn_hair'),
77:('Fibrous roots',(.18,.105,.035),.75,.0004,'roots')}
mats={}
for i,(name,c,r,t,role) in roles.items():
 m=bpy.data.materials.new(name);m.diffuse_color=(*c,1);m.use_nodes=True;p=m.node_tree.nodes.get('Principled BSDF');p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Specular IOR Level'].default_value=.17 if i in (72,75,76) else .23
 m['TexMat_role']=i;m['texmat.role']=role;m['texmat.thickness_m']=t;m['texmat.optical']='botanical_dielectric_visual_proxy';m['physical_scope']='appearance and closed shell proxy, no measured histology or BRDF'
 nd=m.node_tree.nodes;lk=m.node_tree.links;uv=nd.new('ShaderNodeTexCoord');tex=nd.new('ShaderNodeTexNoise');tex.inputs['Scale'].default_value=11 if i<74 else 16;tex.inputs['Detail'].default_value=3
 lk.new(uv.outputs['UV'],tex.inputs['Vector']);cr=nd.new('ShaderNodeValToRGB');cr.color_ramp.elements[0].color=(*(x*.55 for x in c),1);cr.color_ramp.elements[1].color=(*(x*1.32 for x in c),1);lk.new(tex.outputs['Fac'],cr.inputs[0]);lk.new(cr.outputs['Color'],p.inputs['Base Color']);bn=nd.new('ShaderNodeBump');bn.inputs['Strength'].default_value=.10 if i<74 else .23;bn.inputs['Distance'].default_value=.00004 if i<74 else .000025;lk.new(tex.outputs['Fac'],bn.inputs['Height']);lk.new(bn.outputs[0],p.inputs['Normal'])
 if i<74:p.inputs['Coat Weight'].default_value=.022;p.inputs['Subsurface Weight'].default_value=.015
 mats[i]=m
class Mesh:
 def __init__(self):self.v=[];self.f=[];self.uv=[];self.r=[]
 def vert(self,p):self.v.append(tuple(p));return len(self.v)-1
 def face(self,ids,uv,role):self.f.append(ids);self.uv.append(uv);self.r.append(role)
 def close(self,name,coll,props={}):
  if not self.f:return
  me=bpy.data.meshes.new(name);me.from_pydata(self.v,[],self.f);me.update();o=bpy.data.objects.new(name,me);coll.objects.link(o)
  for i in roles:me.materials.append(mats[i])
  lay=me.uv_layers.new(name='MetricUV')
  for i,f in enumerate(me.polygons):
   f.material_index=self.r[i]-71;f.use_smooth=True
   for j,li in enumerate(f.loop_indices):lay.data[li].uv=self.uv[i][j]
  for k,v in props.items():o[k]=v
  return o
def tube(m,pts,rads,rs,n=8):
 rings=[];dist=[0.]
 for i,p in enumerate(pts):
  if i:dist.append(dist[-1]+(p-pts[i-1]).length)
  t=(pts[min(len(pts)-1,i+1)]-pts[max(0,i-1)]).normalized();u=t.cross(V((0,0,1)))
  if u.length<1e-5:u=t.cross(V((0,1,0)))
  u.normalize();v=t.cross(u).normalized();rings.append([m.vert(p+rads[i]*(u*cos(2*pi*j/n)+v*sin(2*pi*j/n))) for j in range(n)])
 for i in range(len(pts)-1):
  rr=rs[i] if isinstance(rs,list) else rs
  for j in range(n):
   k=(j+1)%n;uv=[(j/n,dist[i]/.01),((j+1)/n,dist[i]/.01),((j+1)/n,dist[i+1]/.01),(j/n,dist[i+1]/.01)];m.face((rings[i][j],rings[i][k],rings[i+1][k],rings[i+1][j]),uv,rr)
 for i,rev in [(0,True),(-1,False)]:
  cen=m.vert(pts[i]);rr=(rs[0 if i==0 else -1] if isinstance(rs,list) else rs)
  for j in range(n):
   k=(j+1)%n;f=[cen,rings[i][j],rings[i][k]];uv=[(.5,.5),(.5+.5*cos(2*pi*j/n),.5+.5*sin(2*pi*j/n)),(.5+.5*cos(2*pi*k/n),.5+.5*sin(2*pi*k/n))]
   if rev:f.reverse();uv.reverse()
   m.face(f,uv,rr)
import bmesh
def frame(d):
 d=d.normalized();u=d.cross(V((0,0,1)))
 if u.length<1e-5:u=d.cross(V((0,1,0)))
 u.normalize();return u,d.cross(u).normalized()
stem,leafmat,headmat,rootmat=Mesh(),Mesh(),Mesh(),Mesh()
manifest={'culms':[],'leaves':[],'heads':[],'spikelets':[],'roots':[]}
def ribbon(m,b,d,u,L,W,role,curve,th,N=12,M=4):
 d=d.normalized();u=u.normalized();v=d.cross(u).normalized();pts=[]
 def pos(t,q):
  w=W/2*max(.025,min(1,(1-t)*1.9))*min(1,.72+t*3)
  return b+d*L*t+V((0,0,curve*t*t))+u*q*w+v*(.19*w*(1-q*q)+.05*w*sin(3*pi*t)*q)
 for sign in [1,-1]:
  for i in range(N+1):
   for j in range(M+1):
    pts.append(m.vert(pos(i/N,j*2/M-1)+v*sign*th/2))
 S=(N+1)*(M+1);row=M+1
 for i in range(N):
  for j in range(M):
   a=i*row+j
   for side in [0,1]:
    ids=[a,a+1,a+row+1,a+row];uv=[(W*j/M,L*i/N),(W*(j+1)/M,L*i/N),(W*(j+1)/M,L*(i+1)/N),(W*j/M,L*(i+1)/N)]
    if side:ids=[x+S for x in ids[::-1]];uv=uv[::-1]
    m.face([pts[k] for k in ids],uv,role)
 def edge(a,b):
  length=(V(m.v[pts[b]])-V(m.v[pts[a]])).length
  m.face([pts[k] for k in [a,b,b+S,a+S]],[(0,0),(length,0),(length,th),(0,th)],role)
 for i in range(N):
  for j in [0,M]:edge(i*row+j,(i+1)*row+j)
 for i in [0,N]:
  for j in range(M):edge(i*row+j,i*row+j+1)
 return pos(1,0)
# Prior project's closed ribbon and tube primitives are retained; new species-specific organ assembly.
manifest={'culms':[],'leaves':[],'heads':[],'spikelets':[],'roots':[],'leaf_hairs':0,'florets':0,'awns':0}
def arcLen(pts):return sum((B-A).length for A,B in zip(pts,pts[1:]))
def blade(b,a,L,W,tag):
 rad=V((cos(a),sin(a),0));u=V((-sin(a),cos(a),0));d=(rad*.72+V((0,0,.70))).normalized()
 # The blade soft droop is handled by actual shaped lamina, not flat billboards.
 tip=ribbon(leafmat,b,d,u,L,W,72,-L*.22,.00010,N=8,M=3)
 manifest['leaves'].append(dict(id=tag,base=list(b),tip=list(tip),nominal_lamina_length_m=L,blade_width_m=W))
 # Sparse individually closed visual hairs on blade edges; not exhaustive trichome density.
 for t in (.24,.49,.71):
  center=b+d*(t*L)+V((0,0,-L*.22*t*t));w=W/2*max(.025,min(1,(1-t)*1.9))*min(1,.72+t*3)
  for sign in (-1,1):
   x=center+u*sign*w;d0=(u*sign+V((0,0,.45))).normalized()
   tube(leafmat,[x,x+d0*.00042],[.000031,.000007],76,3);manifest['leaf_hairs']+=1
 # Slit collar/sheath leaf-base approximation. Continuous small closed curved visible band proxy.
 Ls=R.uniform(.020,.036);a0=stem
 pts=[b+V((0,0,t*Ls)) for t in (0,.5,1)]
 tube(a0,pts,[.00155,.00142,.00130],73,6)
 rib=(rad*.45+V((0,0,1))).normalized()
 ligL=R.uniform(.0016,.0024)
 ribbon(leafmat,b+V((0,0,Ls*.91)),rib,u,ligL,.0023,73,-.00012,.000075,N=4,M=2)
 manifest['leaves'][-1]['ligule_length_m']=ligL
def spikelet(b,axis,tag):
 axis=axis.normalized();u,v=frame(axis);tw=R.uniform(-.9,.9);u,v=u*cos(tw)+v*sin(tw),axis.cross(u*cos(tw)+v*sin(tw)).normalized()
 # Axis is descending, with alternating overtopping boat-shaped lemmas, two unequal glumes and long awns.
 florets=R.randint(5,8);spacing=.0020;L=R.uniform(.0148,.0175);awn=R.uniform(.018,.023)
 spine=spacing*(florets-1)+.003
 tube(headmat,[b,b+axis*(spine*.5),b+axis*spine],[.00024,.00019,.00009],71,5)
 glumes=[R.uniform(.009,.012),R.uniform(.013,.0155)]
 for gi,g in enumerate(glumes):
  sign=1 if gi else -1;rr=(axis+u*(sign*.135)).normalized()
  ribbon(headmat,b+u*(sign*.00022),rr,v,g,.00170 if gi else .00128,74,0,.000065,N=5,M=2)
 lengths=[];awns=[]
 for j in range(florets):
  sign=(-1 if j%2==0 else 1);p=b+axis*(spacing*j+.0013);ll=L*R.uniform(.975,1.025)
  rr=(axis+u*(sign*R.uniform(.10,.19))+v*R.uniform(-.025,.025)).normalized()
  vv=rr.cross(u).normalized()
  # each floret's lemma and its distinct smaller palea, tightly overlapped but individually closed
  tip=ribbon(headmat,p+u*(sign*.00033),rr,vv,ll,.00195,75,0,.00007,N=6,M=3)
  pl=ll*.65;ribbon(headmat,p-u*(sign*.00021),rr,vv,pl,.00148,75,0,.000055,N=4,M=2)
  al=awn*R.uniform(.96,1.04);start=tip-rr*.0012;ad=(rr+u*(sign*.06)).normalized()
  end=start+ad*al;tube(headmat,[start,(start+end)*.5,end],[.000105,.000057,.000011],76,4)
  lengths.append(ll);awns.append(al);manifest['florets']+=1;manifest['awns']+=1
 # Independent extent projection from actual maximum authored awn endpoint (axial estimate with slant).
 span=spacing*(florets-1)+.0013+max(lengths)+max(awns)-.0012
 manifest['spikelets'].append(dict(id=tag,base=list(b),center=list(b+axis*(span*.45)),axis=list(axis),axial_extent_proxy_m=span,florets=florets,glume_lengths_m=glumes,lemma_lengths_m=lengths,awn_lengths_m=awns,palea_ratio=.65))
for i in range(3):
 a=.2+i*2.399963;rad=V((cos(a),sin(a),0));base=rad*R.uniform(.008,.024);H=[.39,.44,.35][i]
 ax=(V((0,0,1))+rad*[.07,.15,.12][i]).normalized()
 pts=[base+ax*H*t+rad*.018*t*t for t in (0,.2,.44,.71,1)]
 tube(stem,pts,[.00132,.00119,.00105,.00088,.00061],[73,71,71,71],8)
 start=pts[-1];manifest['culms'].append(dict(id=f'C{i}',base=list(base),tip=list(start),length_m=arcLen(pts)))
 for j,t in enumerate((.08,.31,.56,.79)):
  b=base+ax*H*t+rad*.018*t*t
  blade(b,a+j*2.34,R.uniform(.10,.20),R.uniform(.0028,.0054),f'C{i}-L{j}')
 # Open central nodding panicle. Primary branch axes long relative to spikelets, few and unequal.
 PL=[.157,.171,.152][i]
 def center(t):return start+ax*(PL*t)+rad*(.028*t*t)-V((0,0,.008*t*t*t))
 hp=[center(t) for t in (0,.25,.50,.75,1)]
 tube(headmat,hp,[.00057,.00047,.00038,.00027,.00012],71,6)
 head={'id':f'H{i}','base':list(start),'tip':list(hp[-1]),'axis_length_m':arcLen(hp),'branches':[]}
 for k,t in enumerate((.11,.29,.46,.63,.80,.95)):
  bb=center(t);az=a+k*2.41+R.uniform(-.35,.35);r=V((cos(az),sin(az),0));B=R.uniform(.075,.100)*(1-.27*t)
  # Initially out-and-up, then pendulous tip; true arc length recorded.
  bp=[bb,bb+r*(B*.38)+V((0,0,B*.12)),bb+r*(B*.77)+V((0,0,B*.01)),bb+r*(B*.93)-V((0,0,B*.24))]
  tube(headmat,bp,[.00028,.00022,.00014,.000076],[73,71,71],5)
  end=bp[-1];axis=(V((0,0,-1))+r*.20).normalized();spikelet(end,axis,f'H{i}-B{k}-0')
  count=1
  if k in (0,2,4):
   o=bp[2];ss=(o+V((-sin(az),cos(az),0))*.018+V((0,0,-.019)))
   tube(headmat,[o,(o+ss)*.5,ss],[.00017,.00012,.00006],71,4)
   spikelet(ss,(axis+V((-sin(az),cos(az),0))*.36).normalized(),f'H{i}-B{k}-1');count+=1
  head['branches'].append(dict(length_m=arcLen(bp),spikelet_count=count))
 # terminal one spikelet on the drooping axis
 terminal=center(1);spikelet(terminal,(V((0,0,-1))+rad*.34).normalized(),f'H{i}-terminal')
 head['center']=list(center(.58)+rad*.038-V((0,0,.028)));manifest['heads'].append(head)
for i in range(5):
 a=i*2.399963+.5;rad=V((cos(a),sin(a),0))
 blade(rad*R.uniform(.010,.028),a,R.uniform(.10,.18),R.uniform(.0027,.005),f'B{i}')
for i in range(18):
 a=i*2.399963;rad=V((cos(a),sin(a),0));b=rad*R.uniform(.006,.027);L=R.uniform(.034,.079)
 pts=[b+rad*(L*t*.46)+V((0,0,-L*t*.85))for t in [0,.24,.54,.80,1]]
 tube(rootmat,pts,[.00042,.00034,.00023,.00013,.000045],77,5)
 manifest['roots'].append(dict(id=f'R{i}',length_m=arcLen(pts),base=list(b),tip=list(pts[-1])))
for m,n in [(stem,'Culms pedicel support and collars'),(leafmat,'Narrow laminae ligules and sparse hairs'),(headmat,'Open drooping panicles and long-awned spikelets'),(rootmat,'Fibrous roots')]:m.close(n,root)
for o in root.all_objects:
 bm=bmesh.new();bm.from_mesh(o.data);bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces));bm.to_mesh(o.data);bm.free();o.data.update()
root['source_scope']='Original model based on Flora of New Zealand Gramineae and inspected 2015 and 2017 CC0 AnRo0002 photographs. No reference pixel texture or scanned actual specimen.'
manifest.update(culm_count=len(manifest['culms']),leaf_count=len(manifest['leaves']),head_count=len(manifest['heads']),spikelet_count=len(manifest['spikelets']),glume_count=2*len(manifest['spikelets']),root_count=len(manifest['roots']))
(D/'organ-manifest.json').write_text(json.dumps(manifest,indent=2));bpy.context.preferences.filepaths.save_version=0;bpy.ops.wm.save_as_mainfile(filepath=str(D/'ELBIO-T017-V01.blend'),compress=True)
print('BROME',manifest['culm_count'],manifest['leaf_count'],manifest['head_count'],manifest['spikelet_count'],manifest['florets'])

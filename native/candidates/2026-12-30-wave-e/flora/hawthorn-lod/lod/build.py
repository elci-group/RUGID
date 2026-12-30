"""Original source-informed late-summer/early-autumn Crataegus monogyna fruiting branch module."""
import bpy,bmesh,math,random,json,sys
from pathlib import Path
from mathutils import Vector as V
from mathutils.geometry import tessellate_polygon
from math import sin,cos,pi
D=Path(__file__).resolve().parent; R=random.Random(9032)
bpy.ops.wm.read_factory_settings(use_empty=True)
S=bpy.context.scene;S.unit_settings.system='METRIC';S.unit_settings.length_unit='METERS';S.unit_settings.scale_length=1
C=bpy.data.collections.new('ELBIO-T009-V01 | fruiting hawthorn shoot');S.collection.children.link(C);C.asset_mark()
C['asset_id']='ELBIO-T009-V01';C['scientific_name']='Crataegus monogyna Jacq.';C['growth_stage']='Early autumn bearing red haws and predominantly green foliage';C["quality"]="HOLD";C["optional_lod"]="LOD1: lamina transverse spans 2 vs 8; original outline knots retained";C['source']='Newham 2022 SINC NeL12, Flora NZ Webb et al. 1988, two licensed actual photographic references'
Mspec={
71:('Grey older bark',(.155,.122,.084),.74,.0009,'bark surface | cork proxy | woody support'),
72:('Red-brown young twigs and axillary spines',(.185,.066,.029),.55,.0004,'cuticle | periderm proxy | woody support'),
73:('Glossy lobed blade adaxial',(.047,.155,.029),.37,.00022,'cuticle | upper palisade proxy | lamina support'),
74:('Paler lobed blade abaxial',(.108,.223,.064),.58,.00022,'cuticle | lower spongy tissue proxy | lamina support'),
75:('Petioles, primary veins, fruit stalks',(.18,.204,.061),.53,.0003,'outer epidermis | pigmented tissue | fibrous support'),
76:('Glossy dark red haw pome',(.25,.013,.025),.21,.0007,'cuticle | red pigmented outer wall | fruit tissue proxy'),
77:('Persistent deflexed brown calyx lobes',(.071,.043,.022),.68,.00022,'dry external layer | fibrous support proxy')}
M={}
for role,(name,c,r,d,layer) in Mspec.items():
 m=bpy.data.materials.new(f'TexMat {role} | {name}');m.diffuse_color=(*c,1);m.use_nodes=True
 m['TexMat_role']=role;m['texmat.thickness_m']=d;m['texmat.scope']='external organ visual proxy';m['texmat.layers']=layer;m['texmat.layer_basis']='illustrative material intent, no measured histology or optical coefficients'
 n=m.node_tree.nodes;l=m.node_tree.links;p=n.get('Principled BSDF')
 p.inputs['Base Color'].default_value=(*c,1);p.inputs['Roughness'].default_value=r;p.inputs['Specular IOR Level'].default_value=.33
 p.inputs['Coat Weight'].default_value=.33 if role==76 else .10 if role==73 else .035;p.inputs['Coat Roughness'].default_value=.15
 p.inputs['Subsurface Weight'].default_value=.06 if role in (73,74,76) else .015
 uv=n.new('ShaderNodeTexCoord');vec=n.new('ShaderNodeVectorMath');vec.operation='MULTIPLY';vec.inputs[1].default_value=(500,160 if role in (71,72) else 380,1);l.new(uv.outputs['UV'],vec.inputs[0])
 noise=n.new('ShaderNodeTexNoise');noise.inputs['Scale'].default_value=2.2;noise.inputs['Detail'].default_value=3.5;l.new(vec.outputs['Vector'],noise.inputs['Vector'])
 ramp=n.new('ShaderNodeValToRGB');ramp.color_ramp.elements[0].position=.12;ramp.color_ramp.elements[1].position=.88
 ramp.color_ramp.elements[0].color=(*(v*.55 for v in c),1);ramp.color_ramp.elements[1].color=(*(min(1,v*1.4) for v in c),1)
 l.new(noise.outputs['Fac'],ramp.inputs['Fac']);l.new(ramp.outputs['Color'],p.inputs['Base Color'])
 bump=n.new('ShaderNodeBump');bump.inputs['Strength'].default_value=.15;bump.inputs['Distance'].default_value=.00014 if role==71 else .00004 if role!=76 else .000012;l.new(noise.outputs['Fac'],bump.inputs['Height']);l.new(bump.outputs[0],p.inputs['Normal']);M[role]=m
sys.path.insert(0,str(D));import primitives as P;P.M=M;P.C=C
Mesh=P.Mesh;tube=P.tube;shell=P.shell;bez=P.bez;axes=P.axes;Z=V((0,0,1))
bark=Mesh();twig=Mesh();blades=Mesh();veins=Mesh();spines=Mesh();haws=Mesh();calyx=Mesh()
man={'scope':'source-informed original external bearing branch module, not a surveyed or complete shrub','branches':[],'leaves':[],'spines':[],'haws':[],'corymbs':[],'macro_world_m':None}
def tapered(mesh,ps,r0,r1,role,nn=10):
 tube(mesh,ps,[r0+(r1-r0)*i/(len(ps)-1) for i in range(len(ps))],role,nn)
def limb(mesh,ps,r0,r1,role,tag,kind):
 tapered(mesh,ps,r0,r1,role,12 if role==71 else 9)
 man['branches'].append({'id':tag,'kind':kind,'points_m':[list(p)for p in ps],'radius0_m':r0,'radius1_m':r1})
def spine(p,d,tag):
 length=R.uniform(.007,.018)
 d=d.normalized();r=.0008
 tapered(spines,[p,p+d*length*.50+Z*.0005,p+d*length],[r,.00039,.000055][0],.000055,72,8)
 man['spines'].append({'id':tag,'length_m':length,'root':list(p),'tip':list(p+d*length)})
def leaf(p,dir,L,W,lobes,tag):
 # Petiolate simple deeply divided deltoid-rhombic leaf. Single lamina, not separate leaflets.
 d=dir.normalized();s=d.cross(Z)
 if s.length<.01:s=d.cross(V((1,0,0)))
 s.normalize();normal=s.cross(d).normalized()
 # Leaf roll varies by branch and short-shoot node without altering size sampling.
 phase=sum((j+1)*ord(c)for j,c in enumerate(tag));roll=.76*sin(phase*1.371)+.21*cos(phase*.73)
 s=(s*cos(roll)+normal*sin(roll)).normalized();normal=s.cross(d).normalized()
 pet=R.uniform(.006,.023);origin=p+d*pet+normal*.0018
 tapered(veins,[p,p.lerp(origin,.52)+normal*.001,origin],.00055,.00038,75,7)
 # Each ascending lobe consists of rounded shoulder, irregular distal teeth, sharp sinus.
 # Use outline scaled to its native nominal width & length. Deep sinus in each side.
 pair=(lobes-1)//2
 outline=[(0,0)]
 for sg in [1,-1]:
  half=[(.025,.014),(.075,.065)]
  if pair==1:
   lobe_data=[(.40,.50,.61,.12)]
  elif pair==2:
   lobe_data=[(.29,.50,.43,.12),(.58,.40,.72,.13)]
  else:
   lobe_data=[(.22,.44,.33,.14),(.43,.50,.53,.13),(.64,.34,.75,.103)]
  for ti,wi,ni,xi in lobe_data:
   k=R.uniform(.95,1.05);w=wi*k
   half.extend([(ti-.085,w*.57),(ti-.044,w*.81),(ti-.012,w*.93),(ti,w),
        (ti+.016,w*.92),(ti+.032,w*.94),(ti+.048,w*.66),(ni,xi)])
  half.extend([(.79,.13),(.86,.17),(.88,.125),(.92,.11),(.94,.064),(1.,.0)])
  # correct for early side lobe teeth geometry and remove nearly coincident points later.
  if sg==1: outline.extend([(x,y*sg)for x,y in half])
  else: outline.extend([(x,y*sg)for x,y in reversed(half[:-1])])
 # smooth corners minimally, retaining acute tips; no exact copied silhouette.
 clean=[]
 for i,(t,w) in enumerate(outline):
  if i==0 or math.hypot(t-outline[i-1][0],w-outline[i-1][1])>1e-6:clean.append((t,w))
 # Preserve original target extrema; Chaikin shallow roundness along toothed/lobed edge except base/apex.
 poly=[]
 for i,a in enumerate(clean):
  b=clean[(i+1)%len(clean)]
  poly.extend([(.77*a[0]+.23*b[0],.77*a[1]+.23*b[1]),(.23*a[0]+.77*b[0],.23*a[1]+.77*b[1])])
 mn=min(t for t,w in poly);mx=max(t for t,w in poly);lo=min(w for t,w in poly);hi=max(w for t,w in poly)
 poly=[((t-mn)/(mx-mn)*L,(w-(hi+lo)/2)/(hi-lo)*W)for t,w in poly]
 # Structured shell: sample every rounded outline knot, then split each rib into
 # eight spans. Keeps long sliver triangles out of the curved lamina.
 def pos(x,y):
  t=x/L;q=y/W
  return origin+d*x+s*y+normal*(L*(.095*sin(pi*t)-.17*t*t+.14*q*q*sin(pi*t)+.017*sin(9*pi*t)*q))
 raw_knots=sorted(set(x for x,y in poly)|set(L*i/40 for i in range(41)))
 # Consolidate sub-micrometre x knots (maximum loss <= 5um) to avoid degeneracy.
 knots=[0.]
 for x in raw_knots:
  if x-knots[-1]>.000005 and L-x>.000005:knots.append(x)
 knots.append(L)
 def spans(x):
  if x<=0 or x>=L:
   y=min(poly,key=lambda a:abs(a[0]-x))[1]
   return y-.000035,y+.000035
  yy=[]
  for i,(a,b) in enumerate(poly):
   c,e=poly[(i+1)%len(poly)]
   if (a<=x<c) or (c<=x<a):yy.append(b+(e-b)*(x-a)/(c-a))
  if len(yy)<2:
   y=min(poly,key=lambda a:abs(a[0]-x))[1];return y-.000035,y+.000035
  y0,y1=min(yy),max(yy)
  if y1-y0<.00007:return .5*(y0+y1)-.000035,.5*(y0+y1)+.000035
  return y0,y1
 rows=[];K=2
 for x in knots:
  lo,hi=spans(x);rows.append([(x,lo+(hi-lo)*j/K)for j in range(K+1)])
 start=len(blades.v)
 idx=[[[blades.vert(pos(x,y)+normal*sign*.000105)for x,y in row]for row in rows]for sign in (1,-1)]
 for side in (0,1):
  for i in range(len(rows)-1):
   for j in range(K):
    f=[(i,j),(i,j+1),(i+1,j+1),(i+1,j)]
    blades.face([idx[side][a][b]for a,b in f],[rows[a][b]for a,b in f],73 if side==0 else 74)
 def edge(a,b):
  i,j=a;k,l=b
  v0=idx[0][i][j];v1=idx[0][k][l]
  w=(V(blades.v[v0])-V(blades.v[v1])).length
  blades.face([v0,v1,idx[1][k][l],idx[1][i][j]],[(0,0),(w,0),(w,.00021),(0,.00021)],73)
 for i in range(len(rows)-1):
  for j in (0,K):edge((i,j),(i+1,j))
 for i in (0,len(rows)-1):
  for j in range(K):edge((i,j),(i,j+1))
 # actual raised midrib and lateral venation only inside lamina. Side veins end in each lobe.
 def inside(x,y):
  hit=False
  for k,(u,v) in enumerate(poly):
   u1,v1=poly[(k+1)%len(poly)]
   if (v>y)!=(v1>y) and x<(u1-u)*(y-v)/(v1-v)+u:hit=not hit
  return hit
 if inside(.015*L,0):
  pp=[pos(L*(.015+.96*j/12),0)+normal*.00012 for j in range(13)]
  tapered(veins,pp,.00039,.000042,75,6)
 # connect base/central stalk to ascending lobe, terminating before outline
 for sg in (-1,1):
  for u in ([(.17,.40,.36)]if pair==1 else [(.13,.34,.37),(.34,.66,.27)] if pair==2 else [(.11,.26,.31),(.25,.48,.36),(.47,.71,.24)]):
   a,b,c=u;sgn=sg
   end=(b*L,c*W*sgn)
   # ensure vein points on actual blade; truncate before crossing.
   pp=[]
   for i in range(9):
    f=i/8;x=(a+(b-a)*f)*L;y=end[1]*f
    if not inside(x,y):break
    pp.append(pos(x,y)+normal*.00013)
   if len(pp)>=3:tapered(veins,pp,.00015,.000027,75,5)
 man['leaves'].append({'id':tag,'origin':list(origin),'direction':list(d),'side':list(s),'normal':list(normal),'length_m':L,'width_m':W,'petiole_m':pet,'lobes':lobes,'blade_vertex_start':start,'blade_vertex_count':len(rows)*(K+1)*2})
def fruit(center,d,diam,length,tag):
 # Pome with slightly irregular axial profile and distal flattened depression; a single coherent outer fruit.
 d=d.normalized();a,b=axes(d);N=16;K=12;rad=diam/2;ll=length/2
 top=haws.vert(center+d*ll*.91);bottom=haws.vert(center-d*ll)
 rings=[]
 for k in range(1,K):
  t=pi*k/K;row=[]
  for j in range(N):
   th=j*2*pi/N;rr=rad*sin(t)*(1+.024*cos(5*th+.2)*sin(t))
   row.append(haws.vert(center+d*(ll*cos(t))+(a*cos(th)+b*sin(th))*rr))
  rings.append(row)
 U=2*pi*rad;L=pi*ll
 for j in range(N):
  k=(j+1)%N;u0=U*j/N;u1=U*(j+1)/N
  haws.face([top,rings[0][j],rings[0][k]],[((u0+u1)/2,0),(u0,L/K),(u1,L/K)],76)
  for i in range(len(rings)-1):haws.face([rings[i][j],rings[i+1][j],rings[i+1][k],rings[i][k]],[(u0,L*(i+1)/K),(u0,L*(i+2)/K),(u1,L*(i+2)/K),(u1,L*(i+1)/K)],76)
  haws.face([bottom,rings[-1][k],rings[-1][j]],[((u0+u1)/2,L),(u1,L*(K-1)/K),(u0,L*(K-1)/K)],76)
 # persistent five triangular sepals, turned back over distal fruit shoulder
 crown=center+d*ll*.98
 for j in range(5):
  t=2*pi*j/5+R.uniform(-.10,.10);u=a*cos(t)+b*sin(t);s=d.cross(u).normalized();n=s.cross(u).normalized()
  le=R.uniform(.0019,.0027);wi=R.uniform(.0010,.0015)
  shell(calyx,lambda t,q:crown+u*le*t+d*le*(.12*sin(pi*t)-.13*t*t)+s*q*wi*.5*(.035+.965*sin(pi*(.12+.88*t))),n,le,wi,.00013,77,7,4)
 # pedicel ends at underside (proximal), separate cuticle and dry calyx.
 man['haws'].append({'id':tag,'center':list(center),'axis':list(d),'diameter_m':diam,'length_m':length,'haws_vertex_start':top,'haws_vertex_count':2+N*(K-1)})
def fruit_cluster(p,d,id):
 # actual branched fruiting corymb short shoot, not inflorescence of berries along stalk.
 d=d.normalized();s=d.cross(Z).normalized();n=s.cross(d).normalized()
 q=p+d*R.uniform(.025,.04)
 limb(twig,[p,p.lerp(q,.55)+Z*.003,q],.0015,.0009,72,id,'fruiting short shoot')
 number=R.randint(6,9); cluster=[]
 for j in range(number):
  ang=j*2*pi/number+R.uniform(-.16,.16);dia=R.uniform(.0078,.0108);lng=R.uniform(.008,.011)
  for attempt in range(50):
   t=ang+(.17*sin(attempt*2.4) if attempt else 0.);outer=(s*cos(t)+n*sin(t))
   v=(d*.55+outer*.80-Z*.25).normalized()
   attach=q+d*.0018*sin(j);mid=attach+v*R.uniform(.010,.0185)
   plen=R.uniform(.0055,.017);end=mid+(v*.8-Z*.24).normalized()*plen
   fd=(end-mid).normalized();fc=end+fd*lng/2
   # conservative enclosing-sphere spacing between haw bodies from current and prior corymbs.
   radius=max(dia*1.025,lng)/2
   if all((fc-V(prev['center'])).length>radius+max(prev['diameter_m']*1.025,prev['length_m'])/2+.00035 for prev in man['haws']):break
  else:raise RuntimeError(f'Could not space {id} fruit {j}')
  tapered(veins,bez(q,attach.lerp(mid,.28)+Z*.001,attach.lerp(mid,.67)+Z*.001,mid,5),.00055,.00034,72,7)
  tapered(veins,bez(mid,mid.lerp(end,.3)+Z*.0012,mid.lerp(end,.67)+Z*.0008,end,5),.00034,.00020,72,6)
  fruit(fc,fd,dia,lng,f'{id}-{j}')
  man['haws'][-1]['pedicel_chord_m']=plen
  cluster.append(f'{id}-{j}')
  if man['macro_world_m'] is None:man['macro_world_m']=list(fc)
 man['corymbs'].append({'id':id,'fruits':cluster,'base':list(q)})
# Mature curved grey limb with rising lateral branches and younger red-brown extension.
main=bez(V((-.22,.025,.01)),V((-.10,-.02,.23)),V((.13,.035,.42)),V((.09,.02,.65)),30)
limb(bark,main,.014,.0049,71,'main','older woody branch')
stem_specs=[(5,-.98,.16,.11,.24),(8,.72,-.82,.12,.23),(11,.88,.45,.18,.26),(14,-.83,-.73,.29,.24),(17,-.7,.61,.39,.22),(20,.68,-.65,.30,.24),(23,.58,.90,.38,.20),(27,-.8,-.16,.48,.22)]
for k,(idx,x,y,z,L) in enumerate(stem_specs):
 p=main[idx];out=V((x,y,z)).normalized();end=p+out*L+Z*.040
 branch=bez(p,p+out*L*.22+Z*.04,end-out*L*.30+Z*.020,end,18)
 limb(bark,branch[:12],.0050-(k*.00030),.0022,71,f'lateral{k}a','older lateral')
 limb(twig,branch[11:],.0022,.00085,72,f'lateral{k}b','young extension')
 for j,i in enumerate([5,8,11,14,17]):
  p=branch[i];angle=k*1.17+j*2.399;side=(out.cross(Z)).normalized();dr=(out*.4+side*cos(angle)*.8+Z*(.30+.46*sin(angle))).normalized()
  # thorn only at axillary node, straight woody side shoot.
  if (j+k)%3==0:spine(p+dr*.0009,(dr*.72-out*.25).normalized(),f'thorn{k}-{j}')
  # solitary larger leaves from vigorous extension, fascicle on short shoots.
  short=j in (1,3,4); shoot=p+dr*R.uniform(.017,.037)
  if short:
   limb(twig,[p,p.lerp(shoot,.55)+Z*.004,shoot],.0014,.00074,72,f'shoot{k}-{j}','leaf fascicle short shoot')
   for m in range(4 if j==4 else 3):
    theta=2*pi*m/(4 if j==4 else 3)+R.uniform(-.30,.30)
    sec=dr.cross(Z).normalized()
    di=(dr*.45+sec*cos(theta)*.76+Z*(.21+.46*sin(theta))).normalized()
    length=R.uniform(.029,.048);width=R.uniform(.027,.043)
    leaf(shoot+dr*.001*m,di,length,width,R.choice([3,5,5,7]),f'leaf{k}-{j}-{m}')
   if (k+j)%2==0 and j in (1,3):
    cd=(dr*.7+V((.12,-.35,.13))).normalized();fruit_cluster(shoot,cd,f'corymb{k}-{j}')
  else:
   leaf(p,dr,R.uniform(.038,.061),R.uniform(.031,.052),R.choice([5,5,7]),f'leaf{k}-{j}')
# terminal twig with visible young leaves, botanical feature no root.
tip=main[-1];q=tip+V((.035,-.012,.110));limb(twig,bez(tip,tip+Z*.035,q-Z*.035,q,12),.0048,.0014,72,'leader','young apical extension')
for n in range(5):
 t=(n+1)/6;point=tip.lerp(q,t);ang=n*2.399+0.5
 leaf(point,V((cos(ang),sin(ang),.42)).normalized(),R.uniform(.039,.055),R.uniform(.035,.046),R.choice([5,7]),f'leader-{n}')
# Create distinct editable organ sets. Geometry is joined by overlapping organ surfaces, not fused topology.
for mesh,name,meta in [(bark,'01 Older grey woody branch',{'group':'older woody branches'}),(twig,'02 Young shoot extensions',{'group':'young woody shoots'}),(blades,'03 Simple deeply lobed two-sided leaves',{'group':'closed leaf laminas'}),(veins,'04 Petioles veins and fruit pedicels',{'group':'petiole/vein/pedicel'}),(spines,'05 Axillary woody thorns',{'group':'thorns'}),(haws,'06 Red pome fruit surfaces',{'group':'haws'}),(calyx,'07 Persistent deflexed sepals',{'group':'calyx'})]:
 mesh.finish(name,meta)
json.dump(man,open(D/'organ-manifest.json','w'),indent=2)
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(D/'ELBIO-T009-V01.blend'),compress=True)

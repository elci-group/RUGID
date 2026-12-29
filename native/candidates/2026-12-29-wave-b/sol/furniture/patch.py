from pathlib import Path
import difflib,sys,re,hashlib,os
P=Path(__file__).parent
base=Path(os.environ.get('FURNITURE_BASE_RENDER','/tmp/p0-mesh-light-final/work/render.hpp'))
scene=Path(os.environ.get('FURNITURE_BASE_SCENE','/tmp/p0-baseline-recovery-1228/source/scene.hpp'))
assert hashlib.sha256(base.read_bytes()).hexdigest()=='87103797ddbd063549cbb092cd750633334c5266749f83653c787cdb33a1a81d'
assert hashlib.sha256(scene.read_bytes()).hexdigest()=='00e12eefd653af97ea91e4f89cb56fecb1c0999ff5cfb24f3718cd9af7c05cc7'
s=base.read_text(); orig=s
def repl(a,b):
 global s
 assert s.count(a)==1,(a[:80],s.count(a))
 s=s.replace(a,b)
repl('#include "texmat.hpp"','#include "texmat.hpp"\n#include "furniture-material.hpp"')
repl('struct Tri{Point a,b,c;int tex;float lod;TexMatTerms material{};V normal{};};','struct Tri{Point a,b,c;int tex;float lod;TexMatTerms material{};V normal{};teef_furniture::Role legacyFurniture{};};')
repl(' const texmat::Bank& texmatBank=texmat::Bank::shared();',''' const texmat::Bank& texmatBank=texmat::Bank::shared();
 // Opt-in, never globally enable old IDs. Role scopes are used only by Frame::props
 // primitive calls. Existing textures, alpha, geometry and depth remain unchanged.
 bool useFurnitureTexmat=false;
 teef_furniture::Role furnitureSubmit=teef_furniture::Role::None;
 unsigned furnitureProp=0;
 struct FurnitureScope{
   Frame& f;teef_furniture::Role before;unsigned priorProp;
   FurnitureScope(Frame& x,unsigned p,teef_furniture::Role r):f(x),before(x.furnitureSubmit),priorProp(x.furnitureProp){
     f.furnitureSubmit=teef_furniture::valid(r,p)?r:teef_furniture::Role::None;f.furnitureProp=p;
   }
   ~FurnitureScope(){f.furnitureSubmit=before;f.furnitureProp=priorProp;}
   FurnitureScope(const FurnitureScope&)=delete;
 };''')
repl('void bin(Point a,Point b,Point c,int tex,float lod,TexMatTerms material,V normal){','void bin(Point a,Point b,Point c,int tex,float lod,TexMatTerms material,V normal,teef_furniture::Role legacyFurniture={}){')
repl('tris.push_back({a,b,c,tex,lod,material,normal});','tris.push_back({a,b,c,tex,lod,material,normal,legacyFurniture});')
a='   const auto material=(tex>=50&&tex<66)||(tex>=DIESEL_FIRST&&tex<=DIESEL_LAST)||tex==NARROW_CLAY||(tex>=HIGHBURY_FIRST&&tex<=HIGHBURY_LAST)||(tex>=HACKNEY_FIRST&&tex<=HACKNEY_LAST)?texmatTerms(a,b,c,tex):TexMatTerms{};'
repl(a,'''   auto role=teef_furniture::Role::None;
   const auto page=teef_furniture::page(furnitureSubmit);
   if(useFurnitureTexmat&&texmatActive()&&teef_furniture::valid(furnitureSubmit,furnitureProp)&&texmatBank.tile(page)&&
      (tex==SOLID||(tex>=extraFirst&&tex<extraFirst+extraCount)||(tex==4&&furnitureSubmit==teef_furniture::Role::RampDeck))&&
      fabsf((b.u-a.u)*(c.v-a.v)-(b.v-a.v)*(c.u-a.u))>=.000001f)
      role=furnitureSubmit;
   const auto material=role!=teef_furniture::Role::None?texmatTerms(a,b,c,int(page)):
      ((tex>=50&&tex<66)||(tex>=DIESEL_FIRST&&tex<=DIESEL_LAST)||tex==NARROW_CLAY||(tex>=HIGHBURY_FIRST&&tex<=HIGHBURY_LAST)||(tex>=HACKNEY_FIRST&&tex<=HACKNEY_LAST)?texmatTerms(a,b,c,tex):TexMatTerms{});''')
repl('bin(project(a),project(b),project(c),tex,lod,material,normal);','bin(project(a),project(b),project(c),tex,lod,material,normal,role);')
repl('bin(clip[0],clip[k-1],clip[k],tex,lod,material,normal);','bin(clip[0],clip[k-1],clip[k],tex,lod,material,normal,role);')
repl(' void ball(V p,float r,V col){',''' // All wrappers submit identical original primitive arguments and albedo.
 void furniturePole(unsigned kind,teef_furniture::Role role,V a,V b,float r,V c,int tex=SOLID){FurnitureScope scope(*this,kind,role);pole(a,b,r,c,tex);}
 void furnitureBox(unsigned kind,teef_furniture::Role role,V p,V x,V y,V z,V c,int tex=SOLID){FurnitureScope scope(*this,kind,role);box(p,x,y,z,c,tex);}
 void furnitureFace(unsigned kind,teef_furniture::Role role,V a,V b,V c,V d,V col,int tex=SOLID,float u=1,float v=1,float lod=.2f){FurnitureScope scope(*this,kind,role);face(a,b,c,d,col,tex,u,v,lod);}
 void ball(V p,float r,V col){''')
# Apply cooked material after original legacy albedo, for explicitly attributed roles only.
# Sample mip from exact 64-page projected footprint; existing helper shifts authored 512->64.
needle='       float fog=clamp((depthM-4)*fogRamp,0,.99f);\n       if(!brixtonEmission.empty())brixtonEmission[i]=0;image[i]=scenePixel(pack(lerp(brixtonShade(rgb0,world,t.normal,lo/lines),haze,fog)));depth[i]=z;'
repl(needle,'''       if(useFurnitureTexmat&&texmatActive()&&t.legacyFurniture!=teef_furniture::Role::None){
         const float u=(l.u+du*f)*depthM,v=(l.v+dv*f)*depthM;
         const float footprint=t.lod*depthM*(1280.f/width);
         unsigned bits;memcpy(&bits,&footprint,4);
         const int lod=min(6,max(0,int(bits>>23)-127));
         // Existing finishTexmat consumes exact normal X/Y, roughness and AO
         // and modulates existing albedo/light (no added duplicate light).
         rgb0=finishTexmat(rgb0,t.material,int(teef_furniture::page(t.legacyFurniture)),u,v,lod,lo/lines);
       }
''' + needle)
(P/'render.hpp').write_text(s)
oldscene=scene.read_text(); ss=oldscene
# Replace each call in its EXACT original context, not globally old material ID.
pairs=[
('pole(p,hi,.071,{23,30,37},authored(16));','furniturePole(1,teef_furniture::Role::LampMast,p,hi,.071,{23,30,37},authored(16));'),
('pole(hi,q,.08,{93,99,106},authored(21));','furniturePole(1,teef_furniture::Role::LampArm,hi,q,.08,{93,99,106},authored(21));'),
('pole(p,p+Y*1.25f,.147,{31,35,43});','furniturePole(1,teef_furniture::Role::LampBase,p,p+Y*1.25f,.147,{31,35,43});'),
('pole(hi,q,.126,{41,49,62});','furniturePole(1,teef_furniture::Role::LampHousing,hi,q,.126,{41,49,62});'),
('pole(hi-Y*.11f,q-Y*.11f,.055,{255,244,208},authored(33));','furniturePole(1,teef_furniture::Role::LampDiffuser,hi-Y*.11f,q-Y*.11f,.055,{255,244,208},authored(33));'),
('box(p+Y*.54,f*.93,Y*.07,r*.32,{133,89,57},authored(17));','furnitureBox(2,teef_furniture::Role::BenchWood,p+Y*.54,f*.93,Y*.07,r*.32,{133,89,57},authored(17));'),
('box(p+Y*.28f+f*(.69*k),f*.05,Y*.3,r*.20,{48,57,68});','furnitureBox(2,teef_furniture::Role::BenchLeg,p+Y*.28f+f*(.69*k),f*.05,Y*.3,r*.20,{48,57,68});'),
('box(p+Y*.81+r*.282f,f*.94,Y*.175,r*.044,{121,75,50},authored(17));','furnitureBox(2,teef_furniture::Role::BenchWood,p+Y*.81+r*.282f,f*.94,Y*.175,r*.044,{121,75,50},authored(17));'),
('pole(p,hi,o.k==3?.111f:.148f,o.k==3?V{42,51,62}:V{232,76,20},authored(o.k==3?16:30));','furniturePole(o.k,o.k==3?teef_furniture::Role::PostBody:teef_furniture::Role::ConeBody,p,hi,o.k==3?.111f:.148f,o.k==3?V{42,51,62}:V{232,76,20},authored(o.k==3?16:30));'),
('pole(hi-Y*.24f,hi-Y*.11f,.128,{230,193,130});','furniturePole(o.k,o.k==3?teef_furniture::Role::PostBand:teef_furniture::Role::ConeBand,hi-Y*.24f,hi-Y*.11f,.128,{230,193,130});'),
('pole(a+Y*(k*.37f),b+Y*(k*.37f),.047,{86,111,134},authored(37));','furniturePole(4,teef_furniture::Role::RailTube,a+Y*(k*.37f),b+Y*(k*.37f),.047,{86,111,134},authored(37));'),
('pole(a,a+Y*1.16f,.061,{48,58,67});','furniturePole(4,teef_furniture::Role::RailUpright,a,a+Y*1.16f,.061,{48,58,67});'),
('face(x,y,yy,xx,useExtra?V{121,111,101}:V{.65f,.6f,.55f},authored(28,4),1,.17f);','furnitureFace(5,teef_furniture::Role::RampDeck,x,y,yy,xx,useExtra?V{121,111,101}:V{.65f,.6f,.55f},authored(28,4),1,.17f);'),
('pole(x,xx,.076,{251,136,44});pole(y,yy,.076,{251,136,44});','furniturePole(5,teef_furniture::Role::RampEdge,x,xx,.076,{251,136,44});furniturePole(5,teef_furniture::Role::RampEdge,y,yy,.076,{251,136,44});'),
('pole(pt(a,sign*1.34f)+Y*.037f,pt(b,0)+Y*.037f,.084,{238,204,140});','furniturePole(5,teef_furniture::Role::RampBrace,pt(a,sign*1.34f)+Y*.037f,pt(b,0)+Y*.037f,.084,{238,204,140});'),
('face(a,b,w.ground(b),w.ground(a),{70,74,75},authored(18));','furnitureFace(5,teef_furniture::Role::RampEnd,a,b,w.ground(b),w.ground(a),{70,74,75},authored(18));')]
for a,b in pairs:
 assert ss.count(a)==1,(a,ss.count(a));ss=ss.replace(a,b)
# Standalone proof compiles exact function body extracted from baseline source.
def extract(q):
 a=q.index('void Frame::props(){');b=q.index('void Frame::garages(){',a);return q[a:b]
(P/'props-original.hpp').write_text(extract(oldscene));(P/'props-candidate.hpp').write_text(extract(ss))
def diff(a,b,name):return ''.join(difflib.unified_diff(a.splitlines(True),b.splitlines(True),fromfile='a/'+name,tofile='b/'+name))
(P/'native-props.patch').write_text(diff(orig,s,'render.hpp')+diff(oldscene,ss,'scene.hpp'))
print('renderer_source_sha',hashlib.sha256(base.read_bytes()).hexdigest(),'scene_source_sha',hashlib.sha256(scene.read_bytes()).hexdigest(),'scope_patched_calls',len(pairs))

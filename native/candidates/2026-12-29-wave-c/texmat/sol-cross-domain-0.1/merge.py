from pathlib import Path
import hashlib,subprocess,difflib,re,shutil,json
P=Path(__file__).resolve().parent
base=P/'base';src=P/'src';out=P/'merged';out.mkdir(exist_ok=True)
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
assert sha(base/'render.hpp')=='87103797ddbd063549cbb092cd750633334c5266749f83653c787cdb33a1a81d'
assert sha(base/'human-render.hpp')=='2e6cf3816bd1496626ca272c36f27738c549a7f5c5e3a0fd2344d54f95649742'
assert sha(base/'scene.hpp')=='00e12eefd653af97ea91e4f89cb56fecb1c0999ff5cfb24f3718cd9af7c05cc7'
assert sha(P/'wall-base-render.hpp')=='fcf4d74a7674ad0be13a14507c3b007e5686d0279190f31dbb1b2fdec42e7edc'
assert sha(src/'furniture/render.hpp')=='2a69bca8971f4991a973a6a7e411cb0117ba67ec2f31da292abfb287b2622f32'
assert sha(src/'wall/render.hpp')=='4ac3a0237e27d590f2c4d16806e7ccef8e8eef3b8ef4e832e0c9050183e68844'
subprocess.run(['python',str(src/'human/patch.py'),str(base),str(P/'human-only')],check=True)
# Verify both human patches exactly against isolated reconstruction.
for n in ['render.hpp','human-render.hpp']:
 patch=(src/'human'/f'{n}.patch').read_text()
 expected=''.join(difflib.unified_diff((base/n).read_text().splitlines(True),(P/'human-only'/n).read_text().splitlines(True),fromfile='a/'+n,tofile='b/'+n))
 assert patch==expected,(n,'human separate diff mismatch')
# Three way merge same-base furniture/human. Resolve exactly one known tri selector conflict.
r=subprocess.run(['git','merge-file','-p',str(src/'furniture/render.hpp'),str(base/'render.hpp'),str(P/'human-only/render.hpp')],capture_output=True,text=True)
assert r.returncode==1 and r.stdout.count('<<<<<<< ')==1 and r.stdout.count('>>>>>>> ')==1
match=re.search(r'^<<<<<<< [^\n]*\n(.*?)^=======\n(.*?)^>>>>>>> [^\n]*\n',r.stdout,re.M|re.S);assert match
furniture,human=match.group(1),match.group(2)
assert furniture.startswith('   auto role=teef_furniture::Role::None;') and 'humanTexmatActive()&&teef_human::surface(tex)' in human
sel='      ((tex>=50&&tex<66)'
assert furniture.count(sel)==1
conf=furniture.replace(sel,'      ((humanTexmatActive()&&teef_human::surface(tex))||(tex>=50&&tex<66)')
s=r.stdout[:match.start()]+conf+r.stdout[match.end():]
assert '<<<<<<<' not in s
def sub(a,b):
 global s
 assert s.count(a)==1,(a[:110],s.count(a))
 s=s.replace(a,b)
# Port only wall-specific additions, verified direct wall source semantics.
wall=(src/'wall/render.hpp').read_text()
def block(text,start,end):
 i=text.index(start);j=text.index(end,i);return text[i:j]
sub('teef_furniture::Role legacyFurniture{};};','teef_furniture::Role legacyFurniture{};int wallMaterial=-1;};')
# Existing wall counters at exact original active() location.
wall_block=block(wall,' // SOL candidate: original legacy',' TexMatTerms texmatTerms(')
sub(' TexMatTerms texmatTerms(',wall_block+' TexMatTerms texmatTerms(')
wall_probe=block(wall,'#ifdef SOL_WALL_PROBE\n std::vector<uint8_t> wallProbeMask;','#endif\n')+'#endif\n'
sub(' struct DistrictProbeTag{};',wall_probe+' struct DistrictProbeTag{};')
sub(' Frame(Park&world,bool allowExtraArt=true):w(world){',' Frame(Park&world,bool allowExtraArt=true):w(world){\n    const char* wallFlag=std::getenv("TEEF_WALL_TEXMAT");\n    wallTexmatEnabled=wallFlag&&std::strcmp(wallFlag,"1")==0;')
sub('teef_furniture::Role legacyFurniture={}){','teef_furniture::Role legacyFurniture={},int wallMaterial=-1){')
sub('tris.push_back({a,b,c,tex,lod,material,normal,legacyFurniture});','tris.push_back({a,b,c,tex,lod,material,normal,legacyFurniture,wallMaterial});')
sub(' void tri(Point a,Point b,Point c,int tex=SOLID,float lod=0){',' void tri(Point a,Point b,Point c,int tex=SOLID,float lod=0,int wallMaterial=-1){\n   if(wallMaterial!=tex||!wallTexmatEligible(wallMaterial))wallMaterial=-1;')
sub('      ((humanTexmatActive()&&teef_human::surface(tex))','      (wallMaterial>=0||(humanTexmatActive()&&teef_human::surface(tex))')
sub('bin(project(a),project(b),project(c),tex,lod,material,normal,role);','bin(project(a),project(b),project(c),tex,lod,material,normal,role,wallMaterial);')
sub('bin(clip[0],clip[k-1],clip[k],tex,lod,material,normal,role);','bin(clip[0],clip[k-1],clip[k],tex,lod,material,normal,role,wallMaterial);')
wall_face=block(wall,' // Identical quad triangulation,',' void box(')
sub(' void box(',wall_face+' void box(')
wall_diffuse=block(wall,'           if(t.tex>=8&&t.tex<=10){','           else if(t.tex>=extraFirst)')
sub('           if(t.tex>=8&&t.tex<=10)rgb0=mul(rgb0,pix(al))+pix(al)*(alpha*.94f);\n',wall_diffuse)
sub('   blenderSurveyMeshes=0;','   blenderSurveyMeshes=0;wallTexmatShaded.fill(0);\n   for(auto& band:humanSamples)band.fill(0);for(auto& band:humanLayerReads)band.fill(0);')
# Explicitly reject cross-tag attribution even if an impossible upstream call sends two.
sub('      role=furnitureSubmit;','      role=furnitureSubmit;\n   if(role!=teef_furniture::Role::None)wallMaterial=-1;')
(out/'render.hpp').write_text(s)
shutil.copy2(P/'human-only/human-render.hpp',out/'human-render.hpp')
shutil.copy2(src/'human/human-texmat.hpp',out/'human-texmat.hpp')
shutil.copy2(src/'furniture/furniture-material.hpp',out/'furniture-material.hpp')
# GCC UBSan instrumented constexpr pointer-to-array conditional cannot pass
# the original static_assert; equivalent integer-index implementation keeps
# invalid enum/page handling and all 17 exact bindings unchanged.
fp=out/'furniture-material.hpp';f=fp.read_text()
a='inline constexpr bool valid(Role r,unsigned prop){auto b=find(r);return b&&b->prop==prop;}'
b='inline constexpr bool valid(Role r,unsigned prop){auto u=unsigned(r);return u>0&&u<=binding.size()&&binding[u-1].prop==prop;}'
c='inline constexpr unsigned page(Role r){auto b=find(r);return b?b->page:255;}'
d='inline constexpr unsigned page(Role r){auto u=unsigned(r);return u>0&&u<=binding.size()?binding[u-1].page:255;}'
assert f.count(a)==1 and f.count(c)==1
fp.write_text(f.replace(a,b).replace(c,d))

# Exact recovered scene, original wall and furniture changes are disjoint.
scene=(base/'scene.hpp').read_text()
def extract(t,name,nextname):
 i=t.index('void Frame::'+name+'(){');j=t.index('void Frame::'+nextname+'(){',i);return t[i:j]
orig=extract(scene,'buildings','props');assert orig==(src/'wall/buildings-original.inc').read_text()
assert scene.count(orig)==1;scene=scene.replace(orig,(src/'wall/buildings-exact.inc').read_text())
orig=extract(scene,'props','garages');assert orig==(src/'furniture/props-original.hpp').read_text()
assert scene.count(orig)==1;scene=scene.replace(orig,(src/'furniture/props-candidate.hpp').read_text())
(out/'scene.hpp').write_text(scene)
# Exact excerpts for isolated compilation using actual full scene source (other funcs not linked).
(out/'buildings-exact.inc').write_text(extract(scene,'buildings','props'))
(out/'props-candidate.hpp').write_text(extract(scene,'props','garages'))
(out/'buildings-original.inc').write_text(extract((base/'scene.hpp').read_text(),'buildings','props'))
(out/'props-original.hpp').write_text(extract((base/'scene.hpp').read_text(),'props','garages'))
# Source proof: emit patch against actual common P0 frame and exact corrected scene.
o=''
for name in ('render.hpp','human-render.hpp','scene.hpp'):
 o+=''.join(difflib.unified_diff((base/name).read_text().splitlines(True),(out/name).read_text().splitlines(True),fromfile='a/'+name,tofile='b/'+name))
(P/'merged-render.patch').write_text(o)
receipt={'common_frame':sha(base/'render.hpp'),'common_human':sha(base/'human-render.hpp'),'corrected_scene':sha(base/'scene.hpp'),'wall_original':sha(P/'wall-base-render.hpp'),'isolated_furniture':sha(src/'furniture/render.hpp'),'isolated_wall':sha(src/'wall/render.hpp'),'isolated_human_frame':sha(P/'human-only/render.hpp'),'isolated_human_draw':sha(P/'human-only/human-render.hpp'),'candidate':{p.name:sha(p) for p in sorted(out.glob('*.hpp'))},'merge_conflict':'single exact overlapping selector, resolved to scoped furniture material priority and OR existing human/wall/district routing; all original source geometry preserved; wall semantic port individually anchored to exact P0 renderer'}
(P/'merge-receipt.json').write_text(json.dumps(receipt,indent=2))
print(json.dumps(receipt,indent=2))

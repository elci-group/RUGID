from pathlib import Path
import json,hashlib,re
P=Path(__file__).resolve().parent; S=Path('/tmp/hackney-lighting-preview-browser-tested/dist')
src=(S/'game.js').read_text().splitlines()
# Pinned TEEF browser engine: retain exact optics/material loaders, packed drawing, shadows, road projection and frame submission.
blocks=[(4,48),(50,51),(58,60),(62,68),(73,81),(101,101)]
parts=[];pins=[]
for a,b in blocks:
 t='\n'.join(src[a-1:b]);parts.append(t);pins.append({'source_lines':[a,b],'sha256':hashlib.sha256(t.encode()).hexdigest()})
text='\n'.join(parts)
# Optional scene camera has the same look, perspective and render stack; tighten directional frustum for a 12m enclosure.
text=text.replace("camPos=eye;let vp=mul(perspective(70*Math.PI/180,W/H,.12,2400)","if(opt.camera){eye=opt.camera.eye;f=norm(sub(opt.camera.target,eye));r=norm(cross(f,[0,1,0]));u=cross(r,f)}camPos=eye;let vp=mul(perspective((opt.fov||70)*Math.PI/180,W/H,.12,2400)")
text=text.replace("Math.tan(35*Math.PI/180)","Math.tan((opt.fov||70)*.5*Math.PI/180)").replace('ortho(-95,95,-95,95,1,400)','ortho(-12,12,-12,12,1,400)')
(P/'src/pinned-runtime.js').write_text(text)
m=json.loads((S/'assets/meta.json').read_text())
manifest={'renderer_source':'TEEF Hackney lighting browser build/game.js','original_renderer_sha256':hashlib.sha256((S/'game.js').read_bytes()).hexdigest(),'sections':pins,'patches':['optional supplied scene camera and matching sky FOV','12 m box sunlight receiver frustum instead of 95 m city frustum'],'human':next(x for x in m['actors'] if x['name']=='Human-02'),'native_texmat':m['texmat'],'source_assets':{}}
for f in (P/'dist/assets').glob('*'):
 if f.is_file() and f.name not in ['provenance.json','credits.txt']: manifest['source_assets'][f.name]=hashlib.sha256(f.read_bytes()).hexdigest()
if (P/'dist/assets/Human-09-LOD0.json').exists():manifest['human']=json.loads((P/'dist/assets/Human-09-LOD0.json').read_text())
(P/'dist/assets/provenance.json').write_text(json.dumps(manifest,indent=2))
(P/'dist/assets/credits.txt').write_text('TEEF Hackney source browser renderer (RUGID), actual original packed actor, TexMat, albedo and astronomy assets under private game authoring access. H09: approved prior MakeHuman-derived THUMV003; real LOD0 geometry, skinning indices, segment endpoints and source face-sampled colors. Gait qualification in the game About panel. TexMat: 78 native cooked maps, native albedo pages; roles 12–14 reserved. Astral: existing TEEF DE441-derived quarter-hour table, 28 Dec 2026, Hackney. The enclosed course, guardians, relic meshes and observer game are new authored content. No real-address lighting bake is applied inside this fictional chamber.')

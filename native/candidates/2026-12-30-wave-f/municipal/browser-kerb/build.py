from pathlib import Path
import os,gzip,json,hashlib,struct,subprocess,zipfile,collections
D=Path(__file__).resolve().parent; orig=Path('/tmp/hackney-luminar-p0-stage/dist'); dest=D/'dist';dest.mkdir(exist_ok=True); assets=dest/'assets';assets.mkdir(exist_ok=True)
h=lambda b:hashlib.sha256(b).hexdigest()
Z=Path('/tmp/sol-merge-1515/asset-input/TEEF-Pilot27-Exact-Neutral-Rest-Recovery-Kit.zip')
assert hashlib.file_digest(Z.open('rb'),'sha256').hexdigest()=='ddcaddd864ed16dca117284d2b0be58d9519962eac080f1605c368f22fd9022b'
with zipfile.ZipFile(Z) as z:
 b=z.read('src/route-surfaces.hpp');assert b==Path('/tmp/sol-merge-1515/base/route-surfaces.hpp').read_bytes()
 tmp=D/'fds';tmp.mkdir(exist_ok=True);fds=[]
 for n in ['surfaces.txt','kerbs.txt','lowered.txt','route-terrain.tld','railings.txt']:
  fd=os.memfd_create(n);fds.append(fd);os.write(fd,z.read('scene/assets/'+n));s=tmp/n;s.unlink(missing_ok=True);s.symlink_to('/proc/self/fd/'+str(fd))
 raw=subprocess.check_output([D/'emit',tmp],pass_fds=tuple(fds));assert raw==subprocess.check_output([D/'emit',tmp],pass_fds=tuple(fds))
 for s in tmp.iterdir():s.unlink()
 tmp.rmdir()
bounds=json.loads((orig/'assets/meta.json').read_text())['boundary']
def inside(x,z):
 o=False
 for (a,b),(c,d) in zip(bounds,bounds[1:]+bounds[:1]):
  if (b>z)!=(d>z) and x<(c-a)*(z-b)/(d-b)+a:o=not o
 return o
groups=collections.defaultdict(list); duplicates=collections.Counter();boundary=0;identities=[]
for i,ax,ay,az,bx,by,bz,cy,dy,u,v in struct.iter_unpack('<I10f',raw):
 x,z=(ax+bx)/2,(az+bz)/2
 if not inside(x,z):continue
 boundary+=inside(ax,az)!=inside(bx,bz)
 pts=[(ax,ay,az,0,0),(bx,by,bz,u,0),(bx,dy,bz,u,v),(ax,cy,az,0,v)]
 duplicates[tuple(sorted([pts[0][:3],pts[1][:3]]))]+=1
 groups[int(x//160),int(z//160)].append((i,pts))
geo=bytearray();uv=bytearray();chunks=[]
for (i,j),records in sorted(groups.items()):
 start=len(geo)//16
 for seg,pts in records:
  identities.append(seg)
  for k in (0,1,2,0,2,3):
   x,y,z,u,v=pts[k];geo.extend(struct.pack('<3f4B',x,y,z,238,238,238,26));uv.extend(struct.pack('<2f',u,v))
 chunks.append({'x':i*160+80,'z':j*160+80,'start':start,'n':len(records)*6})
for n,b in [('pilot27-kerb.bin.gz',geo),('pilot27-kerb-uv.bin.gz',uv)]: (assets/n).write_bytes(gzip.compress(b,mtime=0))
(assets/'pilot27-kerb-chunks.json').write_text(json.dumps(chunks,separators=(',',':')))
(D/'source-order.u32.gz').write_bytes(gzip.compress(struct.pack('<%dI'%len(identities),*identities),mtime=0))
s=(orig/'game.js').read_text()
def edit(a,b,n=1):
 global s
 assert s.count(a)==n,a;s=s.replace(a,b)
edit('const vertex=', 'let pilotKerb=null;const vertex=')
edit('layout(location=0)in vec3 pos;layout(location=1)in vec4 col;', 'layout(location=3)in vec2 kerbUV;out vec2 sourceUV;layout(location=0)in vec3 pos;layout(location=1)in vec4 col;')
edit('base=col.rgb;role=', 'sourceUV=kerbUV;base=col.rgb;role=')
edit('precision highp float;in vec3 p;','precision highp float;in vec2 sourceUV;uniform float pilotKerbUV;in vec3 p;')
edit('vec4 tex=texture(matTex','if(pilotKerbUV>.5)uv=sourceUV;vec4 tex=texture(matTex')
edit('world=chunkMesh(wb)','''world=chunkMesh(wb);{let b=await unpack('assets/pilot27-kerb.bin.gz'),uv=await unpack('assets/pilot27-kerb-uv.bin.gz');pilotKerb=mesh(b);if(uv.byteLength!==pilotKerb.n*8)throw Error('Pilot27 UV mismatch');pilotKerb.chunks=await json('assets/pilot27-kerb-chunks.json');gl.bindVertexArray(pilotKerb.vao);const kb=gl.createBuffer();gl.bindBuffer(gl.ARRAY_BUFFER,kb);gl.bufferData(gl.ARRAY_BUFFER,new Uint8Array(uv),gl.STATIC_DRAW);gl.enableVertexAttribArray(3);gl.vertexAttribPointer(3,2,gl.FLOAT,false,8,0);gl.bindVertexArray(null)}''')
edit('shadowPass=true;draw(world);shadowPass=false','shadowPass=true;draw(world);draw(pilotKerb);shadowPass=false')
edit('}draw(world);if(!opt.skipUI)',"}draw(world);F(activeCity,'pilotKerbUV',1);draw(pilotKerb);F(activeCity,'pilotKerbUV',0);if(!opt.skipUI)")
(dest/'game-kerb.js').write_text(s)
assert 'game.js' in (orig/'index.html').read_text()
(dest/'kerb.html').write_text((orig/'index.html').read_text().replace('game.js','game-kerb.js'))
receipt=dict(native_records=len(raw)//44,admitted=len(identities),tris=len(geo)//48,crossBoundary=boundary,repeat_edges=sum(v-1 for v in duplicates.values()),groups=len(groups),geo=h(geo),uv=h(uv),baseJS=h((orig/'game.js').read_bytes()),world=h((orig/'assets/world.bin.gz').read_bytes()),sourceRaw=h(raw),bank=json.loads((orig/'assets/texmat-receipt.json').read_text())['sourceBankSha256'])
print(json.dumps(receipt,indent=2));(D/'receipt.json').write_text(json.dumps(receipt,indent=2))

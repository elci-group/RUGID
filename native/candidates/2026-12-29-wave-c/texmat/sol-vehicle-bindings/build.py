#!/usr/bin/env python3
"""Build isolated opt-in actor-local TexMat binding from byte-pinned source."""
import argparse, difflib, gzip, hashlib, json, pathlib, struct, zlib
P = pathlib.Path(__file__).resolve().parent
WEB = pathlib.Path('/tmp/hackney-site-verify/.sites-checkout/dist')
P0 = pathlib.Path('/tmp/hackney-luminar-p0-stage/dist')
NATIVE = pathlib.Path('/tmp/sol-mustang/dep')
WEB_HASH = '8634af251b9639e7855d2d0b6531152175728182dc3ce9b803e12fea14390837'
P0_HASH = 'c63b8498bd6859f5f2f33158c8ab7d906d4f83eed3ce483a8823029f3844614f'
BANK_HASH = '48e3e3f6b64e741b0d96c65a59241489d8a4c9b271c9a3f6da3a69a6c4129c53'
NATIVE_SOURCE_HASH = 'd0d98633bbb303d1b58af729528139c415f65d8db5ed5b21b24ad18f1b104139'
PAGE = 64 * 64 * 4
ROLES = [78, *range(80,91)]
A_NAME='vehicle-texmat-sol-v3.bin.gz'
H = lambda data:hashlib.sha256(data).hexdigest()
def once(s, old,new):
    assert s.count(old)==1, (s.count(old),old)
    return s.replace(old,new,1)
def patch(src, supplement_hash):
    # Strings are modified only when requested; no-query compiles the exact old programs.
    src=once(src,'const vertex=`#version 300 es', """const vehicleTexmatRequested=new URLSearchParams(window.location?.search||'').get('vehicleTexMat')==='sol-v3';
let vehicleTexmat=null,vehicleTexmatStatus=vehicleTexmatRequested?'pending':'off',vehicleTexmatShaderReady=false;
let vertex=`#version 300 es""")
    src=once(src,'const frag=`#version 300 es','let frag=`#version 300 es')
    anchor='const legacyCity=program(vertex,frag);' if 'const legacyCity=program(vertex,frag);' in src else 'const city=program(vertex,frag),depth=program('
    src=once(src,anchor,"""const oldVehicleVertex=vertex,oldVehicleFrag=frag;
if(vehicleTexmatRequested){
 vertex=vertex.replace('out vec4 lpos;', 'out vec4 lpos;out vec3 vehicleLocal;flat out vec2 vehicleYaw;')
   .replace('base=col.rgb;', 'vehicleLocal=pos;vehicleYaw=vec2(c,s);base=col.rgb;');
 frag=frag.replace('out vec4 outColor;', 'out vec4 outColor;in vec3 vehicleLocal;flat in vec2 vehicleYaw;uniform highp sampler2DArray vehicleMatTex;uniform float vehicleMatActive;')
   .replace('float rough=.73;float ao=1.;if(layer>=0.', `float rough=.73;float ao=1.;
   int sourceRole=int(floor(r0+.5));
   if(vehicleMatActive>.5 && (sourceRole==78 || (sourceRole>=80 && sourceRole<=90))){
     float c=vehicleYaw.x,s=vehicleYaw.y;
     vec3 ln=vec3(n.x*c-n.z*s,n.y,n.x*s+n.z*c);
     vec3 lt=normalize(abs(ln.y)>.8?cross(vec3(0,0,1),ln):cross(vec3(0,1,0),ln));
     vec3 lb=cross(ln,lt);
     vec2 uv=vec2(dot(vehicleLocal,lt),dot(vehicleLocal,lb))*.75;
     float page=sourceRole==78?0.:float(sourceRole-79);
     vec4 tex=texture(vehicleMatTex,vec3(uv,page));
     vec2 xy=(tex.rg*255.-128.)/127.;
     vec3 microLocal=normalize(lt*xy.x+lb*xy.y+ln*sqrt(max(.03,1.-dot(xy,xy))));
     vec3 micro=vec3(microLocal.x*c+microLocal.z*s,microLocal.y,-microLocal.x*s+microLocal.z*c);
     n=normalize(mix(n,micro,.72));rough=tex.b;ao=.74+.26*tex.a;
   }else if(layer>=0.`);
}
function compileVehicleCity(){
 if(vehicleTexmatRequested){
  try{const p=program(vertex,frag);vehicleTexmatShaderReady=true;return p;}
  catch(e){vertex=oldVehicleVertex;frag=oldVehicleFrag;vehicleTexmatStatus='held';console.warn('Vehicle TexMat shader held:',e.message);}
 }
 return program(vertex,frag);
}
"""+anchor)
    src=once(src,anchor,anchor.replace('program(vertex,frag)','compileVehicleCity()'))
    # Keep the ordinary material loader unchanged. Additional bytes are verified and
    # go to their own immutable sampler array, never into the existing 78-page bank.
    src=once(src,'async function loadLuminarBake(){',f"""async function loadVehicleTexmat(){{
 if(!vehicleTexmatShaderReady)return;
 let tex=null;
 try{{
  if(!globalThis.crypto?.subtle)throw Error('secure-context digest unavailable');
  if(gl.getParameter(gl.MAX_ARRAY_TEXTURE_LAYERS)<12)throw Error('array layer limit');
  const raw=await unpack('assets/{A_NAME}');
  if(raw.byteLength!==12*64*64*4)throw Error('supplement length');
  const digest=Array.from(new Uint8Array(await globalThis.crypto.subtle.digest('SHA-256',raw)),v=>v.toString(16).padStart(2,'0')).join('');
  if(digest!=='{supplement_hash}')throw Error('supplement digest');
  tex=gl.createTexture();if(!tex)throw Error('texture allocation');
  gl.activeTexture(gl.TEXTURE5);gl.bindTexture(gl.TEXTURE_2D_ARRAY,tex);
  gl.texStorage3D(gl.TEXTURE_2D_ARRAY,7,gl.RGBA8,64,64,12);
  gl.texSubImage3D(gl.TEXTURE_2D_ARRAY,0,0,0,0,64,64,12,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array(raw));
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_MIN_FILTER,gl.LINEAR_MIPMAP_LINEAR);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_MAG_FILTER,gl.LINEAR);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_WRAP_S,gl.REPEAT);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_WRAP_T,gl.REPEAT);
  gl.generateMipmap(gl.TEXTURE_2D_ARRAY);
  if(gl.getError()!==gl.NO_ERROR||gl.isContextLost())throw Error('texture upload');
  vehicleTexmat=tex;vehicleTexmatStatus='active';
 }}catch(e){{if(tex)gl.deleteTexture(tex);vehicleTexmatStatus='held';console.warn('Vehicle TexMat supplement held:',e.message);}}
}}
function beginVehicleTexmat(cityProgram){{
 if(!vehicleTexmatShaderReady)return;
 // With no supplemental texture use the existing same-type sampler unit, but keep the material inactive.
 if(vehicleTexmat){{gl.activeTexture(gl.TEXTURE5);gl.bindTexture(gl.TEXTURE_2D_ARRAY,vehicleTexmat);}}
 gl.uniform1i(U(cityProgram,'vehicleMatTex'),vehicleTexmat?5:1);
 F(cityProgram,'vehicleMatActive',0);
}}
function drawVehicleTexmatActors(cityProgram){{
 if(!vehicleTexmat){{for(let m of actorMeshes)draw(m,m.active);return;}}
 for(let m of actorMeshes){{
  F(cityProgram,'vehicleMatActive',m.kind==='vehicle'?1:0);
  draw(m,m.active);
 }}
 F(cityProgram,'vehicleMatActive',0);
}}
async function loadLuminarBake(){{""")
    src=once(src,'await loadMaterials();await loadLuminarBake();','await loadMaterials();if(vehicleTexmatRequested)await loadVehicleTexmat();await loadLuminarBake();')
    active='activeCity' if 'let lp=[],lc=[]' in src and "F(activeCity,'matLayers',matLayers)" in src else 'city'
    # The reset lives just before the primary static pass, and never in the depth/shadow/sky passes.
    anchor='draw(world);if(!opt.skipUI)' if active=='activeCity' else 'draw(world);let visibleActors'
    src=once(src,anchor,f'beginVehicleTexmat({active});'+anchor)
    # Existing actor draw loop plus following call occurs only on the primary pass.
    src=once(src,'for(let m of actorMeshes)draw(m,m.active);gl.bindVertexArray(null);',
             f'drawVehicleTexmatActors({active});gl.bindVertexArray(null);')
    src=once(src,'window.__qa={worldTriangles:', 'window.__qa={...(vehicleTexmatRequested?{vehicleTexmat:{status:vehicleTexmatStatus,nonGlassPages:vehicleTexmat?12:0}}:{}),worldTriangles:')
    return src
def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--web',default=WEB,type=pathlib.Path);ap.add_argument('--p0',default=P0,type=pathlib.Path);ap.add_argument('--native',default=NATIVE,type=pathlib.Path)
    ap.add_argument('--compose',type=pathlib.Path,help='optional roster-composed local game.js (only source with known anchors)')
    a=ap.parse_args()
    bank=(a.native/'scene/fullstack-bank.bin').read_bytes()
    native=(a.native/'source/render-piccadilly.hpp').read_bytes()
    assert H(bank)==BANK_HASH and H(native)==NATIVE_SOURCE_HASH
    assert b'78+t.tex-CAR_FIRST' in native
    magic,sz,count,crc,n,_,_=struct.unpack('<8sIIIIQQ',bank[:40])
    assert (magic,sz,count,n)==(b'TXMAT1\0\0',64,91,91*PAGE)
    raw=bank[40:];assert len(raw)==n and zlib.crc32(raw)==crc
    pages=[raw[i*PAGE:(i+1)*PAGE] for i in ROLES]
    supplement=b''.join(pages);sp=H(supplement)
    comp=gzip.compress(supplement,compresslevel=9,mtime=0)
    (P/A_NAME).write_bytes(comp)
    stats=[]
    for key,d,oldsha in [('deployed',a.web,WEB_HASH),('p0',a.p0,P0_HASH)]:
        old=(d/'game.js').read_bytes();assert H(old)==oldsha
        patchtext=patch(old.decode(),sp)
        out=(P/key);out.mkdir(exist_ok=True);(out/'game.js').write_bytes(patchtext.encode())
        diff=''.join(difflib.unified_diff(old.decode().splitlines(keepends=True),
                  patchtext.splitlines(keepends=True),'a/dist/game.js','b/dist/game.js'))
        (P/f'{key}-vehicle-texmat.patch').write_text(diff)
        stats.append(dict(base=key,original=oldsha,patched=H(patchtext.encode())))
    if a.compose:
        old=a.compose.read_bytes();out=patch(old.decode(),sp).encode()
        (P/'composed').mkdir(exist_ok=True);(P/'composed/game.js').write_bytes(out)
        stats.append(dict(base='composed',original=H(old),patched=H(out)))
    arows=json.loads((a.web/'assets/meta.json').read_text())['actors']
    vehicles=[]
    for x in arows:
        f=a.web/'assets'/x['file'];p=gzip.decompress(f.read_bytes());roles={}
        assert len(p)==x['triangles']*48
        for k in range(0,len(p),48):
            r=p[k+15];assert r==p[k+31]==p[k+47]
            roles[r]=roles.get(r,0)+1
        if x['kind']=='vehicle':
            assert set(roles)<=set(ROLES)|{79}
            vehicles.append(dict(name=x['name'],triangles=x['triangles'],scoped=sum(v for k,v in roles.items() if k in ROLES),glazing=roles.get(79,0),roles=roles,decoded_sha=H(p)))
    assert sum(q['triangles'] for q in vehicles)==157045 and len(vehicles)==9
    web_manifest={f.relative_to(a.web).as_posix():H(f.read_bytes()) for f in a.web.rglob('*') if f.is_file()}
    rec=dict(native_hash=BANK_HASH,native_source_hash=NATIVE_SOURCE_HASH,native_header_crc=f'{crc:08x}',supplement_compressed_sha=H(comp),
             supplement_sha=sp,supplement_bytes=len(supplement),supplement_compressed_bytes=len(comp),
             pages=[dict(role=r,array_index=i,sha256=H(q),native_offset=40+r*PAGE) for i,(r,q) in enumerate(zip(ROLES,pages))],
             teams=stats,vehicles=vehicles,eligible_triangles=sum(q['scoped'] for q in vehicles),
             held_glazing_triangles=sum(q['glazing'] for q in vehicles),unchanged_original_source_files=len(web_manifest)-1,
             original_source=web_manifest)
    (P/'proof.json').write_text(json.dumps(rec,indent=2)+'\n')
    print(json.dumps({k:rec[k] for k in ('supplement_compressed_bytes','eligible_triangles','held_glazing_triangles','teams')},indent=2))
if __name__=='__main__':main()

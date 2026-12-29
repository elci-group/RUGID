#!/usr/bin/env python3
import argparse,difflib,json,hashlib,re
from pathlib import Path
P=Path(__file__).resolve().parent
M=json.loads((P/'bindings-receipt.json').read_text())
def once(s,a,b):
 assert s.count(a)==1, (s.count(a),a)
 return s.replace(a,b,1)
def glsl_vec(v):
 return 'vec4('+','.join(f'{float(x):.8g}' + ('.' if int(x)==x else '') for x in v)+')'
decl='\n'.join('const vec4 humanSol'+name+'[16]=vec4[16]('+','.join(glsl_vec(q['stack'][i]) for q in M['stack'])+');' for i,name in enumerate(['Top','Carrier']))
shader=(P/'human-shader.glsl').read_text().replace('__STACKS__',decl)
records={q['name']:[q[x] for x in ('file','source','meshBytes','meshSHA256','sideOffset','sideBytes')] for q in M['actors']}
template=r'''
const humanSolRequested=new URLSearchParams(window.location?.search||'').get('humanTexMat')==='sol-v3';
const humanSolPrograms=new Set(),humanSolPins=__PINS__;
const humanSolShader=__GLSL__;
let humanSolBank=null,humanSolSide=null,humanSolAdmitted=0,humanSolHeld=0;
async function humanSolSHA(raw){
 if(!globalThis.crypto?.subtle)throw Error('secure-context digest unavailable');
 return Array.from(new Uint8Array(await globalThis.crypto.subtle.digest('SHA-256',raw)),x=>x.toString(16).padStart(2,'0')).join('');
}
function humanSolStrings(v,f){
 if(!v.includes('layout(location=0)in vec3 pos;layout(location=1)in vec4 col;')||
    !v.includes('base=col.rgb;')||!f.includes('flat in float role;')||
    !f.includes('vec3 n=normalize(cross(dFdx(p),dFdy(p)));')||
    !f.includes('vec3 c=a*light*ao+'))return null;
 return [
 v.replace('out vec4 lpos;','out vec4 lpos;layout(location=3)in vec3 humanSource;out vec2 humanUV;flat out int humanRole;')
  .replace('base=col.rgb;','humanUV=humanSource.xy/2048.;humanRole=int(humanSource.z);base=col.rgb;'),
 f.replace('void main(){vec3 n=',humanSolShader+'\nvoid main(){vec3 n=')
  .replace('vec3 n=normalize(cross(dFdx(p),dFdy(p)));','vec3 n=normalize(cross(dFdx(p),dFdy(p)));vec3 hpDx=dFdx(p),hpDy=dFdy(p);vec2 huDx=dFdx(humanUV),huDy=dFdy(humanUV);')
  .replace('vec3 c=a*light*ao+','if(humanRole>0)a*=humanSolMod(hpDx,hpDy,huDx,huDy,n,v,vis);vec3 c=a*light*ao+')
 ];
}
function program(v,f){
 if(humanSolRequested){
  const pair=humanSolStrings(v,f);
  if(pair)try{const p=makeProgram(...pair);humanSolPrograms.add(p);return p;}
  catch(e){console.warn('Human TexMat shader held:',e.message);}
 }
 return makeProgram(v,f);
}
async function loadHumanSolTexmat(){
 if(!humanSolRequested||!humanSolPrograms.size)return;
 let tex=null;
 try{
  if(gl.getParameter(gl.MAX_ARRAY_TEXTURE_LAYERS)<6)throw Error('array layer limit');
  const [bank,side]=await Promise.all([unpack('assets/human-sol-v3-bank.bin.gz'),unpack('assets/human-sol-v3-bindings.bin.gz')]);
  if(bank.byteLength!==__BANKLEN__||side.byteLength!==__SIDELEN__||
     await humanSolSHA(bank)!=='__BANKSHA__'||await humanSolSHA(side)!=='__SIDESHA__')throw Error('cook or binding digest');
  tex=gl.createTexture();if(!tex)throw Error('texture allocation');
  gl.activeTexture(gl.TEXTURE6);gl.bindTexture(gl.TEXTURE_2D_ARRAY,tex);
  gl.texStorage3D(gl.TEXTURE_2D_ARRAY,7,gl.RGBA8,64,64,6);
  let offset=0;
  for(let mip=0;mip<=6;mip++){
   const n=64>>mip,sz=n*n*6*4;
   gl.texSubImage3D(gl.TEXTURE_2D_ARRAY,mip,0,0,0,n,n,6,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array(bank,offset,sz));offset+=sz;
  }
  if(offset!==bank.byteLength)throw Error('bank schema');
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_MIN_FILTER,gl.NEAREST_MIPMAP_NEAREST);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_WRAP_S,gl.REPEAT);
  gl.texParameteri(gl.TEXTURE_2D_ARRAY,gl.TEXTURE_WRAP_T,gl.REPEAT);
  if(gl.getError()!==gl.NO_ERROR||gl.isContextLost())throw Error('texture upload');
  humanSolBank=tex;humanSolSide=side;
 }catch(e){if(tex)gl.deleteTexture(tex);console.warn('Human TexMat source held:',e.message);}
}
async function attachHumanSolTexmat(m,a,meshBytes){
 if(!humanSolBank||a.kind!=='human')return;
 let buf=null;
 try{
  const q=humanSolPins[a.name];
  if(!Object.hasOwn(humanSolPins,a.name)||a.file!==q[0]||a.source!==q[1]||meshBytes.byteLength!==q[2]||
     await humanSolSHA(meshBytes)!==q[3]||q[5]!==m.n*6)throw Error('human mesh provenance mismatch');
  buf=gl.createBuffer();if(!buf)throw Error('human UV allocation');
  gl.bindVertexArray(m.vao);gl.bindBuffer(gl.ARRAY_BUFFER,buf);
  gl.bufferData(gl.ARRAY_BUFFER,new Uint8Array(humanSolSide,q[4],q[5]),gl.STATIC_DRAW);
  gl.enableVertexAttribArray(3);gl.vertexAttribPointer(3,3,gl.SHORT,false,6,0);
  if(gl.getError()!==gl.NO_ERROR||gl.isContextLost())throw Error('human UV upload');
  m.humanSolBinding=buf;humanSolAdmitted++;
 }catch(e){
  humanSolHeld++;
  if(buf){gl.bindVertexArray(m.vao);gl.disableVertexAttribArray(3);gl.deleteBuffer(buf);}
  console.warn('Human TexMat role binding held:',a.name,e.message);
 }finally{gl.bindVertexArray(null);}
}
function beginHumanSolTexmat(p){
 if(!humanSolPrograms.has(p))return;
 if(humanSolBank){gl.activeTexture(gl.TEXTURE6);gl.bindTexture(gl.TEXTURE_2D_ARRAY,humanSolBank);}
 gl.uniform1i(U(p,'humanSolTex'),humanSolBank?6:1);
 F(p,'humanSolActive',humanSolBank?1:0);
}
'''
values={'__PINS__':json.dumps(records,separators=(',',':')),'__GLSL__':json.dumps(shader),
 '__BANKLEN__':str(M['bankBytes']),'__SIDELEN__':str(M['bindBytes']),'__BANKSHA__':M['bankSHA256'],'__SIDESHA__':M['bindSHA256']}
for a,b in values.items():template=template.replace(a,b)
def patch(src):
 src=once(src,'function program(v,f){','function makeProgram(v,f){')
 src=once(src,'const sky=program(',template+'\nconst sky=program(')
 src=once(src,'await loadMaterials();','await loadMaterials();await loadHumanSolTexmat();')
 # Independent of vehicle policy method: only human actor's original post-mesh path.
 candidates=list(re.finditer(r'(?:let|const) m=mesh\(mb,true\);Object.assign\(m,(?:a|donor)\);',src))
 assert len(candidates)==1, len(candidates)
 obj=candidates[0].group()
 src=once(src,obj,obj+'await attachHumanSolTexmat(m,a,mb);')
 matches=re.findall(r"F\((\w+),'matLayers',matLayers\)",src)
 assert len(matches)==1,matches
 p=matches[0];a=f"F({p},'matLayers',matLayers);"
 src=once(src,a,a+f'beginHumanSolTexmat({p});')
 src=once(src,'window.__qa={','window.__qa={humanTexmat:{requested:humanSolRequested,admitted:humanSolAdmitted,held:humanSolHeld,nativeSwatches:humanSolBank?6:0},')
 return src
def main():
 ap=argparse.ArgumentParser()
 ap.add_argument('game',type=Path);ap.add_argument('out',type=Path);ap.add_argument('--diff',type=Path)
 a=ap.parse_args()
 s=a.game.read_text();out=patch(s)
 a.out.parent.mkdir(exist_ok=True,parents=True);a.out.write_text(out)
 if a.diff:a.diff.write_text(''.join(difflib.unified_diff(s.splitlines(True),out.splitlines(True),'a/dist/game.js','b/dist/game.js')))
 print('parent',hashlib.sha256(s.encode()).hexdigest(),'result',hashlib.sha256(out.encode()).hexdigest())
if __name__=='__main__':main()

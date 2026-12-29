"""Compile/link exact GLSL ES strings offline via EGL/GLES. NOT a browser or render qualification."""
import ctypes as C,json,os,sys
from pathlib import Path
os.environ.setdefault('EGL_PLATFORM','surfaceless');os.environ.setdefault('LIBGL_ALWAYS_SOFTWARE','1')
egl=C.CDLL('libEGL.so.1');gl=C.CDLL('libGLESv2.so.2')
vp=C.c_void_p;i=C.c_int;ui=C.c_uint;B=C.c_char_p
def bind(lib,n,r,a):
 f=getattr(lib,n);f.restype=r;f.argtypes=a;return f
def E(n,r,a):return bind(egl,n,r,a)
def G(n,r,a):return bind(gl,n,r,a)
err=E('eglGetError',i,[])
def ck(v,stage):
 if not v:raise RuntimeError(f'{stage} failed: EGL 0x{err():04x}')
 return v
disp=E('eglGetPlatformDisplay',vp,[ui,vp,C.POINTER(i)])(0x31DD,None,None);ck(disp,'surfaceless display')
ma=i();mi=i();ck(E('eglInitialize',ui,[vp,C.POINTER(i),C.POINTER(i)])(disp,C.byref(ma),C.byref(mi)),'initialize')
ck(E('eglBindAPI',ui,[ui])(0x30A0),'bind GLES API')
attrs=(i*13)(0x3033,1,0x3040,0x40,0x3024,8,0x3023,8,0x3022,8,0x3025,24,0x3038)
cfg=vp();num=i();ck(E('eglChooseConfig',ui,[vp,C.POINTER(i),C.POINTER(vp),i,C.POINTER(i)])(disp,attrs,C.byref(cfg),1,C.byref(num)),'choose GLES3 config');ck(num.value,'available GLES3 config')
pa=(i*5)(0x3057,512,0x3056,512,0x3038);surface=ck(E('eglCreatePbufferSurface',vp,[vp,vp,C.POINTER(i)])(disp,cfg,pa),'pbuffer')
ca=(i*3)(0x3098,3,0x3038);ctx=ck(E('eglCreateContext',vp,[vp,vp,vp,C.POINTER(i)])(disp,cfg,None,ca),'GLES3 context');ck(E('eglMakeCurrent',ui,[vp,vp,vp,vp])(disp,surface,surface,ctx),'make current')
version=G('glGetString',B,[ui]);print('EGL',ma.value,mi.value,'renderer',version(0x1F01).decode(),'GL',version(0x1F02).decode(),'GLSL',version(0x8B8C).decode())
create=G('glCreateShader',ui,[ui]);source=G('glShaderSource',None,[ui,i,C.POINTER(B),C.POINTER(i)]);compile=G('glCompileShader',None,[ui]);shinfo=G('glGetShaderiv',None,[ui,ui,C.POINTER(i)]);shlog=G('glGetShaderInfoLog',None,[ui,i,C.POINTER(i),vp])
program=G('glCreateProgram',ui,[]);attach=G('glAttachShader',None,[ui,ui]);link=G('glLinkProgram',None,[ui]);pinfo=G('glGetProgramiv',None,[ui,ui,C.POINTER(i)]);plog=G('glGetProgramInfoLog',None,[ui,i,C.POINTER(i),vp])
import gzip,hashlib
import numpy as np
from PIL import Image,ImageDraw
src=Path(sys.argv[1]) if len(sys.argv)>1 else Path('/tmp/hackney-site-verify/.sites-checkout/dist')
local=Path(__file__).resolve().parent
start=time=None
def require(prog,v,f):
 ids=[]
 for src,ty in [(v,0x8B31),(f,0x8B30)]:
  sh=create(ty);raw=src.encode();arr=(B*1)(raw);ln=i(len(raw));source(sh,1,arr,C.byref(ln));compile(sh);q=i();shinfo(sh,0x8B81,C.byref(q))
  if not q.value:
   b=C.create_string_buffer(4096);shlog(sh,len(b),None,b);raise RuntimeError(b.value.decode())
  ids.append(sh)
 p=program()
 for sh in ids: attach(p,sh)
 link(p);q=i();pinfo(p,0x8B82,C.byref(q))
 if not q.value:
  b=C.create_string_buffer(4096);plog(p,len(b),None,b);raise RuntimeError(b.value.decode())
 return p
programs=json.loads((local/'shader-programs.json').read_text())
dev=[require(q['name'],q['vertex'],q['fragment']) for q in programs]
for q in json.loads((local/'shader-programs-p0.json').read_text())[2:]:
 require(q['name'],q['vertex'],q['fragment']);print(q['name'],'exact variation linked')
depthSrc='''#version 300 es
precision highp float;
out vec4 outColor;
void main(){uint v=uint(gl_FragCoord.z*16777215.);outColor=vec4(float(v&255u),float((v>>8)&255u),float((v>>16)&255u),255.)/255.;}
'''
dps=[require('depth'+q['name'],q['vertex'],depthSrc) for q in programs]
def bindGL(n,a,r=None):return G('gl'+n,r,a)
def gen(n):
 x=ui();bindGL('Gen'+n,[i,C.POINTER(ui)])(1,C.byref(x));return x.value
bufBind=bindGL('BindBuffer',[ui,ui]);bufData=bindGL('BufferData',[ui,C.c_ssize_t,vp,ui]);attrib=bindGL('VertexAttribPointer',[ui,i,ui,C.c_ubyte,i,vp]);enableAttr=bindGL('EnableVertexAttribArray',[ui]);constAttr=bindGL('VertexAttrib4f',[ui]+[C.c_float]*4);bindVAO=bindGL('BindVertexArray',[ui]);texBind=bindGL('BindTexture',[ui,ui]);active=bindGL('ActiveTexture',[ui]);texparam=bindGL('TexParameteri',[ui,ui,i])
use=bindGL('UseProgram',[ui]);uniform=bindGL('GetUniformLocation',[ui,B],i)
def uf(p,k,v):bindGL('Uniform1f',[i,C.c_float])(uniform(p,k.encode()),v)
def ui1(p,k,v):bindGL('Uniform1i',[i,i])(uniform(p,k.encode()),v)
def uv3(p,k,v):bindGL('Uniform3f',[i]+[C.c_float]*3)(uniform(p,k.encode()),*v)
def mat(p,k,v):bindGL('UniformMatrix4fv',[i,i,C.c_ubyte,vp])(uniform(p,k.encode()),1,0,np.ascontiguousarray(v.T,dtype=np.float32).ctypes.data)
def buf(b,q,n,typ,normalized,stride,offset):
 bufBind(0x8892,b)
 bufData(0x8892,len(q),q,0x88e4)
 i0=0 if typ==0x1406 else 3
 enableAttr(i0);attrib(i0,n,typ,normalized,stride,offset)
def vao(mesh,binding=None):
 vao=gen('VertexArrays');bindVAO(vao);a=gen('Buffers')
 buf(a,mesh,3,0x1406,0,16,None)
 enableAttr(1);attrib(1,4,0x1401,1,16,12)
 constAttr(2,0,0,0,0)
 constAttr(3,0,0,0,0)
 if binding is not None:buf(gen('Buffers'),binding,3,0x1402,0,6,None)
 return vao
tex=gen('Textures')
active(0x84c0+6);texBind(0x8c1a,tex)
bindGL('TexStorage3D',[ui,i,ui,i,i,i])(0x8c1a,7,0x8058,64,64,6)
bank=gzip.decompress((local/'dist/assets/human-sol-v3-bank.bin.gz').read_bytes());curr=0
for mip in range(7):
 n=64>>mip;size=n*n*6*4
 bindGL('TexSubImage3D',[ui,i,i,i,i,i,i,i,ui,ui,vp])(0x8c1a,mip,0,0,0,n,n,6,0x1908,0x1401,bank[curr:curr+size])
 curr+=size
assert curr==len(bank)
for k,v in [(0x2801,0x2700),(0x2800,0x2600),(0x2802,0x2901),(0x2803,0x2901)]:texparam(0x8c1a,k,v)
def norm(v):return v/np.linalg.norm(v)
def project(center,eye,scale):
 f=norm(eye-center);rt=norm(np.cross(np.array([0,1,0]),f));up=np.cross(f,rt)
 view=np.identity(4);view[:3,:3]=[rt,up,f];view[:3,3]=-view[:3,:3]@eye
 op=np.identity(4);op[0,0]=op[1,1]=1./scale;op[2,2]=-2./9.9;op[2,3]=-10.1/9.9
 return op@view
bindGL('Viewport',[i,i,i,i])(0,0,512,512);bindGL('Enable',[ui])(0x0b71)
read=bindGL('ReadPixels',[i,i,i,i,ui,ui,vp])
def render(p,mesh,n,CVP,eye,enabled):
 use(p)
 mat(p,'vp',CVP);mat(p,'lightVP',CVP)
 uv3(p,'eye',eye);uv3(p,'sun',norm(np.array([-.46,.72,.52])));uv3(p,'moon',[0,1,0])
 uv3(p,'fogRGB',[.25,.28,.33]);uv3(p,'sunRGB',[1.,.95,.86]);uv3(p,'lumScale',[0,0,0])
 uf(p,'day',.82);uf(p,'solar',.85);uf(p,'moonPower',0);uf(p,'tw',0);uf(p,'ambient',.55)
 uf(p,'matLayers',0);uf(p,'albedoActive',0);uf(p,'shadowActive',0);uf(p,'humanSolActive',float(enabled))
 for key,val in [('shadowTex',0),('matTex',1),('albTex',2),('lumTex',3),('humanSolTex',6)]:ui1(p,key,val)
 bindGL('ClearColor',[C.c_float]*4)(.07,.09,.12,0.)
 bindGL('Clear',[ui])(0x4000|0x0100)
 bindVAO(mesh);bindGL('DrawArrays',[ui,i,i])(4,0,n)
 pix=np.empty((512,512,4),np.uint8);read(0,0,512,512,0x1908,0x1401,pix.ctypes.data)
 er=bindGL('GetError',[],ui)();assert er==0,hex(er)
 return pix[::-1].copy()
bankSide=gzip.decompress((local/'dist/assets/human-sol-v3-bindings.bin.gz').read_bytes())
manifest=json.loads((local/'bindings-receipt.json').read_text())
out=[];checks=[]
for q in manifest['actors']:
 n=q['triangles']*3;raw=gzip.decompress((src/'assets'/q['file']).read_bytes());side=bankSide[q['sideOffset']:q['sideOffset']+q['sideBytes']]
 xyz=np.frombuffer(raw,np.float32).reshape(-1,4)[:,:3]
 a,b=xyz.min(axis=0),xyz.max(axis=0);t=(a+b)*.5
 VAO=vao(raw,side)
 for zsign in (1,-1):
  eye=t+[1.1,.34,zsign*3.5]
  CVP=project(t,eye,max((b-a))*0.56)
  orig=render(dev[0],VAO,n,CVP,eye,False)
  off=render(dev[1],VAO,n,CVP,eye,False)
  on=render(dev[1],VAO,n,CVP,eye,True)
  assert np.array_equal(orig,off), (q['name'],zsign,np.count_nonzero(np.any(orig!=off,axis=2)))
  assert np.array_equal(on,render(dev[1],VAO,n,CVP,eye,True))
  x0=render(dps[0],VAO,n,CVP,eye,False);x1=render(dps[1],VAO,n,CVP,eye,True);assert np.array_equal(x0,x1)
  mask=np.any(x0!=x0[0,0],axis=2);edit=np.any(orig!=on,axis=2)
  assert 1_000<mask.sum()<160_000 and not edit[~mask].any() and edit[mask].any()
  checks.append({'actor':q['name'],'angle':zsign,'changed':int(edit.sum()),'visible':int(mask.sum()),'offSame':True,'repeatSame':True,'encodedDepthSame':True,'backgroundSame':True})
  if zsign==1:out.append((q['name'],orig,on,edit))
# Unbound actual vehicle; no human attribute (default zero) and same image regardless of patch/flag.
raw=gzip.decompress((src/'assets/Micra.bin.gz').read_bytes());center=np.array([0.,.6,0.]);eye=np.array([2.1,1.45,3.6]);c=project(center,eye,2.6)
a=render(dev[0],vao(raw),len(raw)//16,c,eye,False)
b=render(dev[1],vao(raw),len(raw)//16,c,eye,True)
assert np.array_equal(a,b)
# Held human has the original carrier only; must also match despite active supplement.
q=manifest['actors'][0];raw=gzip.decompress((src/'assets'/q['file']).read_bytes())
a=render(dev[0],vao(raw),len(raw)//16,c,eye,False); b=render(dev[1],vao(raw),len(raw)//16,c,eye,True)
assert np.array_equal(a,b)
R={'scope':'Mesa GLES offscreen pbuffer with exact web city GLSL, fixed fixture lighting/uniforms, source actors. Not browser/live title.','unboundVehicleAndHeldHumanExact':True,'rows':checks,'changedTotal':sum(q['changed'] for q in checks),'visibleTotal':sum(q['visible'] for q in checks)}
(local/'egl-receipt.json').write_text(json.dumps(R,indent=2)+'\n')
print(json.dumps(R,indent=2))
mont=Image.new('RGB',(1554,1090),(17,23,31)); d=ImageDraw.Draw(mont)
d.text((18,14),'SOL HUMAN TEXMAT  |  MESA GLES  |  SAME SOURCE LOD & RGB  |  ORIGINAL / TWO-LAYER ON / CHANGED-PIXEL MASK',fill='white')
for ii,(n,a,b,mask) in enumerate(out):
 x=12+(ii%3)*514; y=35+(ii//3)*519
 d.text((x,y),n+'  (original / TexMat)',fill='white')
 for jj,q in enumerate([a,b]):
  im=Image.fromarray(q[:,:,:3]).resize((254,254))
  mont.paste(im,(x+254*jj,y+16))
 image=Image.fromarray(np.where(mask[:,:,None], np.array([255,143,56],dtype=np.uint8)[None,None,:], np.array([20,27,36],dtype=np.uint8)[None,None,:])).resize((254,221))
 mont.paste(image,(x,y+273))
 words=next(q for q in checks if q['actor']==n and q['angle']==1)
 d.text((x+264,y+288),f"{words['changed']:,} changed\n{words['visible']:,} visible\nDepth / background exact",fill='white')
mont.save(local/'SOL-Human-TexMat-GLES-review.jpg',quality=91)

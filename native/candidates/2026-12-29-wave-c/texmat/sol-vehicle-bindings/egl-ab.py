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
pa=(i*5)(0x3057,640,0x3056,400,0x3038);surface=ck(E('eglCreatePbufferSurface',vp,[vp,vp,C.POINTER(i)])(disp,cfg,pa),'pbuffer')
ca=(i*3)(0x3098,3,0x3038);ctx=ck(E('eglCreateContext',vp,[vp,vp,vp,C.POINTER(i)])(disp,cfg,None,ca),'GLES3 context');ck(E('eglMakeCurrent',ui,[vp,vp,vp,vp])(disp,surface,surface,ctx),'make current')
version=G('glGetString',B,[ui]);print('EGL',ma.value,mi.value,'renderer',version(0x1F01).decode(),'GL',version(0x1F02).decode(),'GLSL',version(0x8B8C).decode())
from io import BytesIO
import gzip, hashlib, numpy as np
from PIL import Image, ImageDraw
W,H=640,400
ROOT=Path('/tmp/hackney-site-verify/.sites-checkout/dist/assets')
PROOF=json.loads(Path('proof.json').read_text())
PROGRAMS=json.loads(Path('shader-programs.json').read_text())
def fn(n,r,*a):return G('gl'+n,r,list(a))
FLOAT=C.c_float;PTR=C.c_void_p
def call(n,typ,*args):return fn(n,None,*typ)(*args)
def f(n,*xs):call(n,[FLOAT]*len(xs),*xs)
def u(n,*xs):call(n,[ui]*len(xs),*xs)
def gerr():
 z=fn('GetError',ui)()
 assert not z,hex(z)
def create(n):
 q=ui();call('Gen'+n,[i,C.POINTER(ui)],1,C.byref(q));return q.value
def program(rec):
 ids=[]
 for k,typ in [('vertex',0x8B31),('fragment',0x8B30)]:
  sh=fn('CreateShader',ui,ui)(typ)
  raw=rec[k].encode(); arr=(B*1)(raw);ln=i(len(raw))
  call('ShaderSource',[ui,i,C.POINTER(B),C.POINTER(i)],sh,1,arr,C.byref(ln));u('CompileShader',sh)
  ok=i();call('GetShaderiv',[ui,ui,C.POINTER(i)],sh,0x8B81,C.byref(ok))
  if not ok.value:
   b=C.create_string_buffer(4000);call('GetShaderInfoLog',[ui,i,C.POINTER(i),PTR],sh,len(b),None,b);raise RuntimeError(b.value)
  ids.append(sh)
 p=fn('CreateProgram',ui)()
 for sh in ids:u('AttachShader',p,sh)
 u('LinkProgram',p);ok=i();call('GetProgramiv',[ui,ui,C.POINTER(i)],p,0x8B82,C.byref(ok))
 if not ok.value:
  b=C.create_string_buffer(4000);call('GetProgramInfoLog',[ui,i,C.POINTER(i),PTR],p,len(b),None,b);raise RuntimeError(b.value)
 for sh in ids:u('DeleteShader',sh)
 return p
p={k:program(v) for k,v in PROGRAMS.items()}
print('Linked exact browser shader pairs:',','.join(p))
role_prog=program({'vertex':PROGRAMS['legacy']['vertex'],'fragment':"""#version 300 es
precision highp float;flat in float role;out vec4 outColor;
void main(){outColor=vec4(role/255.,0.,0.,1.);}"""})
depthread_prog=program({'vertex':"""#version 300 es
void main(){vec2 x=vec2((gl_VertexID<<1)&2,gl_VertexID&2);gl_Position=vec4(x*2.-1.,0.,1.);}""",
'fragment':"""#version 300 es
precision highp float;precision highp int;uniform highp sampler2D dt;out vec4 outColor;
void main(){uint d=floatBitsToUint(texelFetch(dt,ivec2(gl_FragCoord.xy),0).r);
outColor=vec4(uvec4(d, d>>8, d>>16, d>>24)&255u)/255.;}"""})
getU=fn('GetUniformLocation',i,ui,B)
def uf(pr,k,x):call('Uniform1f',[i,FLOAT],getU(pr,k.encode()),x)
def ui1(pr,k,x):call('Uniform1i',[i,i],getU(pr,k.encode()),x)
def vec(pr,k,x):
 v=(FLOAT*len(x))(*x);call('Uniform'+str(len(x))+'fv',[i,i, PTR],getU(pr,k.encode()),1,v)
def vector_array(pr,k,n,x):
 v=(FLOAT*len(x))(*x);call('Uniform4fv',[i,i,PTR],getU(pr,k.encode()),n,v)
def mat(pr,k,x):
 v=(FLOAT*16)(*np.asarray(x,dtype=np.float32).T.ravel());call('UniformMatrix4fv',[i,i,C.c_ubyte,PTR],getU(pr,k.encode()),1,0,v)
def load(fn):return gzip.decompress((ROOT/fn).read_bytes())
def attr(k,n,typ,normalized,stride,offset):
 u('EnableVertexAttribArray',k)
 call('VertexAttribPointer',[ui,i,ui,C.c_ubyte,i,PTR],k,n,typ,normalized,stride,PTR(offset))
vao=create('VertexArrays');blank=create('VertexArrays');vbo=create('Buffers')
u('BindVertexArray',vao);u('BindBuffer',0x8892,vbo);attr(0,3,0x1406,0,16,0);attr(1,4,0x1401,1,16,12)
u('DisableVertexAttribArray',2)
def texture2(internal,w,h,fmt,typ,data=None):
 t=create('Textures');u('BindTexture',0x0DE1,t);call('TexImage2D',[ui,i,i,i,i,i,ui,ui,PTR],0x0DE1,0,internal,w,h,0,fmt,typ,data)
 for k in (0x2800,0x2801):call('TexParameteri',[ui,ui,i],0x0DE1,k,0x2600)
 return t
fb=create('Framebuffers');u('BindFramebuffer',0x8D40,fb)
color=texture2(0x8058,W,H,0x1908,0x1401);depth=texture2(0x81A6,W,H,0x1902,0x1405)
u('FramebufferTexture2D',0x8D40,0x8CE0,0x0DE1,color,0);u('FramebufferTexture2D',0x8D40,0x8D00,0x0DE1,depth,0)
assert fn('CheckFramebufferStatus',ui,ui)(0x8D40)==0x8CD5
fb2=create('Framebuffers');u('BindFramebuffer',0x8D40,fb2)
color2=texture2(0x8058,W,H,0x1908,0x1401)
u('FramebufferTexture2D',0x8D40,0x8CE0,0x0DE1,color2,0)
assert fn('CheckFramebufferStatus',ui,ui)(0x8D40)==0x8CD5
dummy=texture2(0x8058,1,1,0x1908,0x1401,b'\0\0\0\xff')
def texarr(raw,n):
 t=create('Textures');u('BindTexture',0x8C1A,t)
 call('TexImage3D',[ui,i,i,i,i,i,i,ui,ui,PTR],0x8C1A,0,0x8058,64,64,n,0,0x1908,0x1401,raw)
 for k,v in [(0x2801,0x2703),(0x2800,0x2601),(0x2802,0x2901),(0x2803,0x2901)]:
  call('TexParameteri',[ui,ui,i],0x8C1A,k,v)
 u('GenerateMipmap',0x8C1A);gerr();return t
matTex=texarr(load('texmat.bin.gz'),78);albTex=texarr(load('albedo.bin.gz'),78)
supp=texarr(gzip.decompress(Path('vehicle-texmat-sol-v3.bin.gz').read_bytes()),12)
asset_names=[v['name'] for v in PROOF['vehicles']]
assets={n:load(n+'.bin.gz') for n in asset_names+['FieldMaple','Human-01','Pigeon']}
def upload(raw):
 u('BindBuffer',0x8892,vbo)
 call('BufferData',[ui,C.c_ssize_t,PTR,ui],0x8892,len(raw),raw,0x88E0)
def set_tex(pr,key,unit,target,tex):
 u('ActiveTexture',0x84C0+unit);u('BindTexture',target,tex);ui1(pr,key,unit)
def normalize(x):return x/np.linalg.norm(x)
def view(eye,at):
 z=normalize(np.array(eye)-at);x=normalize(np.cross([0,1,0],z));y=np.cross(z,x)
 return np.array([list(x)+[-np.dot(x,eye)],list(y)+[-np.dot(y,eye)],list(z)+[-np.dot(z,eye)],[0,0,0,1]])
def persp():
 f=1./np.tan(np.deg2rad(54)/2);n=.12;z=45.
 return np.array([[f*H/W,0,0,0],[0,f,0,0],[0,0,(z+n)/(n-z),2*z*n/(n-z)],[0,0,-1,0]])
def read():
 b=np.zeros((H,W,4),dtype='u1')
 call('ReadPixels',[i,i,i,i,ui,ui,PTR],0,0,W,H,0x1908,0x1401,b.ctypes.data);gerr();return np.flipud(b).copy()
def measure(pr,name,eye,at,move=(0.,0.,0.,0.),active=True,scene=None):
 u('BindFramebuffer',0x8D40,fb);u('Viewport',0,0,W,H);u('UseProgram',pr)
 u('Enable',0x0B71);f('ClearColor',.08,.10,.14,1.0);u('Clear',0x4100)
 u('BindVertexArray',vao);mat(pr,'vp',persp()@view(eye,at));mat(pr,'lightVP',np.eye(4));vec(pr,'eye',eye)
 vec(pr,'sun',normalize(np.array([.42,.62,.66])));vec(pr,'moon',[0,1,0]);vec(pr,'sunRGB',[.88,.76,.61]);vec(pr,'fogRGB',[.22,.26,.35])
 for k,v in [('matLayers',78),('albedoActive',1),('day',.82),('solar',.9),('moonPower',0),('tw',.09),('shadowActive',0),('ambient',.6),('actorShadowActive',0)]:
  uf(pr,k,v)
 # Fixtures use exact shader/payload and fixed controlled uniforms. No simulated city lighting.
 set_tex(pr,'shadowTex',0,0x0DE1,dummy);set_tex(pr,'matTex',1,0x8C1A,matTex);set_tex(pr,'albTex',2,0x8C1A,albTex)
 set_tex(pr,'lumTex',3,0x0DE1,dummy);set_tex(pr,'actorShadowTex',4,0x0DE1,dummy);set_tex(pr,'vehicleMatTex',5,0x8C1A,supp)
 vec(pr,'lumRect',[2,2,0,0]);vec(pr,'lumScale',[0,0,0]);vector_array(pr,'lights[0]',5,[0,0,0,.001]*5);vector_array(pr,'lightColors[0]',5,[0,0,0,0]*5)
 for nm,mv,allow in scene or [(name,move,active)]:
  uf(pr,'vehicleMatActive',1 if allow else 0)
  call('VertexAttrib4f',[ui,FLOAT,FLOAT,FLOAT,FLOAT],2,*mv)
  raw=assets[nm];upload(raw);u('DrawArrays',4,0,len(raw)//16)
 pix=read()
 if pr==role_prog:return pix[:,:,0]
 u('BindFramebuffer',0x8D40,fb2);u('Disable',0x0B71);u('UseProgram',depthread_prog);u('BindVertexArray',blank)
 set_tex(depthread_prog,'dt',0,0x0DE1,depth);u('DrawArrays',4,0,3)
 return pix,read()
proof={};outdir=Path('renders');outdir.mkdir(exist_ok=True)
ids={v['name']:v for v in PROOF['vehicles']}
def capture(name,eye,at,move=(0,0,0,0),scene=None,suffix=''):
 k=name+suffix
 mask=measure(role_prog,name,eye,at,move,scene=scene)
 before,base_depth=measure(p['legacy'],name,eye,at,move,scene=scene)
 off,off_depth=measure(p['vehicle'],name,eye,at,move,active=False,
     scene=[(n,m,False) for n,m,_ in scene] if scene else None)
 after,depth_after=measure(p['vehicle'],name,eye,at,move,scene=scene)
 assert np.array_equal(before,off) and np.array_equal(base_depth,off_depth) and np.array_equal(base_depth,depth_after),k
 changed=(before!=after).any(2);eligible=np.isin(mask,[78,*range(80,91)])
 assert np.all(~changed|eligible),k
 n=int(changed.sum());assert n>0,k
 assert (before[:,:,3]==after[:,:,3]).all()
 exact_repeat,repeat_depth=measure(p['vehicle'],name,eye,at,move,scene=scene)
 assert np.array_equal(after,exact_repeat) and np.array_equal(depth_after,repeat_depth),k
 proof[k]=dict(changed=n,eligible_visible=int(eligible.sum()),outside_changed=int((changed&~eligible).sum()),
   role79_visible=int((mask==79).sum()),role79_changed=int((changed&(mask==79)).sum()),
   roles_changed={str(int(r)):int((changed&(mask==r)).sum()) for r in np.unique(mask[changed])},
   off_rgba_sha=hashlib.sha256(before).hexdigest(),on_rgba_sha=hashlib.sha256(after).hexdigest(),
   depth_bits_sha=hashlib.sha256(base_depth).hexdigest(),depth_and_off_exact=True,repeat_exact=True)
 if name in {'Prius','Etron'}:
  for label,arr in [('before',before),('after',after),('delta', np.clip(abs(after.astype(int)-before.astype(int))*6,0,255).astype('u1'))]:
   Image.fromarray(arr[:,:,:3]).save(outdir/f'{k}-{label}.png')
 return before,after,base_depth,mask,changed
for name in asset_names:
 if name.startswith('Lime') or name=='CityBike':eye=[2.1,1.3,2.45];at=[0,.57,0]
 else:eye=[4.2,2.55,4.8];at=[0,.7,0]
 capture(name,eye,at)
a,b,d,r,ch=capture('Prius',[5.5,2.9,6.4],[.0,.7,0],scene=[('Prius',(.45,0,0,.35),True),('Human-01',(-2.7,0,0,0),False),('Pigeon',(2.35,0,1.7,0),False)],suffix='-mixed')
assert (r==96).sum()>100 and (r==97).sum()>20
proof['Prius-mixed']['nonvehicle_visible']=int(((r==96)|(r==97)).sum())
# P0 runs the exact actor-Luminar fragment too, its additional shadow read held off in this controlled fixture.
a,da=measure(p['legacyP0'],'Prius',[4.2,2.55,4.8],[0,.7,0]);b,db=measure(p['vehicleP0'],'Prius',[4.2,2.55,4.8],[0,.7,0])
assert np.array_equal(da,db) and hashlib.sha256(a).hexdigest()==proof['Prius']['off_rgba_sha'] and hashlib.sha256(b).hexdigest()==proof['Prius']['on_rgba_sha']
bare=measure(p['vehicle'],'Prius',[4.2,2.55,4.8],[0,.7,0],active=False)[0]
assert hashlib.sha256(bare).hexdigest()==proof['Prius']['off_rgba_sha']
proof['p0_no_dynamic_shadow_fixture_matches']=True
Path('egl-ab.json').write_text(json.dumps(proof,indent=2)+'\n')
print(json.dumps({k:v['changed'] for k,v in proof.items() if isinstance(v,dict)},indent=2))
print('PASS exact legacy RGBA; exact matched depth bit pixels and repeat; zero non-target/role79 changes; actual WebGL shader under Mesa GLES not live browser')

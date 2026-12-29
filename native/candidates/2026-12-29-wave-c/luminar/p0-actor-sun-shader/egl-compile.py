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
pa=(i*5)(0x3057,16,0x3056,16,0x3038);surface=ck(E('eglCreatePbufferSurface',vp,[vp,vp,C.POINTER(i)])(disp,cfg,pa),'pbuffer')
ca=(i*3)(0x3098,3,0x3038);ctx=ck(E('eglCreateContext',vp,[vp,vp,vp,C.POINTER(i)])(disp,cfg,None,ca),'GLES3 context');ck(E('eglMakeCurrent',ui,[vp,vp,vp,vp])(disp,surface,surface,ctx),'make current')
version=G('glGetString',B,[ui]);print('EGL',ma.value,mi.value,'renderer',version(0x1F01).decode(),'GL',version(0x1F02).decode(),'GLSL',version(0x8B8C).decode())
create=G('glCreateShader',ui,[ui]);source=G('glShaderSource',None,[ui,i,C.POINTER(B),C.POINTER(i)]);compile=G('glCompileShader',None,[ui]);shinfo=G('glGetShaderiv',None,[ui,ui,C.POINTER(i)]);shlog=G('glGetShaderInfoLog',None,[ui,i,C.POINTER(i),vp])
program=G('glCreateProgram',ui,[]);attach=G('glAttachShader',None,[ui,ui]);link=G('glLinkProgram',None,[ui]);pinfo=G('glGetProgramiv',None,[ui,ui,C.POINTER(i)]);plog=G('glGetProgramInfoLog',None,[ui,i,C.POINTER(i),vp])
for rec in json.loads(Path('shader-programs.json').read_text()):
 ids=[]
 for k,typ in [('vertex',0x8B31),('fragment',0x8B30)]:
  sh=create(typ);raw=rec[k].encode();arr=(B*1)(raw);ln=i(len(raw));source(sh,1,arr,C.byref(ln));compile(sh);ok=i();shinfo(sh,0x8B81,C.byref(ok));n=i();shinfo(sh,0x8B84,C.byref(n));b=C.create_string_buffer(max(n.value,1));shlog(sh,len(b),None,b)
  print(rec['name'],k,'PASS' if ok.value else 'FAIL',b.value.decode(errors='replace'));assert ok.value,rec['name']
  ids.append(sh)
 p=program()
 for sh in ids:attach(p,sh)
 link(p);ok=i();pinfo(p,0x8B82,C.byref(ok));n=i();pinfo(p,0x8B84,C.byref(n));b=C.create_string_buffer(max(n.value,1));plog(p,len(b),None,b);print(rec['name'],'link','PASS' if ok.value else 'FAIL',b.value.decode(errors='replace'));assert ok.value,rec['name']
 G('glDeleteProgram',None,[ui])(p)
 for sh in ids:G('glDeleteShader',None,[ui])(sh)
print('PASS five exact GLES3 shader pairs compiled and linked. No actual browser or render test performed.')

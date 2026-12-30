"""Submit captured WebGL2 JS entrypoint calls to real Mesa GLES3, not a colour stub."""
import ctypes as c, os,gzip,json,hashlib,struct
from pathlib import Path
from PIL import Image
P=Path(__file__).resolve().parent;T=P/'gl-data';cmd=json.loads((T/'commands.json').read_text())
os.environ['EGL_PLATFORM']='surfaceless';E=c.CDLL('libEGL.so.1');G=c.CDLL('libGLESv2.so.2')
ptr=c.c_void_p;i=c.c_int;ui=c.c_uint;f=c.c_float;B=c.c_ubyte;by=c.c_char_p
def egl(n,ret,*sig):
 fn=getattr(E,n);fn.restype=ret;fn.argtypes=sig;return fn
disp=egl('eglGetDisplay',ptr,ptr)(None);major=i();minor=i();assert egl('eglInitialize',i,ptr,ptr,ptr)(disp,c.byref(major),c.byref(minor))
arr=lambda *a:(i*len(a))(*a)
cfg=ptr();nc=i();assert egl('eglChooseConfig',i,ptr,ptr,ptr,i,ptr)(disp,arr(0x3033,1,0x3040,0x40,0x3024,8,0x3023,8,0x3022,8,0x3025,24,0x3038),c.byref(cfg),1,c.byref(nc)) and nc.value
assert egl('eglBindAPI',i,ui)(0x30a0);s=egl('eglCreatePbufferSurface',ptr,ptr,ptr,ptr)(disp,cfg,arr(0x3057,800,0x3056,500,0x3038));ctx=egl('eglCreateContext',ptr,ptr,ptr,ptr,ptr)(disp,cfg,None,arr(0x3098,3,0x3038));assert egl('eglMakeCurrent',i,ptr,ptr,ptr,ptr)(disp,s,s,ctx)
K=dict(ARRAY_BUFFER=34962,CLAMP_TO_EDGE=33071,COMPILE_STATUS=35713,DEPTH_ATTACHMENT=36096,DEPTH_BUFFER_BIT=256,DEPTH_COMPONENT=6402,DEPTH_COMPONENT24=33190,DEPTH_TEST=2929,DYNAMIC_DRAW=35048,FLOAT=5126,FRAGMENT_SHADER=35632,FRAMEBUFFER=36160,FRAMEBUFFER_COMPLETE=36053,LINEAR=9729,LINEAR_MIPMAP_LINEAR=9987,LINK_STATUS=35714,NEAREST=9728,NONE=0,REPEAT=10497,RGBA=6408,RGBA8=32856,STATIC_DRAW=35044,TEXTURE_2D=3553,TEXTURE_2D_ARRAY=35866,TEXTURE_MAG_FILTER=10240,TEXTURE_MIN_FILTER=10241,TEXTURE_WRAP_S=10242,TEXTURE_WRAP_T=10243,TRIANGLES=4,UNSIGNED_BYTE=5121,UNSIGNED_INT=5125,VERTEX_SHADER=35633)
for j in range(8):K['TEXTURE'+str(j)]=33984+j
ids={};saved={};checks={'shaderCompiles':0,'programLinks':0,'drawCalls':0,'framebuffers':0};V=c.c_void_p
def val(q):
 if q is None:return 0
 if type(q)==str and q.startswith('@'):return ids[q]
 if type(q)==str and q.startswith('$'):return K[q[1:]]
 return q
def ga(n):return getattr(G,'gl'+n[0].upper()+n[1:])
def buf(t,kind='f'):
 if isinstance(t,dict):return gzip.decompress((T/(t['buffer']+'.gz')).read_bytes())
 if isinstance(t,list):return struct.pack('<'+kind*len(t),*t)
 return None
def info(obj,shader):
 out=c.create_string_buffer(4096);(G.glGetShaderInfoLog if shader else G.glGetProgramInfoLog)(obj,4096,None,out);return out.value
def snap(n):
 rgba=(B*(800*500*4))();G.glReadPixels(0,0,800,500,6408,5121,rgba);im=Image.frombytes('RGBA',(800,500),bytes(rgba)).transpose(Image.Transpose.FLIP_TOP_BOTTOM).convert('RGB');im.save(P/(n+'.png'));im.save(P/(n+'.jpg'),quality=90);colors=len(im.getcolors(800*500));assert colors>1,(n,colors);saved[n]={'colors':colors,'sha256':hashlib.sha256(bytes(rgba)).hexdigest()}
G.glGetString.restype=by;print(G.glGetString(7937),G.glGetString(7938))
for j,(n,ret,*ar) in enumerate(cmd):
 a=[val(q) for q in ar]
 if n=='capture':snap(ret);continue
 if n.startswith('create'):
  if n in ('createShader','createProgram'):ids[ret]=ga(n)(*a)
  else:
   nm=n[6:];nm={'VertexArray':'VertexArrays','Framebuffer':'Framebuffers','Buffer':'Buffers','Texture':'Textures'}[nm];q=ui();getattr(G,'glGen'+nm)(1,c.byref(q));ids[ret]=q.value
 elif n=='shaderSource':
  q=by(a[1].encode());G.glShaderSource(a[0],1,c.byref(q),None)
 elif n in ['getProgramParameter','getShaderParameter']:
  parm=i();sh=n=='getShaderParameter';(G.glGetShaderiv if sh else G.glGetProgramiv)(a[0],a[1],c.byref(parm));assert parm.value, (n,info(a[0],sh));checks['shaderCompiles' if sh else 'programLinks']+=1
 elif n=='checkFramebufferStatus':assert G.glCheckFramebufferStatus(*a)==K['FRAMEBUFFER_COMPLETE'];checks['framebuffers']+=1
 elif n=='getUniformLocation':
  G.glGetUniformLocation.restype=i;ids[ret]=G.glGetUniformLocation(a[0],by(a[1].encode()))
 elif n in ('bufferData','bufferSubData'):
  raw=buf(a[1] if n=='bufferData' else a[2]);pa=c.c_char_p(raw) if raw else None
  if n=='bufferData':G.glBufferData(a[0],c.c_ssize_t(len(raw) if raw else 0),pa,a[2])
  else:G.glBufferSubData(a[0],c.c_ssize_t(a[1]),c.c_ssize_t(len(raw) if raw else 0),pa)
 elif n in ('texImage2D','texImage3D'):
  raw=buf(a[-1],'B');ga(n)(*a[:-1],by(raw) if raw else None)
 elif n=='vertexAttribPointer':G.glVertexAttribPointer(*a[:3],B(a[3]),a[4],V(a[5]))
 elif n=='drawBuffers':
  vs=[val(x)for x in a[0]];G.glDrawBuffers(len(vs),(ui*len(vs))(*vs))
 elif n=='uniformMatrix4fv':G.glUniformMatrix4fv(a[0],1,B(a[1]),(f*16)(*a[2]))
 elif n in ('uniform3fv','uniform4fv'):ga(n)(a[0],len(a[1])//int(n[7]),(f*len(a[1]))(*a[1]))
 elif n=='uniform1f':G.glUniform1f(a[0],f(a[1]))
 elif n=='vertexAttrib4f':G.glVertexAttrib4f(a[0],*[f(v) for v in a[1:]])
 elif n=='clearColor':G.glClearColor(*[f(v)for v in a])
 elif n=='depthMask':G.glDepthMask(B(a[0]))
 elif n=='getError':assert G.glGetError()==0
 else:ga(n)(*a)
 if n.startswith('drawArrays'):checks['drawCalls']+=1
 err=G.glGetError()
 assert err==0,(j,n,hex(err))
assert saved['off']['sha256']!=saved['on']['sha256']==saved['repeat']['sha256']
print(json.dumps({'checks':checks,'captures':saved,'commands':len(cmd)},indent=2))

import ctypes as C,re,os,sys
os.environ['EGL_PLATFORM']='surfaceless'
E=C.CDLL('libEGL.so.1');G=C.CDLL('libGLESv2.so.2')
I=C.c_int;U=C.c_uint;P=C.c_void_p;S=C.c_char_p
def bind(lib,name,restype,args):
 f=getattr(lib,name);f.restype=restype;f.argtypes=args;return f
getdisplay=bind(E,'eglGetDisplay',P,[P]);init=bind(E,'eglInitialize',U,[P,C.POINTER(I),C.POINTER(I)]);choose=bind(E,'eglChooseConfig',U,[P,C.POINTER(I),C.POINTER(P),I,C.POINTER(I)]);api=bind(E,'eglBindAPI',U,[U]);ctx=bind(E,'eglCreateContext',P,[P,P,P,C.POINTER(I)]);surf=bind(E,'eglCreatePbufferSurface',P,[P,P,C.POINTER(I)]);current=bind(E,'eglMakeCurrent',U,[P,P,P,P]);d=getdisplay(None);major=I();minor=I();assert init(d,C.byref(major),C.byref(minor));print('EGL',major.value,minor.value)
assert api(0x30A0);attrs=(I*11)(0x3024,8,0x3023,8,0x3022,8,0x3033,1,0x3040,0x40,0x3038);cfg=P();count=I();assert choose(d,attrs,C.byref(cfg),1,C.byref(count)) and count.value;cc=ctx(d,cfg,None,(I*3)(0x3098,3,0x3038));assert cc;ss=surf(d,cfg,(I*5)(0x3057,16,0x3056,16,0x3038));assert ss;assert current(d,ss,ss,cc)
create=bind(G,'glCreateShader',U,[U]);source=bind(G,'glShaderSource',None,[U,I,C.POINTER(S),C.POINTER(I)]);compile=bind(G,'glCompileShader',None,[U]);get=bind(G,'glGetShaderiv',None,[U,U,C.POINTER(I)]);log=bind(G,'glGetShaderInfoLog',None,[U,I,C.POINTER(I),S]);pr=bind(G,'glCreateProgram',U,[]);attach=bind(G,'glAttachShader',None,[U,U]);link=bind(G,'glLinkProgram',None,[U]);pg=bind(G,'glGetProgramiv',None,[U,U,C.POINTER(I)]);plog=bind(G,'glGetProgramInfoLog',None,[U,I,C.POINTER(I),S])
strings=re.findall(r'`(#version 300 es.*?)`',open('/tmp/hackney-gp/game.js').read(),re.S);assert len(strings)==6
for i in range(0,6,2):
 ids=[]
 for j,typ in [(i,0x8B31),(i+1,0x8B30)]:
  src=strings[j].encode(); k=create(typ);s=S(src);source(k,1,C.byref(s),None);compile(k);ok=I();get(k,0x8B81,C.byref(ok));buf=C.create_string_buffer(8192);log(k,8192,None,buf);print('shader',j,'pass' if ok.value else 'FAIL',buf.value.decode());assert ok.value;ids.append(k)
 p=pr();[attach(p,k) for k in ids];link(p);ok=I();pg(p,0x8B82,C.byref(ok));buf=C.create_string_buffer(8192);plog(p,8192,None,buf);print('program',i//2,'pass' if ok.value else 'FAIL',buf.value.decode());assert ok.value

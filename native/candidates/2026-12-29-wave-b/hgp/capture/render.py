import os,sys,ctypes as C,json,base64,subprocess,time,math
from PIL import Image,ImageDraw,ImageFont
os.environ['EGL_PLATFORM']='surfaceless'
os.environ.setdefault('LP_NUM_THREADS','6')
W,H=1920,1080
E=C.CDLL('libEGL.so.1');G=C.CDLL('libGLESv2.so.2');I=C.c_int;U=C.c_uint;P=C.c_void_p;S=C.c_char_p;F=C.c_float;B=C.c_ubyte
def bind(lib,name,restype,args):
 f=getattr(lib,name);f.restype=restype;f.argtypes=args;return f
getdisplay=bind(E,'eglGetDisplay',P,[P]);init=bind(E,'eglInitialize',U,[P,C.POINTER(I),C.POINTER(I)]);choose=bind(E,'eglChooseConfig',U,[P,C.POINTER(I),C.POINTER(P),I,C.POINTER(I)]);api=bind(E,'eglBindAPI',U,[U]);ctx=bind(E,'eglCreateContext',P,[P,P,P,C.POINTER(I)]);surf=bind(E,'eglCreatePbufferSurface',P,[P,P,C.POINTER(I)]);current=bind(E,'eglMakeCurrent',U,[P,P,P,P]);d=getdisplay(None);major=I();minor=I();assert init(d,C.byref(major),C.byref(minor));assert api(0x30A0);attrs=(I*15)(0x3024,8,0x3023,8,0x3022,8,0x3025,24,0x3033,1,0x3040,0x40,0x3032,0,0x3038);cfg=P();n=I();assert choose(d,attrs,C.byref(cfg),1,C.byref(n)) and n.value;cc=ctx(d,cfg,None,(I*3)(0x3098,3,0x3038));assert cc;ss=surf(d,cfg,(I*5)(0x3057,W,0x3056,H,0x3038));assert ss;assert current(d,ss,ss,cc)
def fn(name,rt,*args):return bind(G,'gl'+name,rt,list(args))
gstr=fn('GetString',S,U);print('GL',gstr(0x1F02),gstr(0x1F01),file=sys.stderr)
gen={k:fn('Gen'+k,None,I,C.POINTER(U)) for k in ['Textures','Framebuffers','Buffers','VertexArrays']}
crt={'createShader':fn('CreateShader',U,U),'createProgram':fn('CreateProgram',U)}
ids={};locs={};lookup=lambda v:ids[v] if v is not None else 0
get_shader=fn('GetShaderiv',None,U,U,C.POINTER(I));get_program=fn('GetProgramiv',None,U,U,C.POINTER(I));shader_log=fn('GetShaderInfoLog',None,U,I,C.POINTER(I),S);program_log=fn('GetProgramInfoLog',None,U,I,C.POINTER(I),S)
shader_src=fn('ShaderSource',None,U,I,C.POINTER(S),C.POINTER(I));shader_compile=fn('CompileShader',None,U);program_link=fn('LinkProgram',None,U);attach=fn('AttachShader',None,U,U);get_loc=fn('GetUniformLocation',I,U,S)
get_error=fn('GetError',U);fb_status=fn('CheckFramebufferStatus',U,U)
tex2=fn('TexImage2D',None,U,I,I,I,I,I,U,U,P);tex3=fn('TexImage3D',None,U,I,I,I,I,I,I,U,U,P);buf_data=fn('BufferData',None,U,C.c_ssize_t,P,U)
binds={k:fn(k,None,U,U) for k in ['BindTexture','BindFramebuffer','BindBuffer']}
bindvao=fn('BindVertexArray',None,U);use=fn('UseProgram',None,U);fbtex=fn('FramebufferTexture2D',None,U,U,U,U,I);drawbuffers=fn('DrawBuffers',None,I,C.POINTER(U));attrib=fn('VertexAttribPointer',None,U,I,U,B,I,P)
uniforms={'uniform1f':fn('Uniform1f',None,I,F),'uniform1i':fn('Uniform1i',None,I,I),'uniform3fv':fn('Uniform3fv',None,I,I,C.POINTER(F)),'uniform4fv':fn('Uniform4fv',None,I,I,C.POINTER(F)),'uniformMatrix4fv':fn('UniformMatrix4fv',None,I,I,B,C.POINTER(F))}
simple={}
for name,args in {'TexParameteri':[U,U,I],'GenerateMipmap':[U],'ActiveTexture':[U],'Enable':[U],'Disable':[U],'EnableVertexAttribArray':[U],'DisableVertexAttribArray':[U],'VertexAttribDivisor':[U,U],'VertexAttrib4f':[U,F,F,F,F],'Viewport':[I,I,I,I],'ClearColor':[F,F,F,F],'Clear':[U],'DrawArrays':[U,I,I],'DrawArraysInstanced':[U,I,I,I],'ReadBuffer':[U]}.items():simple[name[0].lower()+name[1:]]=fn(name,None,*args)
def raw(a):return None if a is None else base64.b64decode(a['data'])
def do(c):
 k,*a=c
 if k in simple:simple[k](*a)
 elif k in crt:ids[a[0]]=crt[k](*a[1:])
 elif k.startswith('create'):
  typ={'createTexture':'Textures','createFramebuffer':'Framebuffers','createBuffer':'Buffers','createVertexArray':'VertexArrays'}[k];v=U();gen[typ](1,C.byref(v));ids[a[0]]=v.value
 elif k=='shaderSource':
  s=S(a[1].encode());shader_src(lookup(a[0]),1,C.byref(s),None)
 elif k in ('compileShader','linkProgram'):
  obj=lookup(a[0]);sh=k=='compileShader';(shader_compile if sh else program_link)(obj);ok=I();(get_shader if sh else get_program)(obj,0x8b81 if sh else 0x8b82,C.byref(ok));b=C.create_string_buffer(8192);(shader_log if sh else program_log)(obj,8192,None,b);assert ok.value,b.value
 elif k=='attachShader':attach(*map(lookup,a))
 elif k=='getUniformLocation':locs[a[0]]=get_loc(lookup(a[1]),a[2].encode())
 elif k in uniforms:
  if k=='uniformMatrix4fv':
   b=raw(a[2]);v=(F*(len(b)//4)).from_buffer_copy(b);uniforms[k](locs[a[0]],len(v)//16,a[1],v)
  elif k.endswith('fv'):
   b=a[1];v=(F*len(b))(*b);uniforms[k](locs[a[0]],len(b)//int(k[7]),v)
  else:uniforms[k](locs[a[0]],a[1])
 elif k in ('bindTexture','bindFramebuffer','bindBuffer'):binds[k[0].upper()+k[1:]](a[0],lookup(a[1]))
 elif k=='bindVertexArray':bindvao(lookup(a[0]))
 elif k=='useProgram':use(lookup(a[0]))
 elif k=='texImage2D':tex2(*a[:-1],raw(a[-1]))
 elif k=='texImage3D':tex3(*a[:-1],raw(a[-1]))
 elif k=='bufferData':
  b=raw(a[1]);buf_data(a[0],len(b),b,a[2])
 elif k=='framebufferTexture2D':fbtex(*a[:3],lookup(a[3]),a[4])
 elif k=='drawBuffers':drawbuffers(len(a[0]),(U*len(a[0]))(*a[0]))
 elif k=='vertexAttribPointer':attrib(*a)
 else:raise Exception(c[:2])
read=fn('ReadPixels',None,I,I,I,I,U,U,P);pack=fn('PixelStorei',None,U,I);pack(0x0D05,1);buf=C.create_string_buffer(W*H*4)
fontpath='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf';fontbold='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf';fonts={}
def ft(size,bold=False):
 k=(size,bold)
 if k not in fonts:fonts[k]=ImageFont.truetype(fontbold if bold else fontpath,size)
 return fonts[k]
def fmt(t):
 return f'{int(t//3600):02}:{int(t//60)%60:02}:{int(t)%60:02}'
def overlay(im,s,track,final=False):
 dr=ImageDraw.Draw(im,'RGBA');cars=s['cars'];p=next(c for c in cars if c['id']==1);leader=cars[0]
 def rect(x,y,w,h,c=(11,18,29,235)):dr.rounded_rectangle((x,y,x+w,y+h),radius=8,fill=c)
 def txt(x,y,t,size=22,col='#e9eef6',bold=False):dr.text((x,y),str(t),font=ft(size,bold),fill=col)
 rect(24,20,680,80);txt(44,28,'TEEF / HACKNEY GRAND PRIX',32,bold=True);txt(45,69,'2026  ·  1080P  ·  LUMINAR BAKE ACTIVE',17,'#93acba')
 rect(1420,20,476,80);f=s['phase'] if s['phase']!='RACE' else s['flag'];col={'GREEN':'#64e3b0','YELLOW':'#ffda65','SC':'#ffda65','VSC':'#ffda65','RED':'#ff646a','DONE':'#ffffff','LIGHTS':'#ff646a'}.get(f,'#ffffff');txt(1436,30,('CHEQUERED' if f=='DONE' else f),27,col,True);txt(1665,30,fmt(s['t']),31,bold=True);txt(1437,66,f'LEADER LAP {min(67,leader["lap"]+1):02}/67  ·  {s["totalStops"]} STOPS',17,'#c6d9e4')
 rect(24,124,332,510);txt(45,140,'RACE ORDER',21,'#85cbe2',True);txt(45,172,'LAP / TYRE / PENALTY',15,'#8c9aab')
 pos=next(i for i,c in enumerate(cars,1) if c['id']==1)
 for i,c in enumerate(cars[:10]):
  y=203+i*39
  if c['id']==1: dr.rounded_rectangle((35,y-2,345,y+33),radius=4,fill=(38,91,91,235))
  txt(45,y,f'{i+1:02}',21,bold=True);txt(89,y,c['name'],21,bold=c['id']==1);txt(191,y,f'{c["lap"]:02}L {c["tyre"]}'+(f' +{c["penalty"]}s' if c['penalty'] else ''),19,'#e4cc83')
 rect(24,650,332,100);txt(44,660,f'POSITION {pos:02} / 22',22,'#c7e9f6',True);txt(44,694,f'PLAYER LAP {min(67,p["lap"]+1):02} / 67',21)
 rect(1500,124,396,325);txt(1518,140,'CIRCUIT MAP',21,'#85cbe2',True)
 xs=[x[0] for x in track];zs=[x[1] for x in track];scale=min(342/(max(xs)-min(xs)),238/(max(zs)-min(zs)));cx=(max(xs)+min(xs))/2;cz=(max(zs)+min(zs))/2
 def xy(x,z):return (1698+(x-cx)*scale,310+(z-cz)*scale)
 pts=[xy(*v) for v in track];dr.line(pts,fill=(67,83,103,255),width=11,joint='curve');dr.line(pts,fill=(216,231,241,255),width=3)
 for c in cars:
  x,y=xy(c['x'],c['z']);r=6 if c['id']==1 else 3;dr.ellipse((x-r,y-r,x+r,y+r),fill='#50e4b9' if c['id']==1 else '#ff956d')
 rect(1210,780,686,269);txt(1228,795,'RACE CONTROL / STEWARDS',20,'#85cbe2',True)
 for i,e in enumerate(reversed(s['events'])):
  msg=e['msg'].replace('·','/').replace('•','/')
  txt(1228,830+i*40,fmt(e['t'])+' '+('#'+str(e['car'])+' ' if e['car'] else '')+msg[:64],16)
 rect(24,878,1060,172);txt(44,890,'SPEED',18,'#a1b8c6');txt(44,916,str(round(p['vel']*3.6)).zfill(3),65,'#ffffff',True);txt(202,953,'KM/H',19)
 txt(317,898,'TYRE / WEAR',18,'#a1b8c6');txt(317,928,f'{p["tyre"]} / {p["wear"]*100:.0f}%',35,bold=True);txt(317,979,f'{p["fuel"]:.1f} kg fuel',20)
 txt(565,898,'PIT / PENALTIES',18,'#a1b8c6');txt(565,930,p['pit'] if p['pit']!='NONE' else 'ON TRACK',33,'#ffd875' if p['pit']!='NONE' else '#e9eef6',True);txt(565,980,f'{p["stops"]} stops · {p["penalty"]}s pending · {p["served"]}s served',18)
 txt(25,856,f'{s.get("rate",32)}× RACE TIME  /  CONTINUOUS SIMULATION  /  OFFSCREEN GLES REPLAY',17,'#c5d8e3',True)
 if final:
  rect(566,175,788,700,(9,16,26,245));txt(596,193,'FINAL CLASSIFICATION',37,bold=True);txt(596,245,f'{s["winnerLaps"]} winner laps · {s["totalStops"]} stops · {fmt(s["t"])} elapsed',23,'#ace7d6')
  for i,c in enumerate(cars):
   y=290+i*25
   txt(597,y,f'{i+1:02}   {c["name"]:<8}',18,bold=i==0);txt(900,y,f'{c["lap"]:02} L     {c["stops"]} STOP    '+('DSQ' if c['dsq'] else 'CL' if c['classified'] else 'NC'),18)
 return im
fps=int(os.environ.get('FPS','15'));out=os.environ.get('OUTPUT','/tmp/hgp-capture/test.mp4')
import gzip
trace=gzip.open('/tmp/hgp-capture/frame-trace.jsonl.gz','wt')
enc=None;count=0;last=None;start=time.monotonic();track=None;test=os.environ.get('TEST','0')=='1'
for line in sys.stdin:
 v=json.loads(line);typ=v['type']
 if typ=='init':
  for cmd in v['commands']:do(cmd)
  error=get_error();assert error==0,hex(error);track=v['track'];print('Initialized',v['qa'],file=sys.stderr)
  enc=subprocess.Popen(['ffmpeg','-nostdin','-hide_banner','-loglevel','error','-y','-f','rawvideo','-pixel_format','rgb24','-video_size','1920x1080','-framerate',str(fps),'-i','pipe:0','-an','-c:v','libx264','-threads','2','-preset','veryfast','-pix_fmt','yuv420p','-b:v','680k','-maxrate','800k','-bufsize','1600k','-g','60','-movflags','+faststart',out],stdin=subprocess.PIPE)
 elif typ=='frame':
  st=time.monotonic()
  state=v['state'];trace.write(json.dumps({'i':v['i'],'t':state['t'],'phase':state['phase'],'flag':state['flag'],'speedup':state.get('rate'),'laps':state['cars'][0]['lap'],'totalStops':state['totalStops'],'playerPit':next(c['pit'] for c in state['cars'] if c['id']==1),'camera':v['camera']},separators=(',',':'))+'\n')
  for cmd in v['commands']:do(cmd)
  error=get_error();assert error==0,(v['i'],hex(error));read(0,0,W,H,0x1908,0x1401,buf);assert get_error()==0
  im=Image.frombytes('RGBA',(W,H),buf.raw).transpose(Image.Transpose.FLIP_TOP_BOTTOM).convert('RGB')
  overlay(im,v['state'],track,v['state']['phase']=='DONE');last=im
  if count==0 or (test and count==2) or (not test and count in [120,240,750,1500,2500]):im.save('/tmp/hgp-capture/preview'+str(count)+'.jpg',quality=88)
  enc.stdin.write(im.tobytes());count+=1
  if count%25==0 or test:print('frame',count,'sim',v['state']['t'],'lap',v['state']['cars'][0]['lap'],'wall',round(time.monotonic()-start,2),'last',round(time.monotonic()-st,2),file=sys.stderr,flush=True)
 elif typ=='end':
  with open('/tmp/hgp-capture/race-proof.json','w') as fp:json.dump(v,fp,separators=(',',':'))
  if last is not None:
   b=last.tobytes()
   for i in range(fps*5):enc.stdin.write(b)
  break
if enc:
 enc.stdin.close();assert enc.wait()==0
trace.close()
print('FRAMES',count,'WALL',time.monotonic()-start,file=sys.stderr)

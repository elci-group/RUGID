from pxr import Usd,UsdGeom,UsdShade,Gf
import math,struct,zlib,json,hashlib,pathlib
D=pathlib.Path('input')
r=json.loads(pathlib.Path('vehicle-export.json').read_text())
def cook(name,paths):
 tris=[];piv={};pts=[]
 for file in paths:
  st=Usd.Stage.Open(str(D/file));scale=UsdGeom.GetStageMetersPerUnit(st);cache=UsdGeom.XformCache()
  for prim in st.Traverse():
   if not prim.IsA(UsdGeom.Mesh):continue
   m=UsdGeom.Mesh(prim);path=str(prim.GetPath());n=path.lower()
   tr=cache.GetLocalToWorldTransform(prim);vs=[tuple(tr.Transform(Gf.Vec3d(*p))*scale)for p in m.GetPointsAttr().Get()]
   if not vs:continue
   print(name,path,len(vs),'worldbounds',[(round(min(v[k]for v in vs),3),round(max(v[k]for v in vs),3))for k in range(3)],flush=True)
   # Actual source named proportion/geometry only; missing MDL textures treated as traffic-grade colours.
   mt=str(UsdShade.MaterialBindingAPI(prim).GetDirectBindingRel().GetTargets()).lower()
   nm=n+' '+mt;role=78;col=(155,31,26)if name=='Bus' else (61,120,145)
   lamp=wheel=0
   if 'wheel_' in n:
    role=80;col=(34,35,37);wheel=(1 if 'front' in n else 2)+(2 if 'right' in n else 0)
   elif any(x in nm for x in ['glasslight','glass_light','lamp','headlight','taillight','head_light','tail_light','optic']):role=86;col=(211,213,208)
   elif 'glass' in nm:role=79;col=(53,68,82)
   elif 'license' in nm:role=81;col=(212,203,175)
   elif 'interior' in nm or 'vehicle_base' in nm or 'details' in nm or 'black' in nm:role=81;col=(42,44,45)
   elif 'aluminium' in nm or 'aluminum' in nm:role=82;col=(151,158,163)
   elif 'white' in nm:role=82;col=(212,212,206)
   if '/lights/' in n:
    role=86
    if 'brake' in n or 'back_' in n:lamp=4;col=(170,22,16)
    elif 'blinker' in n:lamp=6+(1 if 'left' in n else 0);col=(213,139,30)
    elif 'reverse' in n:lamp=8;col=(200,200,200)
    else:lamp=2;col=(211,213,208)
   counts=m.GetFaceVertexCountsAttr().Get();indices=m.GetFaceVertexIndicesAttr().Get();uv=UsdGeom.PrimvarsAPI(prim).GetPrimvar('st')
   uvv=uv.ComputeFlattened() if uv and uv.HasValue() else None;interp=uv.GetInterpolation()if uvv else ''
   off=0
   for n in counts:
    for j in range(1,n-1):
     ii=[off,off+j,off+j+1];ps=[vs[indices[k]]for k in ii]
     if any(not math.isfinite(c)for v in ps for c in v):continue
     tex=[]
     if uvv:
      for k in ii:
       u=uvv[k] if interp=='faceVarying' else uvv[indices[k]] if interp in ('vertex','varying') else (0,0);tex.append(tuple(u)[:2])
     else:tex=[(v[0],v[2]) for v in ps]
     if lamp in (2,4,8):l=lamp+(1 if sum(v[1]for v in ps)>0 else 0)
     else:l=lamp
     tris.append((role,col,wheel,l,ps,tex))
    off+=n
   pts+=vs
 a=[min(v[k]for v in pts)for k in range(3)];b=[max(v[k]for v in pts)for k in range(3)];dims=[b[k]-a[k]for k in range(3)];print(name,'dims',dims,flush=True)
 # Preserve model source scale, no OEM exactness. Bus body source reported a larger than ordinary shell.
 # Uniform rescale to documented game midibus bounding envelope 7 m length when source stage world length >9 m.
 coef=7.0/dims[0]if name=='Bus'and dims[0]>9 else 1.
 cx=(a[0]+b[0])/2;cy=(a[1]+b[1])/2;floor=a[2]
 def cv(p):return ((p[0]-cx)*coef,(p[2]-floor)*coef,(p[1]-cy)*coef)
 raw=[];tagged=[[]for k in range(4)]
 for role,col,wheel,l,ps,uv in tris:
  ps=[cv(p)for p in ps]
  if wheel:tagged[wheel-1]+=ps
  raw.append(struct.pack('<8B15f',role,*col,wheel,l,0,0,*[v for i in range(3)for v in (*ps[i],*uv[i])]))
 raw=b''.join(raw);pathlib.Path(name+'.meshz').write_bytes(struct.pack('<8sIII',b'VFLEET1\0',len(tris),len(raw),zlib.crc32(raw))+zlib.compress(raw,5))
 groups=[]
 for vs in tagged:
  if vs:
   a1=[min(p[k]for p in vs)for k in range(3)];b1=[max(p[k]for p in vs)for k in range(3)];groups.append([(x+y)/2 for x,y in zip(a1,b1)]+[(b1[1]-a1[1])/2,len(vs)//3])
  else:groups.append([0,0,0,0,0])
 r.append(dict(name=name,source=';'.join(paths),source_sha256=hashlib.sha256(b''.join((D/x).read_bytes()for x in paths)).hexdigest(),triangles=len(tris),dims=[x*coef for x in dims],axis=0,forward_sign=1,wheel_groups=groups,roles={},uniform_display_scale=coef,quality='source geometry only, material palette proxy'))
cook('Bus',['SK_Mitsubishi_FusoRosa.usd','SM_Lights_FusoRosa.usd','SM_glass_Ext_2_FusoRosa.usd','SM_glass_ext_1_FusoRosa.usd'])
cook('CityBike',['LeisureBikeRig.usd'])
pathlib.Path('vehicle-export.json').write_text(json.dumps(r,indent=2))

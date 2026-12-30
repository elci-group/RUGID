"""Opt-in external organ-specific hawthorn material proxy pages 71..77; preserves prior 71 pages."""
import struct,zlib,math,json,hashlib,os
from pathlib import Path
D=Path(__file__).resolve().parent;k=2*math.pi
roles={71:('older bark longitudinal striae and irregular ridges',.74,.14),72:('young woody twig and smooth spine cuticle',.55,.075),73:('glabrous glossy adaxial leaf microcell relief',.37,.055),74:('pale abaxial leaf relief and fine veins',.58,.075),75:('petiole and pedicel longitudinal fibre proxy',.53,.055),76:('dark red haw pome smooth cuticle pore proxy',.21,.035),77:('dry persistent calyx relief',.68,.12)}
def relief(id,u,v):
 s=math.sin;c=math.cos
 if id==71:return .66*c(k*(7*u+.25*s(k*2*v)))+.34*c(k*(17*u-2*v))
 if id==72:return .63*c(k*(4*u+.09*s(k*v)))+.37*c(k*(9*u-2*v))
 if id==73:return .50*c(k*(6*u+3*v))+.35*c(k*(6*u-3*v))+.15*c(k*(13*u+11*v))
 if id==74:return .55*c(k*(4*u+2*v))+.30*c(k*(4*u-2*v))+.15*c(k*(12*u+7*v))
 if id==75:return .69*c(k*(6*u+.12*s(k*2*v)))+.31*c(k*(12*u+v))
 if id==76:return .63*c(k*(3*u+2*v))+.37*c(k*(7*u-4*v))
 return .52*c(k*(8*u+3*v))+.48*c(k*(13*u-5*v))
def bank():
 raw=(Path(os.environ.get('SOL_ROOT','/tmp/sol-merge-1515'))/'source-assets/native-bank.bin').read_bytes();magic,sz,count,crc,nb,lo,hi=struct.unpack('<8sIIIIQQ',raw[:40]);assert (sz,count)==(64,78) and zlib.crc32(raw[40:])==crc;data=bytearray(raw[40:]);qa={}
 for id,(pattern,rough,slope) in roles.items():
  tile=bytearray();h=.5/sz
  for y in range(sz):
   for x in range(sz):
    u=x/sz;v=y/sz;z=relief(id,u,v);dx=(relief(id,u+h,v)-relief(id,u-h,v))/(2*h*60);dy=(relief(id,u,v+h)-relief(id,u,v-h))/(2*h*60)
    tile.extend([round(128-127*slope*dx),round(128-127*slope*dy),round(255*(rough+.025*z)),round(251-6*max(0,-z))])
  data[id*16384:(id+1)*16384]=tile;qa[str(id)]={'sha256':hashlib.sha256(tile).hexdigest(),'surface':pattern,'rgba_ranges':[[min(tile[c::4]),max(tile[c::4])] for c in range(4)]}
 assert data[:71*16384]==raw[40:40+71*16384];out=struct.pack('<8sIIIIQQ',magic,sz,count,zlib.crc32(data),len(data),lo,hi)+data
 json.dump({'isolated_roles':qa,'unchanged_prior_pages':71,'source_sha256':hashlib.sha256(raw).hexdigest(),'output_sha256':hashlib.sha256(out).hexdigest(),'material_scope':'Role-specific periodic external relief, roughness and AO proxies. Independent upper and lower leaf faces. No measured BRDF, transmission or histology.'},open(D/'bank-qa.json','w'),indent=2)
 (D/'hawthorn-roles71-77.rgba8').write_bytes(data[71*16384:])
 return out
if __name__=='__main__':bank()

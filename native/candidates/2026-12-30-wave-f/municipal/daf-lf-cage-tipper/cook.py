import struct,zlib,math,json,hashlib
from pathlib import Path
D=Path(__file__).resolve().parent
def bank():
 src=Path('/tmp/f1-wave05-root/exactdeps/field-maple-isolated-texmat.bin');raw=src.read_bytes();magic,sz,count,crc,nb,lo,hi=struct.unpack('<8sIIIIQQ',raw[:40]);assert (sz,count)==(64,78) and zlib.crc32(raw[40:])==crc
 roles={71:(.22,.014),72:(.36,.034),73:(.83,.085),74:(.34,.047),75:(.59,.075),76:(.09,.004),77:(.24,.018)};data=bytearray(raw[40:]);qa={}
 for id,(rough,bump) in roles.items():
  t=bytearray()
  for y in range(sz):
   for x in range(sz):
    u=x/sz;v=y/sz;dx=math.sin(2*math.pi*(5*u+3*v))*.55+math.sin(2*math.pi*(13*u-7*v))*.45;dy=math.cos(2*math.pi*(3*u-8*v))*.55+math.cos(2*math.pi*(9*u+11*v))*.45
    if id in (73,74):dy=.4*dy+.6*math.sin(2*math.pi*(v+u*.5));dx*=.65
    t.extend([round(128+127*bump*dx),round(128+127*bump*dy),round(255*rough),round(253-5*abs(dx*dy))])
  data[id*16384:(id+1)*16384]=t;qa[str(id)]=hashlib.sha256(t).hexdigest()
 assert data[:71*16384]==raw[40:40+71*16384];out=struct.pack('<8sIIIIQQ',magic,sz,count,zlib.crc32(data),len(data),lo,hi)+data
 json.dump({'isolated_roles':qa,'unchanged_prior_pages':71,'source_sha256':hashlib.sha256(raw).hexdigest(),'output_sha256':hashlib.sha256(out).hexdigest(),'material_scope':'DAF LF comparator isolated seven surface response proxies, not calibrated transparent glass or spectral transport'},open(D/'bank-qa.json','w'),indent=2)
 return out
if __name__=='__main__':(D/'dock-texmat.bin').write_bytes(bank())

"""Exercise actual FleetMesh::load against independently repacked temporary test fixtures."""
from pathlib import Path
import tempfile,subprocess,os,zlib,struct
R=Path(__file__).resolve().parents[1];pack=struct.Struct('<8sIII')
m=(R/'native/JeepWrangler.meshz').read_bytes();p=(R/'native/JeepWrangler.paint').read_bytes();raw=zlib.decompress(m[20:]);mask=p[20:]
H=lambda b:zlib.crc32(b)&0xffffffff
def bundle(b,ma):return pack.pack(b'VFLEET1',len(b)//68,len(b),H(b))+zlib.compress(b),pack.pack(b'VPAINT1',len(ma),H(b),H(ma))+ma
m1,p1=bundle(bytes([raw[0]])+bytes([raw[1]^1])+raw[2:],mask)
m2,p2=bundle(raw[:-68],mask[:-1]);mod=bytearray(mask);ix=mod.index(1);mod[ix]=3;m3,p3=bundle(raw,mod)
cases=[('exact',m,p,'JeepWrangler',True),('renamed-valid-source',m,p,'OtherDonor',True),('repacked-altered-rgb',m1,p1,'JeepWrangler',False),('repacked-shorter',m2,p2,'JeepWrangler',False),('repacked-changed-eligible-paint',m3,p3,'JeepWrangler',False),('truncated',m[:-53],p,'JeepWrangler',False)]
for lab,geo,paint,name,expected in cases:
 with tempfile.TemporaryDirectory(prefix='jp-source-gate-') as t:
  q=Path(t);(q/(name+'.meshz')).write_bytes(geo);(q/(name+'.paint')).write_bytes(paint);env=os.environ|dict(JEEP_CHECK_LOAD=str(int(expected)),JEEP_FIXTURE_NAME=name,TEEF_VEHICLE_PAINT_MASKS=t);z=subprocess.run([str(R/'native/probe-glass')],cwd=t,env=env,capture_output=True,text=True,check=True);print(lab,z.stdout.strip())

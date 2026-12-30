"""Exercise actual FleetMesh::load against independently repacked temporary test fixtures."""
from pathlib import Path
import tempfile,subprocess,os,zlib,struct
R=Path(__file__).resolve().parents[1];pack=struct.Struct('<8sIII')
m=(R/'native/Sprinter.meshz').read_bytes();p=(R/'native/Sprinter.paint').read_bytes();raw=zlib.decompress(m[20:]);mask=p[20:]
H=lambda b:zlib.crc32(b)&0xffffffff
def bundle(b,ma):return pack.pack(b'VFLEET1',len(b)//68,len(b),H(b))+zlib.compress(b),pack.pack(b'VPAINT1',len(ma),H(b),H(ma))+ma
m1,p1=bundle(bytes([raw[0]])+bytes([raw[1]^1])+raw[2:],mask)
m2,p2=bundle(raw[:-68],mask[:-1]);mod=bytearray(mask);ix=mod.index(1);mod[ix]=3;m3,p3=bundle(raw,mod)
cases=[('exact',m,p,'Sprinter',True),('renamed-valid-source',m,p,'OtherDonor',True),('repacked-altered-rgb',m1,p1,'Sprinter',False),('repacked-shorter',m2,p2,'Sprinter',False),('repacked-changed-eligible-paint',m3,p3,'Sprinter',False),('truncated',m[:-53],p,'Sprinter',False)]
for lab,geo,paint,name,expected in cases:
 with tempfile.TemporaryDirectory(prefix='jp-source-gate-') as t:
  q=Path(t);(q/(name+'.meshz')).write_bytes(geo);(q/(name+'.paint')).write_bytes(paint);env=os.environ|dict(SPRINTER_CHECK_LOAD=str(int(expected)),SPRINTER_FIXTURE_NAME=name,TEEF_VEHICLE_PAINT_MASKS=t);z=subprocess.run([str(R/'native/probe-glass')],cwd=t,env=env,capture_output=True,text=True,check=True);print(lab,z.stdout.strip())

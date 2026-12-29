import struct
from osgeo import gdal
from pathlib import Path
p=Path('/tmp/kingsland-retail/dtm.tif');d=gdal.Open(str(p));a=d.ReadAsArray();gt=d.GetGeoTransform();assert gt==(533520.,1.,0.,185030.,0.,-1.);buf=bytearray();cnt=0
for n in range(184900,185010):
 for e in range(533520,533630):
  # Canonical DTM centre samples. Rendering role is neutral; no road classification asserted.
  def v(i,j):
   h=float(a[185030-j-1,i-533520]);return(i+.5-536576,h,186112-j-.5,float(i-533520),float(j-184900))
  x,y,z,w=v(e,n),v(e+1,n),v(e+1,n+1),v(e,n+1)
  for t in [(x,y,z),(x,z,w)]:buf.extend(struct.pack('<4B15f',70,98,97,91,*sum((list(q) for q in t),[])));cnt+=1
Path('ea-ground.wltri').write_bytes(struct.pack('<8sI',b'WLTRI01\0',cnt)+buf);print(cnt)

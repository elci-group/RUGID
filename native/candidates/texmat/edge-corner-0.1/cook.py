import numpy as np,struct,zlib,hashlib,json,pathlib
p=pathlib.Path('/tmp/bmw-e82-1531/old/vehicle-texmat.bin'); raw=p.read_bytes()
expect='b17afa2c9147be3d3ef56c4937c7df39a036374683afdfcfaa98f758bb484056'
assert hashlib.sha256(raw).hexdigest()==expect
sz,n,crc,count,lo,hi=struct.unpack('<IIIIQQ',raw[8:40]); assert (sz,n)==(64,85) and zlib.crc32(raw[40:])==crc
a=bytearray(raw[40:]);x,y=np.meshgrid(np.arange(64)/64,np.arange(64)/64)
data={}
for pg,name,r,amp,ao in [(77,'fired brick authored roughness',.76,.17,.96),(78,'mortar authored granular finish',.88,.11,.92),(79,'brushed stainless authored anisotropy proxy',.19,.018,.99)]:
    if pg==79:
        nx=amp*np.sin(2*np.pi*28*x+.22*np.sin(2*np.pi*2*y));ny=amp*.16*np.sin(2*np.pi*4*y)
    else:
        h=2*np.pi*(5*x+3*y+.2*np.sin(2*np.pi*(7*x-4*y)))
        nx=amp*(.65*np.sin(h)+.35*np.sin(2*np.pi*(13*x-11*y)))
        ny=amp*(.54*np.cos(h)+.46*np.sin(2*np.pi*(17*y+9*x)))
    nr=np.full_like(x,r);oc=np.full_like(x,ao)
    if pg!=79: nr+=.035*np.sin(2*np.pi*(3*x+5*y));oc-=.025*(np.sin(h)**2)
    page=np.stack([128+127*nx,128+127*ny,nr*255,oc*255],axis=2).round().clip(0,255).astype('uint8').tobytes()
    a[pg*16384:(pg+1)*16384]=page
    data[str(pg)]={'role':name,'roughness_proxy':r,'normal_amplitude_proxy':amp,'sha256':hashlib.sha256(page).hexdigest()}
for i in range(n):
    if i not in (77,78,79):assert a[i*16384:(i+1)*16384]==raw[40+i*16384:40+(i+1)*16384]
out=struct.pack('<8sIIIIQQ',b'TXMAT1\0\0',64,85,zlib.crc32(a),len(a),lo,hi)+a
pathlib.Path('isolated-edge-texmat.bin').write_bytes(out)
pathlib.Path('cook-receipt.json').write_text(json.dumps({'bank_sha256':hashlib.sha256(out).hexdigest(),'source_sha256':expect,'unchanged_pages':82,'authored_not_measured':True,'pages':data},indent=2)+'\n')
# Include only three new pages in delivery; cooker reconstructs full isolated bank.
pathlib.Path('edge-pages.bin').write_bytes(bytes(a[77*16384:80*16384]))

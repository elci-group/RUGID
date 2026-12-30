from pathlib import Path
import hashlib,zipfile,zlib,struct,json,sys
D=Path(__file__).parent;z=Path(sys.argv[1])
with zipfile.ZipFile(z) as f:
 b=f.read('rush-texmat.bin');q=json.loads(f.read('bank-qa.json'))
assert hashlib.sha256(b).hexdigest()==q['output_sha256']
magic,size,count,crc,nb,lo,hi=struct.unpack('<8sIIIIQQ',b[:40]);assert magic==b'TXMAT1\0\0' and size==64 and count==78 and zlib.crc32(b[40:])==crc
pixels=b[40+71*16384:40+78*16384]
for i in range(7):assert hashlib.sha256(pixels[i*16384:(i+1)*16384]).hexdigest()==q['isolated_roles'][str(71+i)]
h=14695981039346656037
for x in pixels:h=((h^x)*1099511628211)&0xffffffffffffffff
crc=zlib.crc32(pixels)
data=struct.pack('<8sIIQII',b'CRTX001\0',64,7,h,crc,len(pixels))+pixels
(D/'ClubRush.pages').write_bytes(data)
(D/'pages.json').write_text(json.dumps({'prior_bank_sha256':q['output_sha256'],'exact_page_hashes':q['isolated_roles'],'page_payload_crc32':crc,'page_payload_fnv64':h,'private_bank_sha256':hashlib.sha256(data).hexdigest(),'base_bytes':len(pixels),'resident_mip_bytes':7*4*sum((64>>m)**2 for m in range(7))},indent=2))

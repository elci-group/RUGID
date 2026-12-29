import math,struct,zlib,hashlib,json,sys
from pathlib import Path
R=Path(sys.argv[1]);out=Path(sys.argv[2])
source=Path('/tmp/dce-v6e-pilot-0620/combined-bank.bin')
raw=source.read_bytes();magic,size,num,crc,nb,low,high=struct.unpack('<8sIIIIQQ',raw[:40]);assert num==120 and size==64 and crc==zlib.crc32(raw[40:])
# original periodic longitudinal broken fissure/diamond pattern, physical material test proxy.
def pattern(u,v):
 a=math.tau*u;b=math.tau*v
 q=7*a+.38*math.sin(2*b+a)+.25*math.cos(5*b-2*a)
 r=9*a-3*b+.4*math.sin(b+3*a)
 fiss=(.65*math.exp(-((math.sin(q)/.15)**2))+.35*math.exp(-((math.sin(r)/.12)**2)))
 mote=.50+.22*math.sin(11*a+4*b)*math.cos(3*a-7*b)+.17*math.sin(13*b+5*a)+.11*math.cos(17*a-9*b)
 h=.0025*(.32*math.sin(q)+.16*math.cos(2*q)-.53*fiss+.14*mote)
 depth=max(0,min(1,.68*fiss+.18*(1-mote)))
 col=[max(0,min(255,round(c*(.82+.30*mote)*(1-.62*depth))))for c in (146,138,125)]
 return h,col,depth
buf=bytearray();rgb=bytearray();g=.5/64;repeat=.43
for y in range(64):
 for x in range(64):
  u=(x+.5)/64;v=(y+.5)/64;h,col,depth=pattern(u,v);dx=(pattern(u+g,v)[0]-pattern(u-g,v)[0])/(2*g*repeat);dy=(pattern(u,v+g)[0]-pattern(u,v-g)[0])/(2*g*repeat);l=math.sqrt(1+dx*dx+dy*dy)
  buf.extend((round(127.5-127*dx/l),round(127.5-127*dy/l),round((.84+.1*depth)*255),round((1-.16*depth)*255)));rgb.extend(col)
body=raw[40:]+buf;bank=R/'combined-basal.bin';bank.write_bytes(struct.pack('<8sIIIIQQ',magic,size,121,zlib.crc32(body),len(body),low,high|(1<<56))+body)
# exactly preserve original bank payload and mask all prior pages
assert bank.read_bytes()[40:40+nb]==raw[40:];(R/'basal.rgb').write_bytes(rgb)
sha=lambda b:hashlib.sha256(b).hexdigest()
(out/'basal-material-receipt.json').write_text(json.dumps({'source_bank_sha256':sha(raw),'new_bank_sha256':sha(bank.read_bytes()),'existing_120_pages_exact':True,'new_page':120,'new_page_sha256':sha(buf),'basal_rgb_sha256':sha(rgb),'repeat_m':repeat,'pattern':'original procedural longitudinal dark fissures and ruptured diamond family; unmeasured physical coefficients','primary_reference':'https://cdn.forestresearch.gov.uk/1985/03/fcbk020_2ed.pdf#page=21','species_support':'https://www.woodlandtrust.org.uk/trees-woods-and-wildlife/british-trees/a-z-of-british-trees/silver-birch','source_photos_not_used':True},indent=2))

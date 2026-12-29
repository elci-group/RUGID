import csv,json,hashlib,struct,zlib,math
from html.parser import HTMLParser
from pathlib import Path
class T(HTMLParser):
 def __init__(self):super().__init__();self.rows=[];self.row=None;self.cell=None
 def handle_starttag(self,tag,attr):
  if tag=='tr':self.row=[]
  if tag in ('td','th') and self.row is not None:self.cell=[]
 def handle_data(self,data):
  if self.cell is not None:self.cell.append(data)
 def handle_endtag(self,tag):
  if tag in ('td','th') and self.cell is not None:self.row.append(''.join(self.cell).strip());self.cell=None
  if tag=='tr' and self.row is not None:self.rows.append(self.row);self.row=None
raw=Path('source.html').read_bytes();t=T();t.feed(raw.decode());rows=[r for r in t.rows if len(r)==5 and r[0].isdigit()]
assert len(rows)==118 and [int(r[0]) for r in rows]==list(range(1,119))
groups={}
for p,seq in enumerate([[1]+[None]*16+[2],[3,4]+[None]*10+list(range(5,11)),[11,12]+[None]*10+list(range(13,19)),list(range(19,37)),list(range(37,55)),[55,56,None]+list(range(72,87)),[87,88,None]+list(range(104,119))],1):
 assert len(seq)==18
 for g,z in enumerate(seq,1):
  if z is not None:groups[z]=(p,g,g-1,p-1)
for p,begin,y in [(6,57,7),(7,89,8)]:
 for x,z in enumerate(range(begin,begin+15),2):groups[z]=(p,None,x,y)
assert len(groups)==118 and len(set((v[2],v[3]) for v in groups.values()))==118
palette={'alkali':[200,109,86],'alkaline':[216,164,87],'transition':[82,150,194],'post-transition':[85,176,157],'metalloid':[156,165,92],'nonmetal':[105,179,112],'halogen':[112,176,189],'noble':[157,128,205],'lanthanoid':[193,128,170],'actinoid':[165,114,140]}
non={1,6,7,8,15,16,34};met={5,14,32,33,51,52}
data=[]
for rid,symbol,name,weight,notes in rows:
 z=int(rid);p,g,x,y=groups[z]
 if 57<=z<=71:cat='lanthanoid'
 elif 89<=z<=103:cat='actinoid'
 elif g==18:cat='noble'
 elif g==17:cat='halogen'
 elif z in non:cat='nonmetal'
 elif z in met:cat='metalloid'
 elif g==1:cat='alkali'
 elif g==2:cat='alkaline'
 elif 3<=g<=12:cat='transition'
 else:cat='post-transition'
 # Categories and palettes are illustrative art labels, not measured physical appearance.
 color=palette[cat]
 val=None if weight in ('—','-','') else float(weight.split('±')[0].strip().replace(' ',''))
 data.append(dict(z=z,symbol=symbol,name=name,period=p,group=g,display_col=x,display_row=y,family_art=cat,abridged_standard_weight=val,weight_display=weight,weight_notes=notes,color=color,asset_id=f'ATOM-{z:03d}'))
assert len(set(x['symbol'] for x in data))==118
Path('elements.json').write_text(json.dumps(data,indent=2)+'\n')
with open('elements.csv','w') as f:
 keys=list(data[0]);w=csv.DictWriter(f,fieldnames=keys);w.writeheader();w.writerows(data)
def clamp(v):return max(0,min(255,int(v)))
def height(z,x,y):
 x%=16;y%=16
 # Authored optical icon signature, never an atomic electron density or measured roughness.
 n=((x*131+y*197+z*233)&0xffffffff);n^=n>>11;n=(n*2654435761)&0xffffffff
 return ((n>>26)&15)+abs((x+z)%8-4)+abs((y+z//4)%8-4)
pages=[]
for e in data:
 z=e['z'];family=list(palette).index(e['family_art'])
 a=[]
 for y in range(16):
  for x in range(16):
   dx=height(z,x+1,y)-height(z,x-1,y);dy=height(z,x,y+1)-height(z,x,y-1)
   a.append((clamp(128-2*dx),clamp(128-2*dy),clamp(115+family*10+abs(dx)+abs(dy)),clamp(245-height(z,x,y)//2)))
 out=list(a)
 for size in (8,4,2,1):
  w=size*2;b=[]
  for y in range(size):
   for x in range(size):
    q=[a[(y*2+j)*w+x*2+i] for j in range(2) for i in range(2)]
    b.append(tuple((sum(p[k] for p in q)+2)//4 for k in range(4)))
  out+=b;a=b
 assert len(out)==341;pages.append(bytes(i for p in out for i in p))
assert len(set(pages))==118
payload=b''.join(pages);head=struct.pack('<8sIIIII',b'RATEX1\0\0',16,118,5,len(payload),zlib.crc32(payload))
Path('atom-texmat.bank').write_bytes(head+payload)
with open('elements.hpp','w') as f:
 f.write('#pragma once\n#include <array>\n#include <cstdint>\nnamespace rugid_atom {\nstruct Element{uint8_t z,period,group,col,row,r,g,b;const char*symbol;const char*name;double abridgedWeight;bool weightKnown;};\ninline constexpr std::array<Element,118> elements{{\n')
 for e in data:
  r,g,b=e['color'];val=e['abridged_standard_weight'];f.write('{%d,%d,%d,%d,%d,%d,%d,%d,"%s","%s",%s,%s},\n'%(e['z'],e['period'],e['group'] or 0,e['display_col'],e['display_row'],r,g,b,e['symbol'],e['name'],val or 0,'true' if val is not None else 'false'))
 f.write('}};\n}\n')
receipt={'source':'https://ciaaw.org/abridged-atomic-weights.htm','sha256':hashlib.sha256(raw).hexdigest(),'bytes':len(raw),'row_count':len(rows),'elements':118,'standard_weight_known':sum(e['abridged_standard_weight'] is not None for e in data),'asset_pages':118,'bank_bytes':len(head+payload),'bank_sha256':hashlib.sha256(head+payload).hexdigest(),'scope':'factual identity/abridged standard mass metadata; no isotope or nuclear modeling; optical art swatches only'}
Path('source-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(receipt)

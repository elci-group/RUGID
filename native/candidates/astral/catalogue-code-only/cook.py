import csv,math,struct,hashlib,json,collections,pathlib
P=pathlib.Path(__file__).parent
stamp=lambda p:hashlib.sha256((P/p).read_bytes()).hexdigest()
f=P/'hip_main.dat'; records=[]; seen=set();counter=collections.Counter(); names=set()
def field(s,a,b):return s[a-1:b].strip()
with f.open('r',encoding='ascii')as z:
 for i,s in enumerate(z,1):
  assert s[0]=='H';hip=int(field(s,9,14));assert hip not in seen;seen.add(hip);assert hip==int(field(s,211,216))
  counter['source_rows']+=1
  v=field(s,42,46);ra=field(s,52,63);de=field(s,65,76);bv=field(s,246,251);pmra=field(s,88,95);pmde=field(s,97,104)
  if not v:counter['magnitude_blank']+=1;continue
  if float(v)>7.0:counter['fainter_than_limit']+=1;continue
  counter['source_mag_le7']+=1
  if not ra or not de:counter['bright_missing_position']+=1;continue
  assert 0<=float(ra)<360 and -90<=float(de)<=90
  for k,s0 in [('bv_blank',bv),('pmra_blank',pmra),('pmdec_blank',pmde)]:
   if not s0:counter[k]+=1
   else:assert math.isfinite(float(s0))
  r=(hip,ra,de,v,bv,pmra,pmde,'1991.25');records.append(r)
assert counter['source_rows']==118218 and len(seen)==118218
records.sort(key=lambda r:r[0]);counter['admitted']=len(records)
with (P/'stars.csv').open('w',newline='')as z:
 w=csv.writer(z,lineterminator='\n');w.writerow(['id','ra_deg','dec_deg','mag','bv','pmra_masyr','pmdec_masyr','epoch']);w.writerows(records)
# native-friendly optional compact binary, explicit bits for present B-V, PM in source; unavailable values placeholders, never interpreted without flags.
# Header 8-byte magic + uint32 count + uint32 stride. Record 44B: HIP u32, flags u32, RA/DE f64, mag/BV/pmRA/pmDE/epoch f32.
out=bytearray(struct.pack('<8sII',b'ASTHIP1\0',len(records),44))
for hip,ra,de,v,bv,pr,pd,ep in records:
 flags=(1 if bv else 0)|(2 if pr else 0)|(4 if pd else 0)
 out.extend(struct.pack('<IIddfffff',hip,flags,float(ra),float(de),float(v),float(bv or 0),float(pr or 0),float(pd or 0),float(ep)))
(P/'stars.astbin').write_bytes(out)
# Roman strips for point classification, preserve source row priority/order and decimal precision exactly.
rom=[]
with (P/'roman.dat').open()as z:
 for s in z:
  x=s.split();assert len(x)==4
  lo,hi,d=map(float,x[:3]);assert 0<=lo<hi<=24 and -90<=d<=90;assert not rom or d<=float(rom[-1][2]);assert len(x[3])==3
  rom.append(x);names.add(x[3])
assert len(rom)==357 and len(names)==88
with (P/'constellation-boundaries.csv').open('w',newline='')as f:
 w=csv.writer(f,lineterminator='\n');w.writerow(['ra_lo_hours','ra_hi_hours','dec_min_deg','iau3']);w.writerows(rom)
# Additional original Davenhall/Leggett chart vertices in B1875, preserve separate Serpens components and original vertex order.
D=[];groups=collections.Counter()
for s in (P/'delporte_b1875.dat').read_text().splitlines():
 x=s.split();assert len(x)==4 and x[3]=='O'
 ra,dec=map(float,x[:2]);assert 0<=ra<=24 and -90<=dec<=90;groups[x[2]]+=1
 D.append([x[2],groups[x[2]]-1,x[0],x[1],x[3]])
assert len(D)==1565 and len(groups)==89 and len({g[:3]for g in groups})==88
with (P/'constellation-vertices-b1875.csv').open('w',newline='')as f:
 w=csv.writer(f,lineterminator='\n');w.writerow(['region','vertex_index','ra_hours','dec_deg','original_flag']);w.writerows(D)
# Dimensionless, data-preserving measured counts only.
stats=dict(counter=counter,mag_histogram={str(x):sum(float(r[3])<=x for r in records)for x in (-1,0,1,2,3,4,5,6,6.5,7)},min_mag=min(float(r[3])for r in records),max_mag=max(float(r[3])for r in records),boundary_rows=len(rom),boundary_iau_names=len(names),draw_vertices=len(D),draw_groups=len(groups),input_hashes={k:stamp(k) for k in ('hip_main.dat','roman.dat','delporte_b1875.dat')},output_hashes={k:stamp(k)for k in ('stars.csv','stars.astbin','constellation-boundaries.csv','constellation-vertices-b1875.csv')})
(P/'catalogue-audit.json').write_text(json.dumps(stats,indent=2));print(json.dumps(stats,indent=2))

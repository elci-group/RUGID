import math,csv,struct,hashlib,pathlib,json,collections,re
P=pathlib.Path(__file__).parent
s=list(csv.DictReader(open(P/'stars.csv')));assert len(s)==15537 and len(set(x['id']for x in s))==15537
b=(P/'stars.astbin').read_bytes();magic,n,stride=struct.unpack_from('<8sII',b);assert magic==b'ASTHIP1\0' and n==len(s)and stride==44 and len(b)==16+44*n
raerr=decerr=magerr=pmerr=bverr=0;nulls=collections.Counter()
for i,r in enumerate(s):
 hip,fl,ra,de,mag,bv,pr,pd,ep=struct.unpack_from('<IIddfffff',b,16+44*i)
 assert hip==int(r['id'])and ra==float(r['ra_deg'])and de==float(r['dec_deg'])and ep==1991.25
 magerr=max(magerr,abs(mag-float(r['mag'])))
 for k,v,mask in [('bv',bv,1),('pmra_masyr',pr,2),('pmdec_masyr',pd,4)]:
  assert bool(fl&mask)==bool(r[k])
  if not r[k]:assert v==0;nulls[k]+=1
  elif k=='bv':bverr=max(bverr,abs(v-float(r[k])))
  else:pmerr=max(pmerr,abs(v-float(r[k])))
assert nulls['bv']==11 and nulls['pmra_masyr']==nulls['pmdec_masyr']==0
# independent reference lookup using all candidate strips (not first-match),
# selecting the unique most-northerly southern limit at every interval midpoint.
rr=list(csv.DictReader(open(P/'constellation-boundaries.csv')));rows=[(float(x['ra_lo_hours']),float(x['ra_hi_hours']),float(x['dec_min_deg']),x['iau3'])for x in rr]
R=sorted(set([a for a,b,d,c in rows]+[b for a,b,d,c in rows]));D=sorted(set([-90,90]+[d for a,b,d,c in rows]))
def ref(ra,de):
 q=[(d,c)for a,b,d,c in rows if a<=ra<b and de>=d]
 m=max(d for d,c in q);choices=set(c for d,c in q if d==m);assert len(choices)==1
 return choices.pop()
refcount=0;names=set()
with open(P/'classifier-fixtures.tsv','w') as z:
 for i,a in enumerate(R[:-1]):
  b=R[i+1];ra=(a+b)/2
  for j,d in enumerate(D[:-1]):
   de=(d+D[j+1])/2;c=ref(ra,de);names.add(c);refcount+=1;z.write(f'{ra:.10f} {de:.10f} {c}\n')
 assert len(names)==88
 # Exact representable grid intersections; define same first-match convention as source.
 for ra in R[:-1]:
  for de in D:
   c=ref(ra,de);z.write(f'{ra:.10f} {de:.10f} {c}\n')
 # Known split and pole controls, same Roman table from authoritative reference; no frame inference.
 for ra,de,w in [(15.6,10,'Ser'),(18.0,-7,'Ser'),(16.9,0,'Oph'),(0,90,'UMi'),(12,90,'UMi'),(0,-90,'Oct'),(23.999999,-90,'Oct')]:
  c=ref(ra,de);assert c==w,(ra,de,c,w);z.write(f'{ra:.10f} {de:.10f} {w}\n')
# test original Roman B1950 examples and named HIP placements with independent IAU1976 mean precession
# diagnostic only: Besselian epoch / FK4/ICRS frame transforms differ from this approximation;
# these points are well away from edges and intended solely as known-membership sanity checks.
def p76(ra_deg,dec_deg,j0,j1):
 T=(j0-2000.0)/100;t=(j1-j0)/100
 sec=math.pi/(180*3600);za=((2306.2181+1.39656*T-.000139*T*T)*t+(.30188-.000344*T)*t*t+.017998*t*t*t)*sec
 z=((2306.2181+1.39656*T-.000139*T*T)*t+(1.09468+.000066*T)*t*t+.018203*t*t*t)*sec
 th=((2004.3109-.85330*T-.000217*T*T)*t-(.42665+.000217*T)*t*t-.041833*t*t*t)*sec
 a,d=map(math.radians,(ra_deg,dec_deg));x=math.cos(d)*math.sin(a+za);y=math.cos(th)*math.cos(d)*math.cos(a+za)-math.sin(th)*math.sin(d);q=math.sin(th)*math.cos(d)*math.cos(a+za)+math.cos(th)*math.sin(d)
 return math.degrees(math.atan2(x,y)+z)%360/15,math.degrees(math.asin(max(-1,min(1,q))))
diag=[]
for line in (P/'roman-test-out.dat').read_text().splitlines():
 m=re.match(r'^\s*(\d+\.\d+)\s*([+-]\d+\.\d+)\s+(\w+)',line);assert m,line;p=m.groups();ra,de,name=float(p[0]),float(p[1]),p[2]
 a,b=p76(ra,de,1950,1875);c=ref(a,b);assert c==name,(p,a,b,c)
 diag.append(dict(source='Roman B1950 test fixture',original=[ra,de],approx_B1875=[a,b],expected=name))
known={32349:'CMa',11767:'UMi',27989:'Ori',24436:'Ori',91262:'Lyr',69673:'Boo',80763:'Sco',21421:'Tau',102098:'Cyg',30438:'Car',86032:'Oph',77070:'Ser'}
for r in s:
 hip=int(r['id'])
 if hip not in known:continue
 a,b=p76(float(r['ra_deg']),float(r['dec_deg']),2000,1875);c=ref(a,b);assert known[hip]==c,(hip,c,known[hip])
 diag.append(dict(source='named HIP membership reference (coarse frame approximation for membership only)',hip=hip,original=[float(r['ra_deg']),float(r['dec_deg'])],approx_B1875=[a,b],expected=c))
assert len(diag)==20
with open(P/'classifier-fixtures.tsv','a')as z:
 for q in diag:z.write(f"{q['approx_B1875'][0]:.12f} {q['approx_B1875'][1]:.12f} {q['expected']}\n")
stats=dict(star_roundtrip_rows=len(s),ra_max_abs_error_deg=raerr,dec_max_abs_error_deg=decerr,vmag_f32_max_error=magerr,bv_f32_max_error=bverr,pm_f32_max_error_masyr=pmerr,null_counts=dict(nulls),native_blob_bytes=(P/'stars.astbin').stat().st_size,interior_cell_midpoints=refcount,total_fixture_rows=sum(1 for _ in open(P/'classifier-fixtures.tsv')),names_found=len(names),known_memberships=diag)
(P/'validation.json').write_text(json.dumps(stats,indent=2));print(stats['star_roundtrip_rows'],stats['native_blob_bytes'],stats['total_fixture_rows'],stats['names_found'],stats['pm_f32_max_error_masyr'])

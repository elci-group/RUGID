from pathlib import Path
import math,struct,json,hashlib
P=Path(__file__).parent;AU=149597870.700
def rows(fn):
 s=(P/fn).read_text();assert 'DE441' in s and 'NO (AIRLESS)' in s
 return [tuple(float(v.strip()) for i,v in enumerate(l.split(',')) if i in (0,3,4,5,6,7)) for l in s.split('$$SOE\n')[1].split('$$EOE')[0].strip().splitlines()]
def xyz(row):
 jd,ra,de,illum,r,dr=row
 a=math.radians(ra);d=math.radians(de);r*=AU
 return (r*math.cos(a)*math.cos(d),r*math.sin(a)*math.cos(d),r*math.sin(d))
def geo(body):
 a=rows(f'geo-{body}-2024.raw');b=rows(f'geo-{body}-2028.raw');assert a[-1][0]==b[0][0] and max(abs(x-y) for x,y in zip(a[-1],b[0]))<=1e-7
 return a+b[1:]
S,M=geo(10),geo(301);assert len(S)==len(M)==11689
start=(S[0][0]-2440587.5)*86400;step=21600.
buf=bytearray()
for i,(a,b) in enumerate(zip(S,M)):
 assert a[0]==b[0] and (a[0]-S[0][0])*86400==i*step
 buf+=struct.pack('<7d',*xyz(a),*xyz(b),b[3]*.01)
h=14695981039346656037
for u in buf:h=((h^u)*1099511628211)&(2**64-1)
f=P/'astral-de441-2024-2032.bin';f.write_bytes(struct.pack('<8sIIddQ',b'ASDE4411',1,len(S),start,step,h)+buf)
sites=[('hackney',51.5458,-.0564,.025),('equator',0.0,96.0,.0),('southern',-33.8688,151.2093,.13),('high-lat',78.2232,15.6469,.04)]
with (P/'topocentric-fixtures.csv').open('w') as ff:
 for site,lat,lon,alt in sites:
  ss=rows(f'topo-{site}-10.raw');mm=rows(f'topo-{site}-301.raw');assert len(ss)==len(mm)==36
  for a,b in zip(ss,mm):
   assert a[0]==b[0]
   t=(a[0]-2440587.5)*86400
   ff.write(','.join(map(str,[site,t,lat,lon,alt*1000,*a[1:3],a[4]*AU,*b[1:3],b[4]*AU,b[3]*.01]))+'\n')
manifest={'table_count':len(S),'first_jd':S[0][0],'last_jd':S[-1][0],'step_s':step,'table_bytes':f.stat().st_size,'sha256':hashlib.sha256(f.read_bytes()).hexdigest(),'sources':{p.name:dict(sha256=hashlib.sha256(p.read_bytes()).hexdigest(),url=p.with_suffix('.url').read_text().strip(),bytes=p.stat().st_size) for p in P.glob('*.raw') if p.with_suffix('.url').exists()}}
(P/'source-manifest.json').write_text(json.dumps(manifest,indent=2));print(manifest['table_count'],manifest['table_bytes'],manifest['sha256'])

"""Offline source-bound map panels; no actual shelter placement or live timetable.
Horizonal BNG lookup only; host must supply validated world transform and accepted
physical shelter IDs. Stops shown on map are source transport points, not structures.
"""
import csv,json,zipfile,hashlib,math
from pathlib import Path
from collections import defaultdict,OrderedDict
from html import escape
PIN='fd5ad29e95f4c56fab9e1ec72ab6bc4d7d45615a23a6a797081fdf99e5f5f0d0'
class Registry:
 def __init__(self,path,snapshots):
  if hashlib.sha256(Path(path).read_bytes()).hexdigest()!=PIN:raise ValueError('source revision mismatch')
  self.rev=PIN+':'+hashlib.sha256(Path(snapshots).read_bytes()).hexdigest()
  self.snap=json.load(open(snapshots));self.rows={};self.grid=defaultdict(list)
  with zipfile.ZipFile(path) as z:
   import io
   for r in csv.DictReader(io.TextIOWrapper(z.open('bus-stops.csv'),encoding='utf-8')):
    if r['Status']!='active' or r['StopType']!='BCT':continue
    i=r['ATCOCode'];assert i not in self.rows
    r['e']=int(r['Easting']);r['n']=int(r['Northing']);self.rows[i]=r;self.grid[(r['e']//100,r['n']//100)].append(i)
   self.hackney={r['ATCOCode'] for r in csv.DictReader(io.TextIOWrapper(z.open('hackney-screening.csv'),encoding='utf-8'))}
   self.lanes=json.load(z.open('tfl-bus-lanes-esri27700.json'))
  assert self.lanes['spatialReference']['wkid']==27700
  self.lanegrid=defaultdict(set);self.paths=[]
  for f in self.lanes['features']:
   for p in f['geometry']['paths']:
    p=tuple(tuple(q[:2]) for q in p);assert len(p)>=2
    k=len(self.paths);self.paths.append(p)
    for (a,b),(c,d) in zip(p,p[1:]):
     for i in range(math.floor(min(a,c)/100),math.floor(max(a,c)/100)+1):
      for j in range(math.floor(min(b,d)/100),math.floor(max(b,d)/100)+1):self.lanegrid[i,j].add(k)
  self.byid={}
  for s in self.snap['rows']:
   i=s['id'];r=self.rows[i];assert r['Indicator']=='Stop '+s['indicator'] and i in self.hackney and i not in self.byid
   ts=[int(x[:2])*60+int(x[3:]) for x in s['times']];assert ts==sorted(set(ts)) and all(0<=x<1440 for x in ts)
   self.byid[i]=s
 def near(self,e,n,r):
  if not all(math.isfinite(x) for x in (e,n,r)) or not 0<=r<=1000:raise ValueError('BNG proximity')
  o=[]
  for i in range(math.floor((e-r)/100),math.floor((e+r)/100)+1):
   for j in range(math.floor((n-r)/100),math.floor((n+r)/100)+1):
    for k in self.grid[i,j]:
     q=self.rows[k];d=(q['e']-e)**2+(q['n']-n)**2
     if d<=r*r:o.append((d,k))
  return sorted(o)
 def map_lanes(self,e,n,r=500):
  ids=set()
  for i in range(math.floor((e-r)/100),math.floor((e+r)/100)+1):
   for j in range(math.floor((n-r)/100),math.floor((n+r)/100)+1):ids.update(self.lanegrid[i,j])
  return [self.paths[k]for k in sorted(ids)]
 def svg(self,k):
  r=self.rows[k];e,n=r['e'],r['n'];s=self.byid.get(k)
  txt=lambda x,y,t,size=16,fill='#172632': f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}">{escape(str(t))}</text>'
  xy=lambda a,b:(560+.30*(a-e),333-.30*(b-n))
  v=['<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600" font-family="sans-serif">','<rect width="800" height="600" fill="#f7f7f1"/>','<rect width="800" height="82" fill="#263b49"/>',txt(20,36,r['CommonName'][:51],26,'#fff'),txt(20,65,k+' · '+r['Indicator'],16,'#fff'),txt(20,110,'SOURCE REFERENCE · NOT LIVE SERVICE',16),txt(385,143,'Local transport points · 1 km',20)]
  if s:
   v.extend([txt(20,155,s['route']+' · '+s['destination'],17),txt(20,185,'Published timetable snapshot',16),txt(20,208,'Calendar/day selection unresolved',14)])
   for j,t in enumerate(s['times']):v.append(txt(20+(j%2)*110,248+(j//2)*42,t,25))
   v.append(txt(20,442,'Reference only — no dispatch or live ETA',13))
  else:v.extend([txt(20,155,'Timetable unavailable',20),txt(20,184,'No invented service times',16)])
  v.extend(['<defs><clipPath id="m"><rect x="380" y="168" width="360" height="330"/></clipPath></defs>','<rect x="380" y="168" width="360" height="330" fill="#e9ece7" stroke="#83918d"/>','<g clip-path="url(#m)">'])
  for p in self.map_lanes(e,n):
   pt=' '.join(f'{a:.2f},{b:.2f}' for a,b in (xy(*q)for q in p));v.append(f'<polyline points="{pt}" fill="none" stroke="#708a9c" stroke-width="3" stroke-dasharray="5 3"/>')
  placed=[(551,321,568+min(150,len(r['CommonName'])*6),340)]
  labelcount=0
  for d,i in self.near(e,n,500):
   q=self.rows[i];x,y=xy(q['e'],q['n'])
   if i==k:continue
   v.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="3" fill="#fff" stroke="#253a47"/>')
   label=q['CommonName'][:23];w=len(label)*6+4
   if labelcount<12:
    for tx,ty in ((x+6,y-4),(x-w-5,y-4),(x+5,y+15),(x-w-5,y+15)):
     box=(tx,ty-12,tx+w,ty+3)
     if box[0]<384 or box[2]>737 or box[1]<172 or box[3]>494:continue
     if any(box[0]<c+3 and a-3<box[2] and box[1]<d0+3 and b0-3<box[3] for a,b0,c,d0 in placed):continue
     v.append(txt(round(tx,2),round(ty,2),label,11));placed.append(box);labelcount+=1;break
  v.extend(['<circle cx="560" cy="333" r="7" fill="#aa3d4d" stroke="#fff" stroke-width="2"/>',txt(568,328,'This stop',11),'</g>',txt(385,520,'Dashed lines: TfL bus-lane references, not routes',12),txt(385,538,'Circles: active NaPTAN stop points, not shelters',12),txt(20,566,'Data provided by Transport for London · DfT NaPTAN (OGL v3.0)',12),txt(20,585,'In-game reference, not an authoritative travel or physical-site map.',12),'</svg>'])
  return ''.join(v)
class Pool:
 def __init__(self,registry,accepted_ids):
  self.r=registry;self.allowed=frozenset(accepted_ids);self.active=set();self.cache=OrderedDict();self.builds=0
  if not self.allowed<=registry.rows.keys():raise ValueError('unknown stop')
  if any(registry.rows[i]['BusStopType']!='MKD' for i in self.allowed):raise ValueError('not a marked stop')
 def update(self,e,n):
  # horizontal proximity only, host must enforce height, occlusion and placement.
  ids=[k for d,k in self.r.near(e,n,32) if k in self.allowed and d<=(32 if k in self.active else 24)**2][:16];self.active=set(ids);o={};nnew=0
  for i in ids:
   key=(i,self.r.rev)
   if key in self.cache:self.cache.move_to_end(key);o[i]=self.cache[key]
   elif nnew<4:
    o[i]=self.cache[key]=self.r.svg(i);nnew+=1;self.builds+=1
    while len(self.cache)>64:self.cache.popitem(last=False)
   else:o[i]=None
  return o

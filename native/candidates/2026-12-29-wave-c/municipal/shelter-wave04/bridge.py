from panels import *
from PIL import Image
import subprocess,struct,sys,time
from pathlib import Path
def portrait(r,k):
 q=r.rows[k];e,n=q['e'],q['n'];s=r.byid.get(k);esc=escape
 txt=lambda x,y,t,size=20,col='#172632':f'<text x="{x}" y="{y}" font-size="{size}" fill="{col}">{esc(str(t))}</text>'
 out=['<svg xmlns="http://www.w3.org/2000/svg" width="432" height="800" viewBox="0 0 540 1000" font-family="sans-serif">','<rect width="540" height="1000" fill="#f7f7f1"/>','<rect width="540" height="132" fill="#263b49"/>']
 # Source common-name lines, not invented abbreviations.
 words=q['CommonName'].split();lines=['']
 for w in words:
  if len(lines[-1])+len(w)>29:lines.append(w)
  else:lines[-1]+=(' ' if lines[-1] else '')+w
 for j,t in enumerate(lines[:3]):out.append(txt(22,32+j*30,t,25,'white'))
 out.extend([txt(22,121,k+' · '+q['Indicator'],17,'white'),txt(22,164,'SOURCE REFERENCE · NOT LIVE SERVICE',20)])
 if s:
  out.extend([txt(22,202,s['route']+' · '+s['destination'][:35],19),txt(22,229,'Published timetable snapshot; day unresolved',18)])
  for j,t in enumerate(s['times']):out.append(txt(30+(j%4)*125,278+(j//4)*40,t,28))
 else:out.extend([txt(22,226,'Timetable unavailable',26),txt(22,267,'No invented service times',21)])
 out.extend([txt(22,390,'Local transport points · 1 km',24),'<defs><clipPath id="m"><rect x="22" y="405" width="496" height="430"/></clipPath></defs>','<rect x="22" y="405" width="496" height="430" fill="#e9ece7" stroke="#83918d"/>','<g clip-path="url(#m)">'])
 xy=lambda a,b:(270+.41*(a-e),620-.41*(b-n))
 for p in r.map_lanes(e,n):
  pts=' '.join(f'{a:.2f},{b:.2f}' for a,b in (xy(*v) for v in p));out.append(f'<polyline points="{pts}" fill="none" stroke="#708a9c" stroke-width="3" stroke-dasharray="5 3"/>')
 for d,i in r.near(e,n,500):
  if i==k:continue
  v=r.rows[i];a,b=xy(v['e'],v['n']);out.append(f'<circle cx="{a:.2f}" cy="{b:.2f}" r="4" fill="#fff" stroke="#253a47"/>')
 out.extend(['<circle cx="270" cy="620" r="8" fill="#aa3d4d" stroke="#fff" stroke-width="2"/>',txt(281,616,'This stop',17),'</g>',txt(22,864,'Dashed: bus-lane references, not routes.',17),txt(22,889,'Circles: stop points, not shelters.',17),txt(22,930,'Data provided by Transport for London',17),txt(22,955,'DfT NaPTAN (OGL v3.0). Reference only.',17),'</svg>'])
 return ''.join(out)
def main():
 root=Path(sys.argv[1]);out=Path(sys.argv[2]);out.mkdir(exist_ok=True)
 assert hashlib.sha256(Path('snapshots.json').read_bytes()).hexdigest()=='3a9e5131cf6414b29f50acb1ec2c978ae59b206caeb8b9c00e569eae2259e507'
 r=Registry(root,'snapshots.json');ids=list(sorted(r.byid));missing=next(k for k in sorted(r.hackney) if k not in r.byid and r.rows[k]['BusStopType']=='MKD');ids.append(missing)
 pool=Pool(r,ids);data=[];maxresident=0;builds=0;start=time.perf_counter()
 # Explicit source-point proximity fixtures only; no actual shelter admission.
 for k in ids:
  v=r.rows[k];o=pool.update(v['e'],v['n']);assert k in o and o[k]==r.svg(k)
  assert not pool.update(0,0)
  for kind in ('wide','portrait'):
   svg=o[k] if kind=='wide' else portrait(r,k)
   assert ('Timetable unavailable' in svg)==(k==missing)
   assert 'NOT LIVE SERVICE' in svg
   for rev in ('04a','04b') if k==ids[0] else ('04a',):
    graphic=svg if rev=='04a' else svg.replace('NOT LIVE SERVICE','NOT LIVE SERVICE · REV B')
    name=f'{k}-{kind}-{rev}';fp=out/(name+'.svg');fp.write_text(graphic)
    png=out/(name+'.png');subprocess.run(['inkscape',str(fp),'--export-filename='+str(png)],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,check=True)
    im=Image.open(png).convert('RGBA');w,h=im.size
    assert (w,h)==((800,600) if kind=='wide' else (432,800))
    pixels=im.tobytes();(out/(name+'.rgba')).write_bytes(pixels)
    fullrev=hashlib.sha256((r.rev+':'+rev+':municipal-layout').encode()).hexdigest();digest=hashlib.sha256(pixels).hexdigest()
    data.append({'stop':k,'format':kind,'revision':fullrev,'w':w,'h':h,'sha256':digest,'path':name+'.rgba','e':v['e'],'n':v['n'],'status':'reference' if k in r.byid else 'unavailable','revision_label':rev})
  maxresident=max(maxresident,len(pool.cache))
 # exact 04a wide source output must reproduce prior staged SVG, if available source path optional.
 (out/'manifest.json').write_text(json.dumps(data,indent=2))
 with open(out/'manifest.tsv','w') as f:
  for x in data:f.write('\t'.join(str(x[k]) for k in ('stop','format','revision','w','h','sha256','path','e','n','status','revision_label'))+'\n')
 # nearest/proximity regression full Hackney screened marked scope (SVG only).
 eligible={i for i in r.hackney if r.rows[i]['BusStopType']=='MKD'};p=Pool(r,eligible);max_active=0;max_new=0;max_cache=0;times=[]
 for k in sorted(eligible):
  v=r.rows[k];old=p.builds;ts=time.perf_counter();o=p.update(v['e'],v['n']);times.append(time.perf_counter()-ts);assert k in o
  max_active=max(max_active,len(o));max_new=max(max_new,p.builds-old);max_cache=max(max_cache,len(p.cache))
 assert max_active<=16 and max_new<=4 and max_cache<=64
 print(json.dumps({'source_stops':len(r.rows),'screened':len(r.hackney),'fixture_ids':ids,'rendered_payloads':len(data),'full_scope_walk':len(eligible),'max_active':max_active,'max_builds_per_update':max_new,'max_cache':max_cache,'svg_builds':p.builds,'median_update_ms':sorted(times)[len(times)//2]*1000,'p95_update_ms':sorted(times)[int(len(times)*.95)]*1000,'generator_reference_only':True},indent=2))
if __name__=='__main__':main()

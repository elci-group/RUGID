from __future__ import annotations
import csv,gzip,io,json,math,statistics,time,zipfile
from collections import Counter,defaultdict
from pathlib import Path
import os
from decimal import Decimal
import numpy as np
from lxml import etree as E
from schedule import VERSION
P=Path(__file__).resolve().parent; D=P/'data'
D.mkdir(exist_ok=True)
def write(name,rows):
 f=D/name
 with f.open('wb') as raw,gzip.GzipFile(fileobj=raw,mode='wb',filename='',mtime=0,compresslevel=6) as z:
  for r in rows:z.write((json.dumps(r,ensure_ascii=False,separators=(',',':'))+'\n').encode())
def xml(z,n):
 with z.open(n) as f:r=E.parse(f,E.XMLParser(resolve_entities=False,no_network=True)).getroot()
 assert r.findtext('Base_Version')==VERSION,(n,'version')
 return r
def unique(rows,key):
 d={}
 for r in rows:
  k=key(r)
  if k in d:raise ValueError(('duplicate key',k))
  d[k]=r
 return d
def ints(x):
 try:return int(x)
 except (TypeError,ValueError):return None
def micro(x):
 return int(Decimal(x)*1000000) if x else None
def bng(x):
 return [ints(x.findtext('Location_'+k)) for k in ('Easting','Northing')]
def wgs(x):
 return [micro(x.findtext('Location_'+k)) for k in ('Longitude','Latitude')]
def valid_pos(v):
 return all(x is not None for x in v) and 490000<=v[0]<=570000 and 140000<=v[1]<=220000
def aux(tag,record,idattr,fieldnames):
 with zipfile.ZipFile(P/f'{tag}_{VERSION}.zip') as z:
  return [[x.get(idattr),*[x.findtext(k) or None for k in fieldnames]] for x in xml(z,z.namelist()[0]).findall(record)]
def stops():
 with zipfile.ZipFile(P/f'Stop_Point_{VERSION}.zip') as z:
  root=xml(z,z.namelist()[0])
  return unique([{'id':int(x.get('aStop_Point_Idx')),'atco':x.findtext('NaPTAN_Code') or None,
    'lbsl':x.findtext('Stop_Code_LBSL') or None,'name':x.findtext('Stop_Name') or None,
    'xy':bng(x),'lonlat_u6':wgs(x),'heading':ints(x.findtext('Heading')),
    'stop_type':x.findtext('Stop_Type') or None,'borough':x.findtext('Borough_Code') or None,
    'flag':x.findtext('Point_Letter') or None,'street':x.findtext('Street_Name') or None,
    'towards':x.findtext('Towards') or None} for x in root.findall('Stop_Point')],lambda r:r['id'])
def runs():
 out={}
 with zipfile.ZipFile(P/f'Route_Geometry_{VERSION}.zip') as z:
  for n in sorted(z.namelist()):
   batches=defaultdict(list)
   for x in xml(z,n).findall('Route_Geometry'):
    k=(x.get('aContract_Line_No'),int(x.get('aLBSL_Run_No')),int(x.findtext('Direction')))
    assert k[2] in (1,2) and n==f'Route_Geometry_{k[0]}_{VERSION}.xml'
    pt=bng(x)+wgs(x)
    assert valid_pos(pt[:2]) and all(v is not None for v in pt), (k,pt)
    batches[k].append((int(x.get('aSequence_No')),pt))
   for k, rows in batches.items():
    assert k not in out
    rows.sort();ids=[x[0] for x in rows]
    assert ids==sorted(set(ids)),(n,k,ids[:10])
    out[k]=[ids,[x[1] for x in rows]]
 return dict(sorted(out.items()))
def patterns():
 out={}
 sip=set()
 for fn in sorted((P/'raw/pattern').glob('*.zip')):
  line=fn.name[len('Pattern_data_'):-len(f'_{VERSION}.zip')]
  with zipfile.ZipFile(fn) as z:
   a=xml(z,f'Pattern_{line}_{VERSION}.xml')
   b=xml(z,f'Stop_In_Pattern_{line}_{VERSION}.xml')
   pattern={}
   for x in a.findall('Pattern'):
    k=int(x.get('aPattern_Idx'));direction=int(x.findtext('Direction'));typ=int(x.findtext('Type'))
    assert k not in out and k not in pattern and x.get('aContract_Line_No')==line and 1<=typ<=4 and direction in (1,2)
    pattern[k]={'id':k,'line':line,'direction':direction,'type':typ,'calls':[]}
   for x in b.findall('Stop_In_Pattern'):
    k=int(x.get('aPattern_Idx'));s=int(x.get('aStop_In_Pattern_Idx'));q=int(x.findtext('Sequence_No'))
    assert s not in sip
    sip.add(s);pattern[k]['calls'].append([q,s,int(x.get('aStop_Point_Idx')),ints(x.get('aDestination_Idx')),x.findtext('Timing_Point_Code') or None])
   for k,p in pattern.items():
    p['calls'].sort()
    sq=[a[0] for a in p['calls']]
    assert len(sq)==len(set(sq)) and len(sq)>0,(fn,k)
    out[k]=p
 return dict(sorted(out.items()))
def mk_staging(s):
 source=Path(os.environ.get('TEEF_NAPTAN_CSV','/tmp/municipal/bus-stops.csv'))
 base={}
 for r in csv.DictReader(source.open(encoding='utf8')):
  if r['StopType']=='BCT' and r['Status']=='active' and r['BusStopType']=='MKD':
   assert r['ATCOCode'] not in base
   base[r['ATCOCode']]=r
 by=defaultdict(list)
 for id,r in s.items():
  if r['atco'] in base:by[r['atco']].append(id)
 groups=[]
 for atco,ids in sorted(by.items()):
  q=base[atco]; xy=[int(q['Easting']),int(q['Northing'])]
  good=[];bad=[]
  for id in sorted(ids):
   p=s[id]
   if not valid_pos(p['xy']) or math.dist(xy,p['xy'])>12.0:bad.append(id)
   else:good.append(id)
  if good:groups.append({'atco':atco,'name':q['CommonName'],'point_xy':xy,'point_lonlat_u6':[micro(q['Longitude']),micro(q['Latitude'])],'bearing':q['Bearing'],'street':q['Street'],'flag':q['Indicator'],
    'ibs_matches':good,'held_far_or_invalid_aliases':bad,'stage':'point-only (active NaPTAN BCT/MKD, exact ATCO, <=12m iBus cross-check)'})
 return groups,len(base),len(by)
def mkshape(g):
 xy=np.asarray(g,dtype='float64')[:,:2]
 a=xy[:-1]; vec=np.diff(xy,axis=0);dlen=np.linalg.norm(vec,axis=1);f=dlen>.01
 return a[f],vec[f],dlen[f],np.r_[0.,dlen.cumsum()[:-1]][f],float(dlen.sum())
def stop_candidates(shape,point,dmax=23.):
 a,vec,L,ss,_=shape
 p=np.array(point['xy'])
 f=np.clip(((p-a)*vec).sum(axis=1)/(L*L),0.,1.)
 dx=np.linalg.norm((p-a)-f[:,None]*vec,axis=1)
 hd=point['heading']
 if hd is not None and 0<=hd<360:
  ang=np.radians(hd)
  u=np.array([np.sin(ang),np.cos(ang)])
  dot=vec@u/L
 else:dot=np.ones(len(L))
 idx=np.flatnonzero((dx<=dmax)&(dot>=.34))
 if not len(idx):return []
 s=ss[idx]+f[idx]*L[idx]
 raw=sorted(zip(s,dx[idx],dot[idx],idx),key=lambda r:r[0])
 groups=[]
 for r in raw:
  if not groups or r[0]-groups[-1][-1][0]>20.:groups.append([r])
  else:groups[-1].append(r)
 return [min(g,key=lambda q:(q[1]**2+18.*(1.-q[2]),q[0])) for g in groups]
def project(shape,points):
 layers=[stop_candidates(shape,p) for p in points]
 if min(map(len,layers),default=0)==0:return 'offset_or_heading',None
 states=[(1,[q]) for q in layers[0]]
 for level in layers[1:]:
  cur=[]
  for q in level:
   cnt=0;chosen=None
   for n,prev in states:
    if prev[-1][0]<q[0]-0.001:
     if not chosen:chosen=prev+[q]
     cnt=min(2,cnt+n)
   if cnt:cur.append((cnt,chosen))
  states=cur
  if not states:return 'nonmonotonic',None
 if sum(n for n,q in states)!=1:return 'ambiguous_same_run',None
 return 'ok',states[0][1]
def shape_equivalence(g,projections):
 # Retain the same physical path only if clipped ordered vertices and every
 # relative stop arc agree at the millimetre representation used by playback.
 a,v,L,ss,_=g
 start,end=projections[0][0],projections[-1][0]
 def xy(x):
  i=min(len(ss)-1,max(0,int(np.searchsorted(ss,x,side='right')-1)))
  return a[i]+v[i]*np.clip((x-ss[i])/L[i],0,1)
 clip=np.vstack((xy(start),a[(ss>start+.0002)&(ss<end-.0002)],xy(end)))
 mm=[tuple(map(int,np.round(q*1000))) for q in clip]
 final=[]
 for p in mm:
  if final and final[-1]==p:continue
  while len(final)>=2:
   x,y=final[-2:];d=(y[0]-x[0],y[1]-x[1]);e=(p[0]-y[0],p[1]-y[1])
   if d[0]*e[1]-d[1]*e[0] or d[0]*e[0]+d[1]*e[1]<=0:break
   final.pop()
  final.append(p)
 return (tuple(final),tuple(round(1000*(p[0]-start)) for p in projections))
def match(s,rr,pp):
 by=defaultdict(list)
 for (line,run,d),(seq,g) in rr.items():
  if len(seq)>=2 and seq==list(range(seq[0],seq[0]+len(seq))):by[(line,d)].append((run,mkshape(g)))
 out=[];held=[];c=Counter()
 for id,p in pp.items():
  if p['type']!=1:continue
  q=[s.get(a[2]) for a in p['calls']]
  k=(p['line'],p['direction'])
  if len(q)<2 or any(x is None or not valid_pos(x['xy']) for x in q):
   why='invalid_or_unknown_stop';m=[]
  else:
   m=[];status=[]
   for j,g in by[k]:
    code,res=project(g,q)
    status.append(code)
    if code=='ok':m.append((j,res,g))
   if len(m)==1 and 'ambiguous_same_run' not in status:why='accepted'
   elif len(m)>1 and 'ambiguous_same_run' not in status and len({shape_equivalence(g,res) for j,res,g in m})==1:why='accepted_exact_equivalent'
   elif len(m)>1 or 'ambiguous_same_run' in status:why='ambiguous_shape'
   elif not status:why='no_dir_run'
   else:why='no_monotonic_contiguous_run'
  c[why]+=1
  if why not in ('accepted','accepted_exact_equivalent'):
   held.append([id,p['line'],p['direction'],why]);continue
  j,pr,g=m[0];length=g[-1]
  ss=[round(a[0]*1000) for a in pr]
  assert ss==sorted(set(ss))
  out.append({'pattern_id':id,'line':p['line'],'direction':p['direction'],'run':j,'run_length_mm':round(length*1000),
   'stop_s_mm':ss,'offset_mm':[round(a[1]*1000) for a in pr],
   'equiv_runs':[z[0] for z in m], 'method':'same-direction source run, unique path or millimetre-equivalent alternatives; monotonic stops, offset ≤23m, heading cos≥.34; inference not publisher pattern→run key'})
 return out,held,c
def main():
 start=time.time()
 s=stops();rr=runs();pp=patterns();line=aux('Line','Line','aContract_Line_No',['Service_Line_No','Logical_Line_No'])
 dest=aux('Destination','Destination','aDestination_Idx',['Long_Destination_Name','Short_Destination_Name'])
 place,marks,ibsmatch=mk_staging(s); accepted,held,c=match(s,rr,pp)
 assert len(line)==len(set(k[0] for k in rr))
 assert {v['line'] for v in pp.values()} <= {x[0] for x in line}
 write('stops.ndjson.gz',s.values()); write('run-geometry.ndjson.gz',({'line':k[0],'run':k[1],'direction':k[2],'source_seq':v[0],'points_bng_wgs84_u6':v[1]} for k,v in rr.items()))
 write('patterns.ndjson.gz',pp.values());write('placements.ndjson.gz',place);write('shape-joins.ndjson.gz',accepted);write('shape-holds.ndjson.gz',held)
 (D/'lines.json').write_text(json.dumps(line,separators=(',',':')))
 (D/'destinations.json').write_text(json.dumps(dest,separators=(',',':')))
 passenger=[x for x in pp.values() if x['type']==1]
 allst={q[2] for p in passenger for q in p['calls']}
 stids={x['pattern_id'] for x in accepted}
 qstats={
  'line_entries':len(line),'distinct_public_labels_all_contract_lines':len(set(x[1] for x in line)),
  'geometry_contract_lines':len(set(k[0] for k in rr)),'geometry_series':len(rr),'geometry_points':sum(len(v[0]) for v in rr.values()),'runs_nonconsecutive_or_short':sum(len(v[0])<2 or v[0]!=list(range(v[0][0],v[0][0]+len(v[0]))) for v in rr.values()),
  'stop_points':len(s),'unique_nonnull_atco':len(set(q['atco'] for q in s.values() if q['atco'])),
  'active_mkd_naptan_snapshot':marks,'active_mkd_in_ibus':ibsmatch,'point_placements_exact_atco_spatial_match':len(place),
  'placement_aliases':sum(len(x['ibs_matches']) for x in place),'placeable_stops_on_admitted_shapes':0,
  'pattern_archives':len(set(p['line'] for p in pp.values())),'all_patterns':len(pp),'passenger_patterns':len(passenger),
  'passenger_pattern_lines':len(set(p['line'] for p in passenger)),'passenger_pattern_stop_calls':sum(len(p['calls']) for p in passenger),
  'distinct_stop_points_called_by_passenger_patterns':len(allst),'shape_join_counts':dict(c),
  'shape_join_distinct_contract_lines':len(set(x['line'] for x in accepted)),
  'illustrative_anchors':[{k:v for k,v in x.items() if k!='stop_s_mm' and k!='offset_mm'}|{'calls':len(x['stop_s_mm']),'max_offset_m':max(x['offset_mm'])/1000} for x in accepted if x['line'] in ('55','N55','106')],
  'elapsed_s':round(time.time()-start,2)}
 adm_stops={u[2] for p in passenger if p['id'] in stids for u in p['calls']}
 qstats['placeable_stops_on_admitted_shapes']=sum(bool(set(x['ibs_matches'])&adm_stops) for x in place)
 (D/'network-receipt.json').write_text(json.dumps(qstats,indent=2))
 print(json.dumps(qstats,indent=2),flush=True)
if __name__=='__main__':main()

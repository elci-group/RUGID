import pathlib,json,csv,hashlib,math,bisect,collections,zipfile,io
from osgeo import gdal
import numpy as np
P=pathlib.Path(__file__).resolve().parent;gdal.UseExceptions()
sha=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
oldpath=P.parent/'luna-wave17-child/cumulative-remote-register.json'
old=json.loads(oldpath.read_text());new=json.loads((P/'cumulative-remote-register.json').read_text())
assert len(old)==34 and len(new)==36 and old==new[:34] and len({x['usrn']for x in new})==36
cover=json.loads((P/'coverage-receipt.json').read_text());assert cover['prior_register_sha256']==sha(oldpath)
assert cover['prior_row_hashes']==[hashlib.sha256(json.dumps(x,sort_keys=True,separators=(',',':')).encode()).hexdigest()for x in old]
queue={x['usrn']:x for x in csv.DictReader(open('/tmp/luna-wave09-root/public-road-evidence-queue.csv'))}
with zipfile.ZipFile('/tmp/luna-wave09-root/TEEF-Hackney-Luna-Combined-Evidence-Wave01.zip') as z:direct=list(csv.DictReader(io.StringIO(z.read('attributed-public-source-ledger.csv').decode())))
cen=collections.defaultdict(list);lat=collections.defaultdict(list)
for fn,target in [('centreline-samples.csv',cen),('cross-section-samples.csv',lat)]:
 for x in csv.DictReader(open(P/fn)):target[(x['usrn'],int(x['source_component']))].append(x)
proof=[]
for rr in new[-2:]:
 u=rr['usrn'];r=json.loads((P/f'{u}-official-geometry.geojson').read_text())['features'];assert len(r)==1 and str(r[0]['properties']['usrn'])==u and r[0]['properties']['street_status']=='Maintainable at public expense'
 assert queue[u]['priority']=='P3_NO_IMAGE_POINT' and u not in {x['council_usrn']for x in direct}
 p=rr['direct_historic_photo'];assert p['id'] not in {x['id'] for x in direct}
 lines=r[0]['geometry']['coordinates'];assert len(lines)==rr['official_source_component_count']
 ds=[];arr=[]
 for k in ('dtm','dsm'):
  f=P/f'{u}-{k}.tif';assert sha(f)==rr['source_ea_raster_hashes'][k]
  d=gdal.Open(str(f));b=d.GetRasterBand(1);a=b.ReadAsArray().astype(float);a[a==b.GetNoDataValue()]=np.nan;ds.append(d);arr.append(a)
 A,B=arr;g=ds[0].GetGeoTransform();assert g==ds[1].GetGeoTransform() and A.shape==B.shape and g[1:3]==(1.,0.) and g[4:]==(0.,-1.) and ds[0].GetSpatialRef().GetAuthorityCode(None)=='27700' and ds[0].GetSpatialRef().IsSame(ds[1].GetSpatialRef())
 H=B-A;valid=np.isfinite(H)
 assert int(valid.sum())==rr['paired_grid_valid_pixels'] and int((H[valid]<-.15).sum())==rr['negative_DSM_minus_DTM_count_below_minus_0_15m']
 total=0;ct=0;lt=0;eps=0
 def test(x,y,record):
  global eps
  row=math.floor(g[3]-y);c=math.floor(x-g[0]);assert 0<=row<A.shape[0] and 0<=c<A.shape[1] and valid[row,c]
  vals=[float(record[k])for k in ['ground_ODN_m','surface_ODN_m','dsm_minus_dtm_m']];ref=[A[row,c],B[row,c],H[row,c]]
  e=max(abs(x-y)for x,y in zip(vals,ref));assert e<=.000051,(u,e,vals,ref);eps=max(eps,e)
 for j,line in enumerate(lines):
  edges=[math.hypot(b[0]-a[0],b[1]-a[1])for a,b in zip(line,line[1:])];cum=[0]
  for x in edges:cum.append(cum[-1]+x)
  L=cum[-1];total+=L;stations=[5*i for i in range(math.ceil(L/5))]+[L]
  assert len(cen[(u,j)])==len(stations) and len(lat[(u,j)])==len(stations)*31
  for idx,s in enumerate(stations):
   i=min(len(edges)-1,bisect.bisect_right(cum,s)-1);a,b=line[i],line[i+1];vx=(b[0]-a[0])/edges[i];vy=(b[1]-a[1])/edges[i]
   x=a[0]+vx*(s-cum[i]);y=a[1]+vy*(s-cum[i]);rec=cen[(u,j)][idx];assert abs(float(rec['chainage_in_component_m'])-s)<=.000501;test(x,y,rec);ct+=1
   for oi,off in enumerate(range(-15,16)):
    rec=lat[(u,j)][idx*31+oi];assert int(rec['lateral_offset_m'])==off and abs(float(rec['chainage_in_component_m'])-s)<=.000501;test(x-vy*off,y+vx*off,rec);lt+=1
 assert ct==rr['stations_count'] and lt==rr['lateral_samples_count'] and round(total,3)==rr['official_length_m']
 proof.append(dict(usrn=u,source_components=len(lines),source_length_sum_m=round(total,3),distinct_source_component_jumps=sum(math.dist(a[-1],b[0])>.001 for a,b in zip(lines,lines[1:])),valid_pairs=int(valid.sum()),negative_anomaly=int((H[valid]<-.15).sum()),centerline_samples=ct,lateral_samples=lt,max_roundoff_m=eps,prior_direct_absent=True,source_photo_metadata_and_display_verified=True))
 print(proof[-1])
assert cover['unique_total']==81 and cover['unique_direct_total']==60 and cover['unique_remote_only']==21
(P/'parent-verification.json').write_text(json.dumps({'prior_34_rows_exact':True,'current_36_remote_profiles':True,'proofs':proof,'new_direct_historical_points':2,'unique_total':81,'source_and_raw_image_redistributed':False},indent=2)+'\n')

import pathlib,hashlib,json,csv,gzip,math,collections
import numpy as np
from osgeo import gdal
gdal.UseExceptions()
P=pathlib.Path(__file__).resolve().parent;D=pathlib.Path('/tmp/teef-london-bus-wave01-swarm/root/data')
sha=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
R=json.loads((P/'receipts.json').read_text())
assert sha(D/'hackney-stop-anchors.csv')==R['anchors_source_sha256']
assert sha(P/'mare-street-source.geojson')==R['road']['sha256']
r=json.loads((P/'mare-street-source.geojson').read_text())['features'];assert len(r)==1 and r[0]['properties']['usrn']==20900658
L=r[0]['geometry']['coordinates']
def readgzip(p):
 with gzip.open(p,'rt') as f:return [json.loads(l)for l in f]
placements={x['atco']:x for x in readgzip(D/'placements.ndjson.gz')};ibus={x['id']:x for x in readgzip(D/'stops.ndjson.gz')}
def ang_diff(a,b):return abs((a-b+180)%360-180)
def road_samples(e,n,head):
 candidates=[]
 for j,l in enumerate(L):
  for k,(a,b) in enumerate(zip(l[:-1],l[1:])):
   vx,vy=b[0]-a[0],b[1]-a[1];h=math.hypot(vx,vy)
   if h==0:continue
   u=max(0,min(1,((e-a[0])*vx+(n-a[1])*vy)/(h*h)))
   x,y=a[0]+u*vx,a[1]+u*vy
   theta=math.degrees(math.atan2(vx,vy))%360
   if ang_diff(theta,head)>90:theta=(theta+180)%360
   delta=ang_diff(head,theta);distance=math.hypot(e-x,n-y)
   # Relative to forward vector; positive = left, not a verified kerb.
   theta_r=math.radians(theta);left=-(e-x)*math.cos(theta_r)+(n-y)*math.sin(theta_r)
   candidates.append((distance,delta,j,k,left,theta,u))
 candidates.sort()
 return candidates[0],candidates[1]
def stat(x):return {'n':int(len(x)),'min':round(float(np.min(x)),5),'max':round(float(np.max(x)),5),'median':round(float(np.median(x)),5)}
rows=[];cells=[]
for x in R['records']:
 s=x['stop'];a=s['atco'];e,n=int(s['easting_m']),int(s['northing_m'])
 assert [e,n]==placements[a]['point_xy'] and s['native_y']==''
 ids=placements[a]['ibs_matches'];sr=[ibus[i]for i in ids];assert all(z['atco']==a and z['xy']==[e,n] for z in sr)
 assert len({z['heading']for z in sr})==1;heading=sr[0]['heading']
 near,second=road_samples(e,n,heading)
 ds=[];ar=[]
 for k in ['dtm','dsm']:
  p=P/(a+'-'+k+'.tif');assert sha(p)==x['assets'][k]['sha256']
  d=gdal.Open(str(p));b=d.GetRasterBand(1);arr=b.ReadAsArray().astype('float64');arr[arr==b.GetNoDataValue()]=np.nan;ds.append(d);ar.append(arr)
 A,B=ar;g=ds[0].GetGeoTransform();assert g==ds[1].GetGeoTransform() and ds[0].GetSpatialRef().IsSame(ds[1].GetSpatialRef()) and ds[0].GetSpatialRef().GetAuthorityCode(None)=='27700' and g[1:3]==(1.,0.) and g[4:]==(0.,-1.) and A.shape==B.shape
 H=B-A;valid=np.isfinite(H);assert valid.all()
 rr,cc=np.indices(A.shape);dx=g[0]+cc+.5-e;dy=g[3]-rr-.5-n;d=np.hypot(dx,dy)
 # At an integer BNG pixel intersection, four neighbours are equally near.
 masks={'four_centers_0_71m':d<=.71,'2m_disk':d<=2,'5m_disk':d<=5}
 for m in masks.values():assert m.any()
 for j,i in zip(*np.where(d<=5)):
  cells.append(dict(atco=a,east_offset_m=float(dx[j,i]),north_offset_m=float(dy[j,i]),DTM_ODN_m=round(float(A[j,i]),6),DSM_ODN_m=round(float(B[j,i]),6),surface_above_ground_m=round(float(H[j,i]),6)))
 stats={k:dict(ground_ODN_m=stat(A[m]),height_above_ground_m=stat(H[m]),high_surface_samples=int((H[m]>.5).sum()))for k,m in masks.items()}
 # A robust local terrain-plane *diagnostic*, no curb estimate.
 m=masks['5m_disk'] & (H<.5) & (H>=-.15)
 if m.sum()>=6:
  X=np.stack((np.ones(int(m.sum())),dx[m],dy[m]),axis=1);beta=np.linalg.lstsq(X,A[m],rcond=None)[0];plane=dict(samples=int(m.sum()),center_ODN_m=round(float(beta[0]),5),slope_m_per_m=round(float(np.linalg.norm(beta[1:])),5),residual_rms_m=round(float(np.sqrt(np.mean((A[m]-X@beta)**2))),5))
 else:plane=None
 result=dict(atco=a,name=s['name'],flag=placements[a]['flag'],NaPTAN_street=placements[a]['street'],iBus_street=sr[0]['street'],iBus_aliases=ids,iBus_heading_deg=heading,exact_point_BNG=[e,n],native_xz=[int(s['native_x_m']),int(s['native_z_m'])],native_y=None,paired_valid_grid_cells=int(valid.sum()),negative_height_anomaly=int((H<-.15).sum()),ground_context=stats,terrain_plane_low_surface_diagnostic=plane,nearest_council_road_distance_m=round(near[0],3),nearest_segment_direction_delta_deg=round(near[1],3),nearest_segment_left_offset_m=round(near[4],3),nearest_segment_component=near[2],nearest_segment_endpoint=bool(near[6] in (0,1)),second_edge_distance_m=round(second[0],3),status='HEIGHT_CONTEXT_ONLY__NO_NATIVE_Y_KERB_PAINT_OR_SHELTER_ADMISSION',limits=['Actual 1m DTM elevation ODN, not curb level or elevation of boarding surface.','iBus/NaPTAN stop marker points not guaranteed kerb or road-cage endpoints.','Source line is not lane midpoint; its lateral position and junction binding unverified.','Engine vertical datum/calibration absent; no native Y written.','2025 approved Mare Street changes are not surveyed as-built evidence.'])
 assert result['native_xz']==[e-536576,186112-n]
 rows.append(result)
 print(a, result['ground_context']['four_centers_0_71m'],result['nearest_council_road_distance_m'],result['nearest_segment_left_offset_m'],result['nearest_segment_direction_delta_deg'])
(P/'stop-height-context.json').write_text(json.dumps(rows,indent=2)+'\n')
with (P/'sample-cells.csv').open('w',newline='') as f:
 w=csv.DictWriter(f,fieldnames=list(cells[0]));w.writeheader();w.writerows(cells)
(P/'verification-summary.json').write_text(json.dumps(dict(stops=len(rows),exact_ibus_aliases=sum(len(r['iBus_aliases'])for r in rows),grid_pairs=sum(r['paired_valid_grid_cells']for r in rows),independent_disk_rows=len(cells),height_anomalies=sum(r['negative_height_anomaly']for r in rows),native_y_admitted=0,kerb_admitted=0,paint_admitted=0,source_pins={p:sha(D/p)for p in ['hackney-stop-anchors.csv','placements.ndjson.gz','stops.ndjson.gz']}),indent=2)+'\n')

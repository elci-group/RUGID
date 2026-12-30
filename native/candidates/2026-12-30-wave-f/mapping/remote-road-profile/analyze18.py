import pathlib, json, math, csv, hashlib, collections, zipfile, io
import numpy as np
from osgeo import gdal
P=pathlib.Path(__file__).resolve().parent;gdal.UseExceptions()
def sha(p):return hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
def q(a):
 a=np.asarray(a,float);a=a[np.isfinite(a)]
 return {'samples':len(a),**{k:round(float(v),3) for k,v in [('min',np.min(a)),('median',np.median(a)),('p90',np.quantile(a,.9)),('max',np.max(a))]}} if len(a) else {'samples':0}
def bearing(v):return math.degrees(math.atan2(v[0],v[1]))%360
def angle(a,b):return abs((a-b+180)%360-180)
prior=P.parent/'luna-wave17-child/cumulative-remote-register.json';old=json.loads(prior.read_text());assert len(old)==34
queue={x['usrn']:x for x in csv.DictReader(open('/tmp/luna-wave09-root/public-road-evidence-queue.csv'))}
with zipfile.ZipFile('/tmp/luna-wave09-root/TEEF-Hackney-Luna-Combined-Evidence-Wave01.zip') as z:
 prior_photos=list(csv.DictReader(io.StringIO(z.read('attributed-public-source-ledger.csv').decode())))
photo={
'20900176':dict(id='4568978',title='Brodia Road, Stoke Newington',source='https://commons.wikimedia.org/wiki/File:Brodia_Road,_Stoke_Newington_-_geograph.org.uk_-_4568978.jpg',image_source='https://thumb.wikimedia.org/wikipedia/commons/thumb/5/59/Brodia_Road%2C_Stoke_Newington_-_geograph.org.uk_-_4568978.jpg/960px-Brodia_Road%2C_Stoke_Newington_-_geograph.org.uk_-_4568978.jpg',camera=[533320.0067529797,186350.05283422006],subject=[533320.0239252956,186359.95724055788],heading=None,author='Chris Whippet',date='2015-07-12',license='https://creativecommons.org/licenses/by-sa/2.0/',observed='Actual displayed photo: narrow terraced street with projecting bays, brick and painted facade, paving slabs, trees, parked vehicles and road markings; dated point not current.',precision='Commons WGS84 camera 51.560282,-0.078146, subject 51.560371,-0.078142 transformed with GDAL; no independent camera heading published. Nominal mapped coordinates not surveyed.'),
'20900183':dict(id='4577445',title='Brownswood Road, N4',source='https://commons.wikimedia.org/wiki/File:Brownswood_Road,_N4_-_geograph.org.uk_-_4577445.jpg',image_source='https://upload.wikimedia.org/wikipedia/commons/4/4f/Brownswood_Road%2C_N4_-_geograph.org.uk_-_4577445.jpg',camera=[532080.0009376786,186580.23782347253],subject=[532109.9664173116,186620.0771376352],heading=45,author='Mike Quinn',date='2015-06-18',license='https://creativecommons.org/licenses/by-sa/2.0/',observed='Actual displayed photo: continuous brick terraces with white window trim and bay windows, brick front boundaries, scaffolding and street trees. Dated point not current.',precision='Commons WGS84 camera 51.562642,-0.095937, subject 51.562993,-0.095490 transformed using GDAL; nominal metadata, not survey.') }
aerial={'20900176':'Viewed narrow residential street with terraced roofs, gardens and canopy; no metric kerb claims.','20900183':'Viewed diagonal road with rows of terraces, canopy, junctions and large buildings; no metric kerb claims.'}
receipts=json.loads((P/'receipts.json').read_text());rows=[];cen=[];lat=[];source_photos=[]
for rec in receipts:
 u=rec['usrn'];assert queue[u]['priority']=='P3_NO_IMAGE_POINT' and int(queue[u]['actual_visual_points'])==0 and u not in {x['usrn'] for x in old}
 assert photo[u]['id'] not in {r['id'] for r in prior_photos} and u not in {r['council_usrn'] for r in prior_photos} and photo[u]['id'] not in {str(r.get('direct_historic_photo',{}).get('id')) for r in old}
 f=json.loads((P/f'{u}-official-geometry.geojson').read_text())['features'];assert len(f)==1 and str(f[0]['properties']['usrn'])==u and f[0]['properties']['street_status']=='Maintainable at public expense'
 lines=[np.asarray(l,float) for l in f[0]['geometry']['coordinates']]
 # All source component lines sampled independently. Never connect unordered components.
 seg=[(a,b)for l in lines for a,b in zip(l[:-1],l[1:]) if np.linalg.norm(b-a)>0]
 def project(p):
  p=np.array(p);out=[]
  for a,b in seg:
   v=b-a;t=np.clip((p-a)@v/(v@v),0,1);rp=a+t*v;out.append((np.linalg.norm(p-rp),rp,v))
  return min(out,key=lambda x:x[0])
 p=photo[u];cd,cp,cv=project(p['camera']);assert cd<30
 p.update(camera_nominal_distance_to_centerline_m=round(float(cd),3),camera_grid_precision=p['precision'],pixel_evidence='Published image thumbnail actually displayed and visually inspected; no raw image checksum claimed.',scope='Attributed direct historic point reference, not calibrated alignment, current or continuous survey.')
 if p['subject'] is not None:
  sd,sp,sv=project(p['subject']);h=bearing(sp-p['camera']);d=angle(h,p['heading']) if p['heading'] is not None else None;td=min(angle(p['heading'],bearing(sv)),angle(p['heading'],bearing(-sv))) if p['heading'] is not None else None
  print("photo registration",u,cd,sd,d,td);assert sd<15 and (d is None or d<35) and (td is None or td<35)
  p.update(subject_nominal_distance_to_centerline_m=round(float(sd),3),projected_subject_bearing_deg=round(h,2),heading_difference_deg=round(d,2) if d is not None else None,tangent_heading_difference_deg=round(td,2) if td is not None else None)
 else:
  p.update(heading_registration='Camera and subject metadata coincide; no subject bearing from those points.',tangent_heading_difference_deg=round(min(angle(p['heading'],bearing(cv)),angle(p['heading'],bearing(-cv))),2))
 source_photos.append({'usrn':u,**p})
 ds=[];ar=[]
 for k in ('dtm','dsm'):
  path=P/f'{u}-{k}.tif';assert sha(path)==rec['assets'][k]['sha256'] and rec['assets'][k]['http_status']==200
  data=gdal.Open(str(path));band=data.GetRasterBand(1);a=band.ReadAsArray().astype(float);nodata=band.GetNoDataValue();a[(a==nodata)|~np.isfinite(a)]=np.nan;ds.append(data);ar.append(a)
 A,B=ar;g=ds[0].GetGeoTransform();assert g==ds[1].GetGeoTransform() and ds[0].GetSpatialRef().IsSame(ds[1].GetSpatialRef()) and ds[0].GetSpatialRef().GetAuthorityCode(None)=='27700' and g[1]==1 and g[5]==-1 and A.shape==B.shape
 H=B-A;valid=np.isfinite(H)
 def sample(p):
  c=math.floor(p[0]-g[0]);r=math.floor(g[3]-p[1]);assert 0<=r<A.shape[0] and 0<=c<A.shape[1] and valid[r,c];return A[r,c],B[r,c],H[r,c]
 grids=[];total=0;all_ground=[];all_surface=[];all_width=[];all_chord=[];slopes=[];stations=0;context=[]
 for j,line in enumerate(lines):
  vec=np.diff(line,axis=0);length=np.linalg.norm(vec,axis=1);assert (length>0).all()
  cum=np.r_[0,np.cumsum(length)];L=float(cum[-1]);total+=L
  seq=list(np.arange(0,L,5))+[L];vground=[]
  for s in seq:
   i=min(len(length)-1,np.searchsorted(cum,s,side='right')-1);v=vec[i]/length[i];pos=line[i]+v*(s-cum[i]);normal=np.array([-v[1],v[0]])
   vals=[sample(pos+off*normal) for off in range(-15,16)];c=vals[15]
   cen.append([u,j,round(s,3),round(c[0],4),round(c[1],4),round(c[2],4)]);stations+=1;vground.append(c[0]);all_ground.append(c[0]);all_surface.append(c[2]);context.extend(val[2]for off,val in zip(range(-15,16),vals)if 6<=abs(off)<=15)
   for off,vv in zip(range(-15,16),vals):lat.append([u,j,round(s,3),off,*[round(float(x),4) for x in vv]])
   if max(5,.12*L)<=s<=L-max(5,.12*L):
    low=lambda k:-.15<=vals[k][2]<.5
    if low(15):
     l=r=15
     while l>0 and low(l-1):l-=1
     while r<30 and low(r+1):r+=1
     if l>0 and r<30:all_width.append(r-l+1)
    if low(12) and low(18):all_chord.append(abs(100*(vals[18][0]-vals[12][0])/6))
  grad=100*(vground[-1]-vground[0])/L;slopes.append(grad)
  grids.append({'component_index':j,'source_length_m':round(L,3),'stations':len(seq),'ground_ODN_m':q(vground),'end_to_end_grade_percent':round(grad,3)})
 discontinuities=sum(math.dist(a[-1],b[0])>.001 for a,b in zip(lines,lines[1:]))
 rr=dict(usrn=u,name=rec['name'],status='DIRECT_HISTORIC_POINT_PLUS_REMOTE_PROFILE_HOLD',official_length_m=round(total,3),official_source_component_count=len(lines),source_component_jumps_not_connected=discontinuities,length_scope='Sum of individual source line lengths, not unique physical road length; parallel carriageways may duplicate. No artificial join or inferred path.',source_feature_id=rec['feature_id'],stations_count=stations,lateral_samples_count=31*stations,paired_grid_valid_pixels=int(valid.sum()),paired_grid_total_pixels=int(valid.size),paired_grid_shape_width_height=[A.shape[1],A.shape[0]],paired_grid_extent=list(g),negative_DSM_minus_DTM_count_below_minus_0_15m=int((H[valid]<-.15).sum()),centreline_ground_ODN_m=q(all_ground),centreline_nDSM_m=q(all_surface),segment_end_to_end_grade_percent=q(slopes),contiguous_low_surface_proxy_samples_m=q(all_width),six_metre_chord_abs_slope_pct=q(all_chord),context_lateral_nDSM_6_to_15m=q(context),context_lateral_nDSM_gt_2m_fraction=round(float(np.mean(np.array(context)>2)),3),component_profiles=grids,aerial_visual_inspection=aerial[u],direct_historic_photo=p,source_ea_raster_hashes={k:rec['assets'][k]['sha256']for k in ['dtm','dsm']},limitations=['1m DTM/DSM proxy, no carriageway or kerb boundary inferred.','Low-height contiguous runs not roadway widths; chord where ends low is not measured camber.','Context includes canopy/buildings/vehicles, not land-use inventory.','Photo is point evidence, not current or exhaustive. Aerial capture date/access rights not established.'])
 rows.append(rr);print(u,total,len(lines),stations,31*stations,int(valid.sum()),rr['negative_DSM_minus_DTM_count_below_minus_0_15m'],rr['centreline_ground_ODN_m'],rr['contiguous_low_surface_proxy_samples_m'],rr['six_metre_chord_abs_slope_pct'],flush=True)
for name,data,header in [('centreline-samples.csv',cen,['usrn','source_component','chainage_in_component_m','ground_ODN_m','surface_ODN_m','dsm_minus_dtm_m']),('cross-section-samples.csv',lat,['usrn','source_component','chainage_in_component_m','lateral_offset_m','ground_ODN_m','surface_ODN_m','dsm_minus_dtm_m'])]:
 with open(P/name,'w',newline='') as f:w=csv.writer(f);w.writerow(header);w.writerows(data)
def write(f,d):(P/f).write_text(json.dumps(d,indent=2)+'\n')
assert len(rows)==2 and len({r['usrn'] for r in old+rows})==36
write('remote-profile-register.json',rows);write('cumulative-remote-register.json',old+rows)
write('direct-point-receipts.json',source_photos)
write('source-receipts.json',{'WFS':{'source_url':(P/'wfs-url.txt').read_text(),'http_status':200,'exact_features':2,'sha256':sha(P/'roads.geojson')},'roads':receipts,'no_source_pixels_or_raw_geometry_redistributed':True})
write('coverage-receipt.json',{'prior_rows_exact':34,'prior_register_sha256':sha(prior),'prior_row_hashes':[hashlib.sha256(json.dumps(r,sort_keys=True,separators=(',',':')).encode()).hexdigest() for r in old],'new_remote_profiles':2,'remote_total':36,'new_direct_historic_points':2,'unique_direct_total':60,'unique_remote_only':21,'unique_total':81,'remote_direct_overlap':['20900370','20900310','20900727','20900085','20900119','20900058','20900070','20900048','20900056','20900055','20900159','20900172','20900178','20900176','20900183'],'new_models':0})

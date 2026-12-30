import pathlib,csv,json,math,collections,gzip,hashlib
from osgeo import gdal
P=pathlib.Path(__file__).resolve().parent;gdal.UseExceptions()
R=json.loads((P/'stop-height-context.json').read_text());cells=collections.defaultdict(list)
for r in csv.DictReader((P/'sample-cells.csv').open()):cells[r['atco']].append(r)
checks=0;allpairs=0;error=0;anoms=0
for r in R:
 a=r['atco'];e,n=r['exact_point_BNG'];A=gdal.Open(str(P/(a+'-dtm.tif')));B=gdal.Open(str(P/(a+'-dsm.tif')))
 assert A.RasterXSize==B.RasterXSize==30 and A.RasterYSize==B.RasterYSize==30
 gt=A.GetGeoTransform();assert gt==B.GetGeoTransform()
 ya=A.ReadAsArray();yb=B.ReadAsArray();v=[]
 for i in range(30):
  for j in range(30):
   x=gt[0]+j+.5-e;y=gt[3]-i-.5-n;d=math.hypot(x,y);z=float(ya[i,j]);s=float(yb[i,j]);h=s-z
   assert math.isfinite(z) and math.isfinite(s) and z!=A.GetRasterBand(1).GetNoDataValue() and s!=B.GetRasterBand(1).GetNoDataValue()
   allpairs+=1;anoms+=h<-.15
   if d<=5:v.append((x,y,z,s,h))
 assert len(v)==len(cells[a])==80
 m={(float(z['east_offset_m']),float(z['north_offset_m'])):z for z in cells[a]}
 for x,y,z,s,h in v:
  q=m[x,y];err=max(abs(float(q[k])-val)for k,val in [('DTM_ODN_m',z),('DSM_ODN_m',s),('surface_above_ground_m',h)])
  assert err<.000001;error=max(error,err);checks+=1
 four=sorted(z for x,y,z,s,h in v if math.hypot(x,y)<=.71)
 high=sum(h>.5 for x,y,z,s,h in v if math.hypot(x,y)<=.71)
 q=r['ground_context']['four_centers_0_71m']
 assert len(four)==4 and abs(q['ground_ODN_m']['median']-(four[1]+four[2])/2)<.000006 and q['high_surface_samples']==high
 assert r['native_y'] is None and r['status'].startswith('HEIGHT_CONTEXT_ONLY')
assert allpairs==6300 and checks==560 and anoms==3
print(json.dumps(dict(independent_pairs=allpairs,independent_disk_samples=checks,max_roundoff_m=error,negative_anomalies=anoms,high_surface_at_four_nearest=[r['atco'] for r in R if r['ground_context']['four_centers_0_71m']['high_surface_samples']],no_native_y_written=True),indent=2))

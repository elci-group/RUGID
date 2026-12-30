import csv,json,pathlib,hashlib,urllib.request,urllib.parse,time
P=pathlib.Path('.')
source=pathlib.Path('/tmp/teef-london-bus-wave01-swarm/root/data/hackney-stop-anchors.csv')
names={'Mare Street / Victoria Park Rd',"St Thomas's Square",'Mare Street / Well Street'}
stops=[r for r in csv.DictReader(source.open()) if r['name'] in names];assert len(stops)==7
def get(url,p):
 req=urllib.request.Request(url,headers={'User-Agent':'Public bus stop mapping terrain study'})
 with urllib.request.urlopen(req,timeout=35) as f:
  b=f.read(256*1024);assert f.status==200
 p.write_bytes(b)
 return {'url':url,'status':200,'bytes':len(b),'sha256':hashlib.sha256(b).hexdigest()}
base='https://environment.data.gov.uk/spatialdata/'
types={'dtm':('lidar-composite-digital-terrain-model-dtm-1m','13787b9a-26a4-4775-8523-806d13af58fc__Lidar_Composite_Elevation_DTM_1m'),'dsm':('lidar-composite-digital-surface-model-last-return-dsm-1m','9ba4d5ac-d596-445a-9056-dae3ddec0178__Lidar_Composite_Elevation_LZ_DSM_1m')}
url='https://map2.hackney.gov.uk/geoserver/ows?'+urllib.parse.urlencode({'service':'WFS','version':'2.0.0','request':'GetFeature','outputFormat':'application/json','typeName':'transport:datavia_lsg_with_os_geom','srsName':'EPSG:27700','propertyName':'usrn,street_descriptor_eng,maintaining_authority,street_status,geom','CQL_FILTER':'usrn=20900658'})
road=get(url,P/'mare-street-source.geojson')
out=[]
for r in stops:
 e,n=int(r['easting_m']),int(r['northing_m']); rec={'stop':r,'source_bbox':[e-15,n-15,e+15,n+15],'assets':{}}
 for k,(slug,cid) in types.items():
  url=base+slug+'/wcs?'+urllib.parse.urlencode({'service':'WCS','version':'2.0.1','coverageId':cid,'request':'GetCoverage','format':'image/tiff','subset':[f'E({e-15},{e+15})',f'N({n-15},{n+15})']},doseq=True)
  rec['assets'][k]=get(url,P/(r['atco']+'-'+k+'.tif'));time.sleep(.25)
 out.append(rec);print(r['atco'],flush=True)
json.dump({'anchors_source_sha256':hashlib.file_digest(source.open('rb'),'sha256').hexdigest(),'road':road,'records':out},open('receipts.json','w'),indent=2)

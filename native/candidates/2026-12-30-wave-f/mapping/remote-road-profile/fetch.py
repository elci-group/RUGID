import json,urllib.request,urllib.parse,math,hashlib,time
from pathlib import Path
P=Path('.')
G=json.load(open('roads.geojson'))
uris={'dtm':('lidar-composite-digital-terrain-model-dtm-1m','13787b9a-26a4-4775-8523-806d13af58fc__Lidar_Composite_Elevation_DTM_1m'),'dsm':('lidar-composite-digital-surface-model-last-return-dsm-1m','9ba4d5ac-d596-445a-9056-dae3ddec0178__Lidar_Composite_Elevation_LZ_DSM_1m')}
def get(url,path):
 req=urllib.request.Request(url,headers={'User-Agent':'Luna small public mapping evidence study'})
 with urllib.request.urlopen(req,timeout=40) as f:
  b=f.read(6*1024*1024); meta={'http_status':f.status,'type':f.headers.get('Content-Type'),'date':f.headers.get('Date')}
 Path(path).write_bytes(b);return {'url':url,'bytes':len(b),'sha256':hashlib.sha256(b).hexdigest(),**meta}
rows=[]
for f in G['features']:
 u=str(f['properties']['usrn']); name=f['properties']['street_descriptor_eng']; coords=[p for line in f['geometry']['coordinates'] for p in line]
 loE=math.floor(min(p[0] for p in coords)-20);hiE=math.ceil(max(p[0] for p in coords)+20);loN=math.floor(min(p[1] for p in coords)-20);hiN=math.ceil(max(p[1] for p in coords)+20)
 row={'usrn':u,'name':name,'feature_id':f['id'],'bbox':[loE,loN,hiE,hiN],'assets':{}}
 open(u+'-official-geometry.geojson','w').write(json.dumps({'type':'FeatureCollection','crs':{'type':'name','properties':{'name':'urn:ogc:def:crs:EPSG::27700'}},'features':[f]},indent=2))
 for typ,(slug,cid) in uris.items():
  url='https://environment.data.gov.uk/spatialdata/'+slug+'/wcs?'+urllib.parse.urlencode({'service':'WCS','version':'2.0.1','coverageId':cid,'request':'GetCoverage','format':'image/tiff','subset':[f'E({loE},{hiE})',f'N({loN},{hiN})']},doseq=True)
  row['assets'][typ]=get(url,u+'-'+typ+'.tif');time.sleep(.4)
 url='https://services.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/export?'+urllib.parse.urlencode({'bbox':f'{loE},{loN},{hiE},{hiN}','bboxSR':27700,'imageSR':27700,'size':f'{min(768,(hiE-loE)*3)},{min(768,(hiN-loN)*3)}','format':'jpg','f':'image','transparent':'false'})
 try:row['assets']['aerial']=get(url,u+'-aerial-inspection.jpg')
 except Exception as e:row['assets']['aerial']={'error':str(e)}
 rows.append(row);print(u,name,row['bbox'],[(k,v.get('http_status'),v.get('bytes')) for k,v in row['assets'].items()],flush=True)
json.dump(rows,open('receipts.json','w'),indent=2)

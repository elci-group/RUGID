import numpy as np,gzip,json,hashlib,csv,pathlib,math,collections
base=pathlib.Path('/tmp/hackney-luminar-p0-stage/dist'); source=pathlib.Path('/tmp/teef-london-bus-wave01-swarm/root/data/hackney-stop-anchors.csv');old=pathlib.Path('/tmp/bus-stop-native-wave08/vertical-audit.json');build=pathlib.Path('/tmp/hackney-site-verify/.sites-checkout/source-receipts/build.py')
sha=lambda p:hashlib.file_digest(p.open('rb'),'sha256').hexdigest()
M=json.loads((base/'assets/meta.json').read_text());W=base/'assets/world.bin.gz';assert sha(W)=='3eac1168f5ffd9bbf6c3735b2fd507849491b369faafa81dc7017129d11f47a7'
assert sha(base/'assets/meta.json')=='a77d0fb587275a5ffb16a16ca35883e2473b0623b9a3705c5bd68daab0afdd26'
data=gzip.decompress(W.read_bytes())
raw=np.frombuffer(data,dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])).reshape(-1,3)
assert len(raw)==881678
v=raw['xyz'].astype(np.float64);role=raw['rgba'][:,:,3];assert (role[:,0,None]==role).all();role=role[:,0]
ranges={};i=0
for name in ['ground','routeSurface','atlasRoad','district','custom','context']:
 n=M['meshes']['world']['sourceTriangleCounts'][name];ranges[name]=[i,i+n];i+=n
assert i==len(v)
for n,allowed in [('ground',{31}),('routeSurface',{26,31,33,38}),('atlasRoad',{31}),('context',{66,70})]:
 i,j=ranges[n];assert set(map(int,role[i:j]))==allowed
# In source export order actual 33 routes are pavement offset +.125m; other 33 roles not automatically same.
start,end=ranges['routeSurface'];owned=np.arange(start,end)[role[start:end]==33]
assert len(owned)==44264
p=v[owned];a=p[:,0];u=p[:,1]-a;w=p[:,2]-a;den=u[:,0]*w[:,2]-u[:,2]*w[:,0]
skip=int((abs(den)<=1e-8).sum());good=abs(den)>1e-8;owned=owned[good];p=p[good];a=a[good];u=u[good];w=w[good];den=den[good];n=np.cross(u,w);mn=v.min(axis=1);mx=v.max(axis=1)
lo=p.min(axis=1);hi=p.max(axis=1)
def hits(x,z):
 ii=np.flatnonzero((lo[:,0]<=x+1e-8)&(hi[:,0]>=x-1e-8)&(lo[:,2]<=z+1e-8)&(hi[:,2]>=z-1e-8))
 edge1=((x-a[ii,0])*w[ii,2]-(z-a[ii,2])*w[ii,0])/den[ii]
 edge2=(u[ii,0]*(z-a[ii,2])-u[ii,2]*(x-a[ii,0]))/den[ii]
 ok=(edge1>=-1e-8)&(edge2>=-1e-8)&(edge1+edge2<=1+1e-8)
 return [(int(owned[j]),float(a[j,1]+s*u[j,1]+t*w[j,1])) for j,s,t in zip(ii[ok],edge1[ok],edge2[ok])]
stops=list(csv.DictReader(source.open()));previous=json.load(old.open());assert len(stops)==381
# Nine contact probes at centre and cardinal/diagonal points on 0.25m bounding square.
# This is a game marker support envelope, not real stop pole/shelter dimensions.
offsets=[(x,z) for x in (-.25,0,.25) for z in (-.25,0,.25)]
results=[]
for r,o in zip(stops,previous['rows']):
 assert r['atco']==o['atco'] and int(r['native_x_m'])==o['x'] and int(r['native_z_m'])==o['z']
 x,z=o['x'],o['z'];samples=[]
 for dx,dz in offsets:
  h=hits(x+dx,z+dz);ys=[y for _,y in h]
  samples.append({'dx':dx,'dz':dz,'witnesses':h,'distinct_height_spread_m':max(ys)-min(ys) if ys else None,'y':sum(ys)/len(ys) if ys else None})
 c=samples[4];ys=[s['y'] for s in samples if s['y'] is not None];full=len(ys)==9
 consistent=full and all(s['distinct_height_spread_m']<=.005 for s in samples) and max(ys)-min(ys)<=.125
 # Check obstacles from other banks in a 0.5m square, 2.5m above candidate marker support.
 # Conservative full-triangle AABB intersection, not exact collision.
 boxhits=[]
 if consistent:
  y=c['y']
  ii=np.flatnonzero((mn[:,0]<=x+.25)&(mx[:,0]>=x-.25)&(mn[:,2]<=z+.25)&(mx[:,2]>=z-.25)&(mx[:,1]>y+.04)&(mn[:,1]<=y+2.5))
  boxhits=[int(k) for k in ii if not(start<=k<end and role[k]==33)]
 eligible=consistent and not boxhits
 results.append({'atco':o['atco'],'name':o['name'],'x':x,'z':z,'prior_terrain_y':o['browser_terrain_y'],'prior_nearest_mesh':o['nearest_mesh_triangle'],'prior_nearest_class':next((name for name,(i,j) in ranges.items() if o['nearest_mesh_triangle'] is not None and i<=o['nearest_mesh_triangle']<j),None),'source_pavement_center_y':c['y'],'support_probes':samples,'nine_probe_complete':full,'support_consistent':consistent,'conservative_obstruction_count':len(boxhits),'obstruction_triangles':boxhits,'marker_preview_candidate_y':c['y'] if eligible else None,'actual_placement_y':None,'status':'SOURCE_ROUTE_PAVEMENT_MARKER_PREVIEW_ONLY' if eligible else 'HOLD_NO_FULL_OWNED_SUPPORT_OR_CLEARANCE'})
summary={'source_world_sha':sha(W),'source_meta_sha':sha(base/'assets/meta.json'),'source_export_build_sha':sha(build),'prior_wave08_sha':sha(old),'source_ranges':ranges,'route_role33_triangles':len(owned)+skip,'degenerate_projected_triangles_excluded':skip,'prior_nearest_owner_classes':dict(collections.Counter(x['prior_nearest_class'] or 'none' for x in results)),'pavement_center_hits':sum(x['source_pavement_center_y'] is not None for x in results),'complete_9_probe':sum(x['nine_probe_complete'] for x in results),'consistent_support':sum(x['support_consistent'] for x in results),'preview_candidates':sum(x['marker_preview_candidate_y'] is not None for x in results),'actual_placements':0}
json.dump({'summary':summary,'rows':results},open('owned-pavement-audit.json','w'),indent=2)
print(summary)
for r in results:
 if r['marker_preview_candidate_y'] is not None:print(r['atco'],r['name'],r['marker_preview_candidate_y'],r['prior_terrain_y'])

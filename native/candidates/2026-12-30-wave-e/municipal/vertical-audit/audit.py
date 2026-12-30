import csv, json, gzip, hashlib, pathlib, math
import numpy as np
from fractions import Fraction
BASE=pathlib.Path('/tmp/hackney-luminar-p0-stage/dist')
A=pathlib.Path('/tmp/teef-london-bus-wave01-swarm/root/data/hackney-stop-anchors.csv')
W6=pathlib.Path('/tmp/bus-stop-terrain-wave06/stop-height-context.json')
m=json.loads((BASE/'assets/meta.json').read_text()); g=m['terrain']
rows=list(csv.DictReader(A.open())); old={x['atco']:x for x in json.loads(W6.read_text())}
assert len(rows)==381 and len(old)==7
def frac_grid(x,z):
    gx=Fraction(x-g['x0'],g['step']); gz=Fraction(z-g['z0'],g['step'])
    i,j=math.floor(gx),math.floor(gz)
    if not(0<=i<g['w']-1 and 0<=j<g['h']-1):return None
    k=j*g['w']+i
    a,b,c,d=[g['values'][k+o] for o in (0,1,g['w'],g['w']+1)]
    if any(abs(t)>=1500 for t in (a,b,c,d)):return None
    u,v=gx-i,gz-j
    return ((1-v)*((1-u)*a+u*b)+v*((1-u)*c+u*d))/10
points=[]
for r in rows:
    x,z=int(r['native_x_m']),int(r['native_z_m'])
    assert x==int(r['easting_m'])-536576 and z==186112-int(r['northing_m'])
    for dx,dz in [(0,0),(-2,0),(2,0),(0,-2),(0,2)]:
        h=frac_grid(x+dx,z+dz)
        points.append([r['atco'],x+dx,z+dz,None if h is None else float(h)])
json.dump(points,open('points.json','w'),separators=(',',':'))
# Exact exported source geometry, uncompressed in memory only. xyz float32 + RGBA bytes.
b=gzip.decompress((BASE/'assets/world.bin.gz').read_bytes())
v=np.frombuffer(b,dtype='<f4').reshape(-1,3,4)[:,:,:3].astype(np.float64)
assert len(v)==881678 and np.isfinite(v).all()
n=np.cross(v[:,1]-v[:,0],v[:,2]-v[:,0])
eligible=(np.abs(n[:,1])>=.0001)&(np.abs(n[:,1])>=.9*np.hypot(n[:,0],n[:,2]))
mins=v.min(axis=1); maxs=v.max(axis=1)
# Independent ground-like triangle witness, not renderer fallback and not assumed sidewalk.
output=[]
for idx,r in enumerate(rows):
    key,x,z,hy=points[idx*5]
    cand=np.flatnonzero(eligible&(mins[:,0]<=x+1e-5)&(maxs[:,0]>=x-1e-5)&(mins[:,2]<=z+1e-5)&(maxs[:,2]>=z-1e-5))
    q=v[cand]; a=q[:,0]; p=q[:,1]-a; t=q[:,2]-a
    den=p[:,0]*t[:,2]-p[:,2]*t[:,0]
    u=((x-a[:,0])*t[:,2]-(z-a[:,2])*t[:,0])/den
    w=(p[:,0]*(z-a[:,2])-p[:,2]*(x-a[:,0]))/den
    valid=(u>=-1e-7)&(w>=-1e-7)&(u+w<=1+1e-7)
    ys=(a[:,1]+u*p[:,1]+w*t[:,1])[valid]
    hits=cand[valid]
    near=None if hy is None or not len(ys) else int(np.argmin(np.abs(ys-hy)))
    h4=[k[3] for k in points[idx*5:idx*5+5]]
    item={'atco':key,'name':r['name'],'x':x,'z':z,'browser_terrain_y':hy,'terrain_2m_range':None if None in h4 else max(h4)-min(h4),'horizontal_mesh_hit_count':len(hits),'mesh_min_y':float(min(ys)) if len(ys) else None,'mesh_max_y':float(max(ys)) if len(ys) else None,'nearest_mesh_y':float(ys[near]) if near is not None else None,'nearest_mesh_triangle':int(hits[near]) if near is not None else None,'mesh_minus_terrain_m':float(ys[near]-hy) if near is not None else None,'vertical_status':'BROWSER_HEIGHT_DIAGNOSTIC_ONLY__KERB_AND_DATUM_HOLD','actual_placement_y':None}
    if key in old:
        od=old[key]['ground_context']['four_centers_0_71m']['ground_ODN_m']['median']
        item.update(EA_ODN_four_cell_median=od,browser_minus_ODN_m=None if hy is None else hy-od,mesh_minus_ODN_m=None if near is None else float(ys[near]-od))
    output.append(item)
out={'source_sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [BASE/'assets/meta.json',BASE/'assets/world.bin.gz',BASE/'game.js',A,W6]},'queries':len(points),'all_anchor_rows':len(output),'terrain_rows':sum(x['browser_terrain_y'] is not None for x in output),'mesh_witness_rows':sum(x['nearest_mesh_triangle'] is not None for x in output),'no_actual_placement':sum(x['actual_placement_y'] is None for x in output),'rows':output}
json.dump(out,open('vertical-audit.json','w'),indent=2,allow_nan=False)
print({k:v for k,v in out.items() if k!='rows'})
for k in old:
 r=next(x for x in output if x['atco']==k)
 print(k, {k:round(v,4) if isinstance(v,float) else v for k,v in r.items() if k in ['browser_terrain_y','nearest_mesh_y','EA_ODN_four_cell_median','browser_minus_ODN_m','mesh_minus_ODN_m','horizontal_mesh_hit_count']})

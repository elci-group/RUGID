"""Geometry-grounded static 75 kg demonstration, *not* vehicle/collision calibration."""
from parts import *
import numpy as np
d,parts=load()
sid='Wheel_';joints={n['name']:np.asarray(n['translation']) for n in d['nodes'] if n['name'].startswith(sid)}
# glTF X longitudinal (+forward), Y elevation, Z lateral (+right)
xf=joints['Wheel_Front_Left'][0];xr=joints['Wheel_Rear_Left'][0];zl=joints['Wheel_Front_Left'][2];zr=joints['Wheel_Front_Right'][2]
g=9.80665;w=75*g;points=[];weights=[];vertices=[]
for p,group,tt,_,__,a,fs,_ in parts:
 if (p,group)!=(11,7):continue
 for t in tt:
  v=np.array([a['POSITION'][i] for i in fs[t]],float); c=v.mean(axis=0);n=np.cross(v[1]-v[0],v[2]-v[0]);area=np.linalg.norm(n)/2
  if area>0 and n[1]/(2*area)>.75 and 1.00<=c[1]<=1.06:
   points.append(c);weights.append(area);vertices.extend(v)
assert len(points)>3
q=np.average(points,axis=0,weights=weights)
def reactions(q):
 front=(q[0]-xr)/(xf-xr);right=(q[2]-zl)/(zr-zl);f=w*np.array([front*(1-right),front*right,(1-front)*(1-right),(1-front)*right]);assert abs(sum(f)-w)<1e-9 and abs((f[0]+f[1])*xf+(f[2]+f[3])*xr-w*q[0])<1e-8 and abs((f[0]+f[2])*zl+(f[1]+f[3])*zr-w*q[2])<1e-8;return f
f=reactions(q);assert min(f)>0;vs=np.array([reactions(v) for v in vertices]);res=dict(coordinates='source glTF x forward, y up, z right; source driver wheel is on left. No presumed UK RHD conversion.',mass_kg=75,standard_gravity=g,weight_N=w,seat_source={'primitive':11,'group':7,'upward_cushion_samples':len(points),'sum_triangle_area_m2':sum(weights),'centroid_vertical_cut_m':[1.00,1.06],'up_normal_min':.75,'area_centroid_xyz_m':q.tolist(),'selected_surface_bounds_m':[np.min(vertices,axis=0).tolist(),np.max(vertices,axis=0).tolist()]},axles_x_m=[xf,xr],track_z_m=[zl,zr],wheelbase_m=xf-xr,wheel_order=['front left','front right','rear left','rear right'],added_load_N=f.tolist(),total_added_front_N=sum(f[:2]),total_added_rear_N=sum(f[2:]),per_wheel_ranges_if_load_applied_at_any_sample_vertex_N=[vs.min(axis=0).tolist(),vs.max(axis=0).tolist()],checked_point_loads=1+len(vs),method='Passenger mass applied vertically through one declared area centroid of outward upward seat cushion triangles. Bilinear sharing across equal front/rear tracks is a game assumption; four corner reactions are not uniquely determined by rigid static equilibrium. Total, longitudinal and lateral moments independently checked at all selected vertices. No 3D passenger centre of mass, dynamic force, tyre coefficient, curb mass or engine/trim calibrated. Some hypothetical corner load positions lie forward of the front axle; negative rear load increments there are allowed. Not measured suspension loads; no live engine hookup.')
(ROOT/'QA/75kg-static.json').write_text(json.dumps(res,indent=2));print(q,f,w,len(vs),sum(weights))

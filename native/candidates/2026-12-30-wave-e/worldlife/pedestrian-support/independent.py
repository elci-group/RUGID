#!/usr/bin/env python3
"""Independent proof: convex triangle support, exact portal identity and halfspace feasibility
in triangle barycentrics for every swept prism. No graph.py import or polygon clipping."""
import pathlib as P,json,gzip,hashlib,numpy as np,math,itertools
P0=P.Path(__file__).parent;B=P.Path('/tmp/hackney-luminar-p0-stage/dist/assets')
q=json.loads((P0/'route-proof.json').read_text());blob=gzip.decompress((B/'world.bin.gz').read_bytes());assert hashlib.sha256(blob).hexdigest()==q['world_sha256']
r=np.frombuffer(blob,dtype=np.dtype([('xyz','<f4',3),('rgba','u1',4)])).reshape(-1,3);V=r['xyz'];m=json.loads((B/'meta.json').read_text());bounds=np.asarray(m['boundary'],float)
mn=V.min(axis=1);mx=V.max(axis=1);R=.57;LOW=.12;HIGH=1.70;checks=0;portal=0;tested=0;maxres=0.;minbar=1.;minportal=1e9;legs=0;total=0
# independent non-clip intersection via feasibility of nine affine inequalities in 2 barycentric coordinates.
def feasible(tri,A,C):
 d=C-A;L=np.hypot(d[0],d[2]);u=d[[0,2]]/L;v=np.array([-u[1],u[0]])
 p=tri-A;s=p[:,[0,2]]@u;t=p[:,[0,2]]@v;h=p[:,1]-s*d[1]/L
 q=np.stack((s,t,h),1);a=np.array([-R,-R,LOW]);b=np.array([L+R,R,HIGH])
 if ((q.min(0)>b+1e-9)|(q.max(0)<a-1e-9)).any():return False
 # Variables x,y with world point q0 + x*(q1-q0)+y*(q2-q0)
 # inequalities A*lambda <= B (triangle and clip prism), independent pairwise intersection enumeration.
 mat=np.stack((q[1]-q[0],q[2]-q[0]),1);F=np.vstack(([-1.,0.],[0.,-1.],[1.,1.],mat,-mat));g=np.r_[[0,0,1],b-q[0]+1e-9,q[0]-a+1e-9]
 for i,j in itertools.combinations(range(9),2):
  D=F[i,0]*F[j,1]-F[i,1]*F[j,0]
  if abs(D)<1e-13:continue
  z=np.array([(g[i]*F[j,1]-g[j]*F[i,1])/D,(F[i,0]*g[j]-F[j,0]*g[i])/D])
  if (F@z<=g+1e-9).all():return True
 return False
def inside(p):
 x,z=p;X=bounds[:,0];Z=bounds[:,1];x1=np.roll(X,-1);z1=np.roll(Z,-1);sel=(Z>z)!=(z1>z)
 return bool(np.sum(x<X[sel]+(x1[sel]-X[sel])*(z-Z[sel])/(z1[sel]-Z[sel]))%2)
def area2(a,b):return a[0]*b[1]-a[1]*b[0]
for route in q['routes']:
 Pts=np.array(route['points']);o=route['owner_triangles'];assert len(Pts)==len(o)+1 and all(inside(x) for x in Pts[:,[0,2]])
 # coarse AABB per route, then vectorized source-face sweep broad-phase independent of spatial grid.
 lo=Pts.min(0)-[1,1,1];hi=Pts.max(0)+[1,2,1]
 ids=np.flatnonzero((mn<=hi).all(1)&(mx>=lo).all(1));vmin=mn[ids];vmax=mx[ids]
 for j,(A,C,k) in enumerate(zip(Pts,Pts[1:],o)):
  assert q['source_range'][0]<=k<q['source_range'][1] and (r['rgba'][k,:,3]==33).all()
  t=V[k].astype(float);a,b,c=t[:,[0,2]];D=area2(b-a,c-a);assert abs(D)>1e-8
  # affine support for all points; endpoint and 9 interior probes as independent witnesses.
  for f in np.linspace(0,1,11):
   p=(1-f)*A+f*C;w=area2(p[[0,2]]-a,c-a)/D;z=area2(b-a,p[[0,2]]-a)/D
   b0=1-w-z;res=abs(p[1]-(b0*t[0,1]+w*t[1,1]+z*t[2,1]))
   assert min(w,z,b0)>-1e-8 and res<1e-8
   maxres=max(maxres,res);minbar=min(minbar,w,z,b0);checks+=1
  # no proper crossing of borough boundary between endpoints
  U=A[[0,2]];Q=C[[0,2]]
  for b0,b1 in zip(bounds,np.roll(bounds,-1,axis=0)):
   if area2(Q-U,b0-U)*area2(Q-U,b1-U)<0 and area2(b1-b0,U-b0)*area2(b1-b0,Q-b0)<0:
    raise Exception('boundary crossing')
  d=C-A;L=np.hypot(*d[[0,2]]);slope=d[1]/L;ar=R*(abs(d[0]/L)+abs(d[2]/L));b0=np.minimum(A,C)-[ar,abs(slope)*R-LOW,ar];b1=np.maximum(A,C)+[ar,abs(slope)*R+HIGH,ar]
  hit=ids[np.flatnonzero((vmin<=b1).all(1)&(vmax>=b0).all(1))]
  for K in hit:
   tested+=1
   assert not feasible(V[K].astype(float),A,C),(route['id'],j,K)
  legs+=1
 # Each two-leg turn through shared exact 3D edge.
 for j,(a,b) in enumerate(zip(route['adjacent_face_ids'],route['adjacent_face_ids'][1:])):
  shared=set(map(tuple,V[a]))&set(map(tuple,V[b]));assert len(shared)==2
  p0,p1=sorted(shared);p0=np.asarray(p0,float);p1=np.asarray(p1,float)
  assert np.array_equal((p0+p1)*.5,Pts[2*j+1])
  L=np.linalg.norm((p0-p1)[[0,2]]);assert L>=q['portal_min_m']
  minportal=min(minportal,L);portal+=1
 length=np.linalg.norm(np.diff(Pts,axis=0),axis=1).sum();assert abs(length-route['length_m'])<1e-8;total+=length
 print(route['id'],length,len(o),flush=True)
out={'routes':len(q['routes']),'support_checks':checks,'continuous_convex_support_legs':legs,'exact_shared_portals':portal,'min_portal_m':minportal,'max_surface_residual_m':maxres,'min_barycentric':minbar,'all_world_transformed_triangle_tests':tested,'static_sweep_intersections':0,'total_route_m':total,'scope':'point support proven for each segment by convexity; independent fixed H06 radial prism .12..1.70m; no shoe/temporal or dynamic collision qualification'}
(P0/'independent-proof.json').write_text(json.dumps(out,indent=2)+'\n');print(out)

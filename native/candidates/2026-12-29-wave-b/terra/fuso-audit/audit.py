#!/usr/bin/env python3
"""Reproduce source/mesh identity and determine whether ONE scale can fit
both published OEM comparator families. No asset mutation or mass bind."""
import hashlib,struct,sys,json,gzip,zlib,math,re
from pathlib import Path
HERE=Path(__file__).resolve().parent
PACKROOT=Path(sys.argv[1]) if len(sys.argv)>1 else Path('/tmp/picc-cycle')
SRC=Path(sys.argv[2]) if len(sys.argv)>2 else Path('/tmp/teef-transparent-glass-blender/proof/FusoRosa-source-mesh.json.gz')
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def f32(v):return struct.unpack('<f',struct.pack('<f',v))[0]
def close(a,b,tol=0.00015):return abs(a-b)<=tol
def vec(s):return list(map(float,s.split(',')))
wrapper=HERE/'vehicle.mitsubishi.fusorosa.usda'
assert sha(wrapper)=='2c479a61925130f89f5f6f94c6831b3e9755a6dc2849ce879d746c0cd717c39b'
assert sha(HERE/'vehicle_mitsubishi_fusorosa.usd')=='56d26153a917ec8deb2cf3556fbe072e6e86fcbbf9267493a2c625cf57702c24'
assert sha(HERE/'wheels.usda')=='0546543e928694cc77bf0f95d6084e25f7e5d4037430b316e2cb06fa871c3813'
t=wrapper.read_text()
assert 'metersPerUnit = 1' in t and 'upAxis = "Z"' in t
assert 'metres, Z up, x forward, y left (CARLA Y flipped)' in t
assert 'prepend references = @./vehicle_mitsubishi_fusorosa.usd@</Root>' in t
assert sha(SRC)=='e2f6c1f7a2ba1159c4f4f1dcfc54421efac383fe496a705e572fd16fee035a62'
source=json.load(gzip.open(SRC,'rt'))
for r in source['source']:
 assert sha(PACKROOT/'input'/r['file'])==r['sha256']
receipt=json.loads((HERE/'vehicle-source-receipt.json').read_text())
assert receipt['full_sha256']=='fed8a349006ef23c8e07318a57df74bea8dd26350ead3a6b13597bbe936d0c45' and receipt['full_bytes']==80993
record=receipt['record']
assert record['id']=='vehicle.mitsubishi.fusorosa' and record['wheels_n']==4
for key in ('render_min','render_max','carla_bbox_center','carla_bbox_extent'):
 a=vec(re.search(r'double\[\] '+key+r' = \[([^]]+)\]',t)[1]); b=record[key] if key.startswith('render_') else record['carla_bbox'][key.split('_')[-1]]
 assert a==b
record_wb=float(re.search(r'double wheel_base = ([0-9.]+)',t)[1]); assert record_wb==record['wheel_base']
for w in record['wheels']:
 a=re.search(r'dictionary '+w['name']+r' = \{([^}]+)\}',t,re.S)[1]
 assert vec(re.search(r'double\[\] pos = \[([^]]+)\]',a)[1])==w['pos']
 assert float(re.search(r'double radius = ([\d.]+)',a)[1])==w['radius']
 assert ('string path = "'+w['path']+'"') in a
# Independent decoded geometry bounds, not precomputed receipt bounds.
a=[min(v[i] for r in source['records'] for v in r['vertices'])for i in range(3)]
b=[max(v[i] for r in source['records'] for v in r['vertices'])for i in range(3)]
assert [a,b]==source['bounds']
assert all(close(x,y) for x,y in zip(a,record['render_min']))
assert all(close(x,y) for x,y in zip(b,record['render_max']))
dim=[y-x for x,y in zip(a,b)]
bboxdata=[2*x for x in record['carla_bbox']['extent']]
assert all(close(x,y,.0002) for x,y in zip(dim,bboxdata))
cx=(a[0]+b[0])*.5; cy=(a[1]+b[1])*.5;floor=a[2];scale=7/dim[0]
p=PACKROOT/'Bus.meshz'
assert sha(p)=='2735518c5c580d624703f223a287c80d9daf5cbf22b38d9b3205d1103adb05e6'
buf=p.read_bytes();magic,count,bytes_,crc=struct.unpack('<8sIII',buf[:20])
assert magic==b'VFLEET1\0' and count==source['triangles']==135543 and bytes_==68*count
raw=zlib.decompress(buf[20:]);assert len(raw)==bytes_ and zlib.crc32(raw)==crc
i=0;geochk=uvchk=0;exact=0;err=0.;wheel=[]
native_min=[1e99]*3;native_max=[-1e99]*3
for r in source['records']:
 v=r['vertices']; n=len(r['faces']); assert n==len(r['uv'])
 start=i
 for f,uv in zip(r['faces'],r['uv']):
  vals=[]
  for j,ii in enumerate(f):
   x,y,z=v[ii];vals.extend(((x-cx)*scale,(z-floor)*scale,-(y-cy)*scale,*uv[j]))
  exp=struct.pack('<15f',*vals);act=raw[i*68+8:i*68+68]
  if act!=exp:
   # Sign of zero? Validate all values with bitpack, except mirror -0 from legacy explicitly noted.
   av=struct.unpack('<15f',act);ev=struct.unpack('<15f',exp)
   assert all(a==b for a,b in zip(av,ev)),(i,r['path'],av,ev)
  else:exact+=1
  actv=struct.unpack('<15f',act)
  for j in range(3):
   for k in range(3):
    x=actv[5*j+k];native_min[k]=min(native_min[k],x);native_max[k]=max(native_max[k],x)
    err=max(err,abs(x-vals[5*j+k]))
  geochk+=9;uvchk+=6;i+=1
 for w in record['wheels']:
  if r['path'].endswith(w['name']+'_1'):
   aa=[min(v0[j] for v0 in v)for j in range(3)];bb=[max(v0[j] for v0 in v)for j in range(3)]
   center=[(x+y)/2 for x,y in zip(aa,bb)];radii=[(bb[j]-aa[j])/2 for j in (0,2)]
   tags=set(raw[k*68+4] for k in range(start,i));assert len(tags)==1
   # Rounded metadata joint centers and geometric bounds midpoint needn't match exactly; separate.
   assert math.dist(center,w['pos'])<.004
   wheel.append({'name':w['name'],'triangles':n,'first_triangle':start,'legacy_tag':tags.pop(),'source_joint_xyz_m':w['pos'],'source_geometry_bbox_mid_xyz_m':center,'source_geometry_radii_x_z_m':radii,'joint_bbox_mid_difference_m':math.dist(center,w['pos']),'native_joint_xyz_m':[(w['pos'][0]-cx)*scale,(w['pos'][2]-floor)*scale,-(w['pos'][1]-cy)*scale]})
assert i==count and len(wheel)==4 and len({w['legacy_tag']for w in wheel})==4 and exact==count
assert geochk+uvchk==count*15
front_track=abs(record['wheels'][0]['pos'][1]-record['wheels'][1]['pos'][1])
rear_track=abs(record['wheels'][2]['pos'][1]-record['wheels'][3]['pos'][1])
wb=record_wb
# Geometry AABB width may include mirrors; excluded from decisive fit interval.
# Nominal tyre outer diameter uses published size and nominal formula (NOT measured rolling diameter).
tyre_nominal=(16*25.4+2*205*.85)/1000
comparators={
 'SWB_22_deluxe_BE741GRMDFAA_FAB':{'length':6.990,'height':2.755,'wheelbase':3.995,'front_track':1.665,'rear_track':1.505,'width_body_no_mirrors':2.070,'tyre_nominal_diameter':tyre_nominal,'source':'https://www.fuso.com.au/contentassets/c0dabe06d34e493c9de120d775e26223/rosa_22_deluxe.pdf#page=4'},
 'LWB_25_standard_BE741JRMBFAA_FAB':{'length':7.730,'height':2.755,'wheelbase':4.550,'front_track':1.655,'rear_track':1.495,'width_body_no_mirrors':2.070,'tyre_nominal_diameter':tyre_nominal,'source':'https://www.fuso.com.au/contentassets/119ded9fadd842089ba58e2d5182728c/rosa_25_standard.pdf#page=4'}}
source_dim={'length':dim[0],'height':dim[2],'wheelbase':wb,'front_track':front_track,'rear_track':rear_track,'tyre_geometric_diameter':2*sum(x['source_geometry_radii_x_z_m'][1]for x in wheel)/4,'full_bbox_width':dim[1]}
# The necessary test is length, height, wheelbase, tracks; exclude tyre and ambiguous widths.
# At an illustrative 2% relative residual allowance (not an OEM tolerance), each dimension defines a scale interval.
fit={}
for k,q in comparators.items():
 r={n:q[n]/source_dim[n]for n in ('length','height','wheelbase','front_track','rear_track')}
 lo=max(v*.98 for v in r.values());hi=min(v*1.02 for v in r.values())
 minr=min(r.values());maxr=max(r.values())
 s=2*minr*maxr/(minr+maxr)
 error={n:s/v-1 for n,v in r.items()}
 # Exact minimax scale for relative dimension errors; necessary minimum largest error.
 assert lo>hi and math.isclose(max(abs(v) for v in error.values()),(maxr-minr)/(maxr+minr),abs_tol=1e-12)
 fit[k]={'oem':q,'ratios':r,'interval_2pct':{'lo':lo,'hi':hi,'nonempty':False},'minimax_scale':s,'minimax_worst_relative_error':max(abs(v)for v in error.values()),'signed_relative_error_by_dimension':error,'native_display_scaled_dimensions':{n:source_dim[n]*scale for n in r},'display_relative_error_by_dimension':{n:source_dim[n]*scale/q[n]-1 for n in r}}
result={'classification':'SOURCE_SCALE_CONFIRMED_OVERSIZE_RELATIVE_TO_TESTED_OEM_VARIANTS; OEM_BIND_HOLD','source_prop_hashes':source['source'],'source_bbox_m':{'min':a,'max':b},'source_wrapper_bbox_matches':True,'source_geometry_metrics':source_dim,'source_joint_metadata':wheel,'legacy_mesh':{'sha256':sha(p),'crc32':crc,'count':count,'scale_m_per_source_m':scale,'native_frame':'x forward,y up,z right','origin_shift_source_xyz':[cx,cy,floor],'geometry_float_values_checked':geochk,'UV_float_values_checked':uvchk,'exact_bitwise_triangles':exact,'max_roundoff_m':err,'native_bbox_min':native_min,'native_bbox_max':native_max,'native_WB_m':wb*scale,'native_front_track_m':front_track*scale,'native_rear_track_m':rear_track*scale},'comparators':fit,'nominal_tyre_formula_m':tyre_nominal,'admission':{'source_unit_mapping':True,'exact_native_display_mapping':True,'real_vehicle_dynamics':False,'production_geometry':False,'new_car_credit':0,'reason':'Original source unit/scale pinned; no scalar fits tested OEM dimensions. Do not warp wheels/body or bind real mass or physics to these source assets.'}}
(HERE/'scale-proof.json').write_text(json.dumps(result,indent=2,sort_keys=True)+'\n')
print('SOURCE meta dimensions',dim,'joint WB/tracks',wb,front_track,rear_track)
print('NATIVE bitwise triangle matches',exact,'XYZ floats',geochk,'UV floats',uvchk,'scale',scale,'WB',wb*scale,'front/rear tracks',front_track*scale,rear_track*scale)
for k,q in fit.items():print(k,'minimax scale',q['minimax_scale'],'worst relative error',q['minimax_worst_relative_error'],'2% allowable interval',q['interval_2pct'])

import csv,json
from pathlib import Path
A=Path(__file__).parent;m=json.load(open(A/'proof/shared-profiles.json'));r=list(csv.DictReader(open(A/'proof/native-profile-materials.csv')))
mapa={0:'P01_PASSENGER_LAMINATE',6:'P02_TAXI_MPV_LAMINATE',7:'P03_COMMERCIAL_VAN_TRUCK_LAMINATE',4:'P04_BUS_ENHANCED_SAFETY_LAMINATE',5:'P05_RAIL_THICK_LAMINATE',8:'P06_CABLE_CAR_LAMINATE',1:'P08_SIDE_REAR_TEMPERED',9:'P09_CLASSIC_CLEAR_LAMINATE'}
for i,p in mapa.items():
 d=m[p];exp=[(x,s)for x,s in zip(d['thickness_m'],d['sigma_per_m'])if x];got=[(float(x['thickness_m']),[float(x[k])for k in ['sigma_r_m','sigma_g_m','sigma_b_m']]) for x in r if int(x['native_profile'])==i]
 assert exp==got,(i,exp,got);print(i,p,len(got),sum(x[0] for x in got))
print('MATCH all 8 shared Blender nominal profile parameter arrays; P07 aircraft excluded; privacy/poly extra explicit native templates')

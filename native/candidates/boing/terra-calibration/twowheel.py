import json,math
from pathlib import Path
P=Path('/tmp/teef-terra-runtime')
S=json.load(open('/tmp/teef-doors-road/inventory.json'))
def source(name):return next(x for x in S if x['name']==name)
def vecmid(b):return [(a+c)/2 for a,c in zip(*b)]
def shape(r,pattern):return next(x for x in r['objects'] if pattern in x['name'])
rows=[]
for n,kg,power,cutoff,fr,rr,seat,desc in [
('LimeBike-20inch.blend',43,250,25,'front wheel | crowned casing','rear wheel | crowned casing','Ergonomic saddle','Australian LimeBike official regional specification; 20-inch asset is source-informed variant; not UK legal or exact generational certificate'),
('Lime-bike-Gen4.blend',40,250,25,'Front wheel | crowned casing','Rear wheel | crowned casing','Anatomical saddle','Australian Gen4 e-bike regional specification; UK game baseline, not certified identical hardware'),
('Lime-scooter-Gen4.blend',30.5,500,20,'Front wheel / 12in | crowned casing','Rear wheel / 10in | crowned casing','Non-slip deck insert','Australian Gen4 e-scooter regional specification; not assumption UK operating limit')
]:
 r=source(n);front=shape(r,fr);rear=shape(r,rr);anchor=shape(r,seat)
 xa=vecmid(anchor['bb']);axf=vecmid(front['bb'])[0];axr=vecmid(rear['bb'])[0];W=axf-axr;standing='scooter'in n
 # Rider COM estimated from actual anchor, not measured anatomical aggregate; chassis COM remains a prior.
 rx=xa[0]+(.08 if standing else .04);rh=anchor['bb'][1][2]+(.88 if standing else .25);cx=(axf+axr)/2;ch=.36 if not standing else .25
 M=kg+75;x=(kg*cx+75*rx)/M;h=(kg*ch+75*rh)/M;g=9.80665;Ff=M*g*(x-axr)/W;Fr=M*g-Ff
 mu=[.75,.45];a=[min(m*g,g*(axf-x)/h)for m in mu];speed=15/3.6
 rows.append(dict(id=n,sha256=r['sha256'],source='https://www.li.me/en-au/nsw-fair-trading-vehicle-information',status='REFERENCE_SCENARIO_HOLD',market_basis=desc,curb_kg=kg,incremental_75kg=75,gross_kg=M,continuous_power_w=power,peak_torque_nm=None,assist_cutoff_kmh_reference=cutoff,source_wheelbase_m=W,source_front_radius_m=(front['bb'][1][2]-front['bb'][0][2])/2,source_rear_radius_m=(rear['bb'][1][2]-rear['bb'][0][2])/2,anchor_object=anchor['name'],anchor_bbox_source_m=anchor['bb'],rider_com_m_assumption=[rx,0,rh],unladen_com_m_assumption=[cx,0,ch],combined_com_m=[x,0,h],static_normal_N=[Ff,Fr],grip_mu_scenario={'dry':mu[0],'wet':mu[1]},braking_cap_mps2_scenario=a,stop_distance_15kmh_m=[speed*speed/(2*z)for z in a],power_mass_w_per_kg=power/M,braking='provider confirms efficient braking system, actual torque/friction unknown',suspension='pneumatic wheel compliance, source described enhanced pneumatic tyres' if standing else 'tyre compliance and rigid frame proxy; actual stiffness/damping unknown',cutoff_policy='manufacturer regional assist reference separate from authored gameplay modified/stock speed overrides; do not call 40mph OEM'))
r=source('V05-Square-Mile-Civic-Response.blend')
rows.append(dict(id=r['name'],sha256=r['sha256'],source='https://www.gazellebikes.com/nl-be/fietsen/classic',status='REFERENCE_ONLY_HOLD',market_basis='Gazelle Classic comparator 21.6–22.1kg; actual CARLA Omafiets unspecified size/trim',curb_kg_range=[21.6,22.1],gross_kg_range=[96.6,97.1],incremental_75kg=75,motor_power_w=0,human_crank_power_w_scenario=[150,350],peak_torque_nm=None,source_anchors='not isolated; actual source Regions include non-wheel geometry, no seat point verified',suspension='rigid steel front fork from manufacturer reference; no calibrated tyre stiffness',tyre_reference='40-635 from German Classic product listing, exact asset not verified',grip_mu_scenario={'dry':.75,'wet':.45},native_runtime='pedal cadence system to consume profile after source anchors and grip calibration'))
r=source('V06-Square-Mile-Civic-Response.blend')
rows.append(dict(id=r['name'],sha256=r['sha256'],source='https://storage.kawasaki.eu/repository/be/nl-BE/Brochures_2020/Ninja_Supersport_brochure_2020_PDF_3.pdf#page=28',status='REFERENCE_ONLY_HOLD',market_basis='2020 Ninja 400 comparator; CARLA vehicle.kawasaki.ninja mesh does not establish variant, do not combine with 2023 37Nm/167kg',curb_kg=168,gross_kg=243,incremental_75kg=75,power_w=33400,torque_nm=38,torque_rpm=8000,peak_power_rpm=10000,reference_wheelbase_m=1.37,reference_seat_height_m=.785,tyres=['110/70R17','150/60R17'],suspension='41mm telescopic fork and rear linked gas shock, spring/damping not published',brakes='310mm front and 220mm rear discs, ABS comparator',source_anchors='no exact rider COM verified; no calibrated numerical wheel-load/handling claim',power_mass_w_per_kg=33400/243,grip_mu_scenario={'dry':.9,'wet':.55}))
for r in rows:
 if 'static_normal_N'in r:assert abs(sum(r['static_normal_N'])-r['gross_kg']*9.80665)<1e-7
(P/'two-wheel-profiles.json').write_text(json.dumps(rows,indent=2))
for x in rows: print(x['id'],x.get('gross_kg',x.get('gross_kg_range')),x.get('static_normal_N'),x.get('braking_cap_mps2_scenario'),x['status'])

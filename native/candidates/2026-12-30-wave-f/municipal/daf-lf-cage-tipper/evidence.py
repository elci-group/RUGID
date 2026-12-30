from pathlib import Path
import json,hashlib,math
D=Path(__file__).resolve().parent;R=Path('/tmp/waste-wave-dec30')
def H(p):return hashlib.sha256(p.read_bytes()).hexdigest()
sources={'award':json.loads((R/'delta-notice-receipt.json').read_text()),'supplier_comparator':{'url':'https://www.tipmaster.co.uk/product/daf-lf-7-5-ton-caged-tipper/','sha256':H(R/'tipmaster-product.html'),'bytes':(R/'tipmaster-product.html').stat().st_size,'body_spec':{'chassis':'DAF LF Euro 6','engine':'3.8 litre diesel, 156 hp','transmission':'six-speed manual','wheelbase_m':3.15,'floor_and_headboard':'steel','side_structure':'steel box section','grid_nominal_m':.0508,'body_drive':'underfloor electrohydraulic tipping','rear':'barn doors and 1000 kg stated dump-over tail lift','sheeting':'Harsh electric sheeting; rolled sheet only shown in model'}},'hackney_confirmed':{'contract':27807,'units':12,'vehicle_class':'7500kg caged tippers with tail lift','supplier':'DAF Trucks Limited','award_date':'2025-12-17','value_gbp':1148700,'publication_date':'2026-03-20','council_decision':'https://hackney.moderngov.co.uk/ieIssueDetails.aspx?IId=52802&Opt=3&PlanId=0','limit':'Award does not confirm the depicted LF/its supplier body, wheelbase, load rating, actual delivery or livery.'},'images':[],'other_oem':dict(json.loads((R/'daf-receipt.json').read_text()),exclusion='The separate DAF XB 190 FA 7.5t OEM sheet is NOT a specification for this LF comparator or proven Hackney vehicle. No XB dimensions or powertrain figures imported.')}
for p in sorted(R.glob('Daf-*.jpg')):
 sources['images'].append(dict(file=p.name,url='https://www.tipmaster.co.uk/wp-content/uploads/2025/03/'+p.name,bytes=p.stat().st_size,sha256=H(p),size=[798,466],disposition='Viewed as reference only, not redistributed'))
assert all(x in (R/'tipmaster-product.html').read_text() for x in ['3150 mm','156 HP','1000 kg','barn doors'])
(D/'source-evidence.json').write_text(json.dumps(sources,indent=2))
# Single-photo approximate longitudinal cross-ratio from stock image #2.
# Points manually read off its 798x466 image. Non-coplanarity is a dominant uncertainty.
ux0,ux1=202,405
a=(227,116);b=(535,70);c=(227,289);d=(535,320)
m1=(b[1]-a[1])/(b[0]-a[0]);m2=(d[1]-c[1])/(d[0]-c[0])
v=(c[1]-m2*c[0]-a[1]+m1*a[0])/(m1-m2)
def axle(x):return 3.15*(ux1-v)*(x-ux0)/((ux1-ux0)*(x-v))
P={'source':sources['images'][0]['file'],'basis':'Stock image #2; manual near-side axle-centre horizontal pixels and intersections of longitudinal near-side top rail and lower bed edge. No extrinsics, exact coplanarity or distortion correction. Descriptive check, not survey. Errors include axle inset vs cage plane.','axle_px':[ux0,ux1],'top_rail_px':[a,b],'bed_edge_px':[c,d],'vanishing_x_px':v,'relative_to_front_axle_m':{'photo_front_approx':axle(227),'photo_rear_approx':axle(535),'model_front_post':.644,'model_rear_post':4.260},'direct_pitch_basis':'2 inch mesh from supplier; modelling interprets nominal aperture as 50.8 mm centre pitch. Actual wire diameter / clear aperture unknown.'};(D/'photo-fit.json').write_text(json.dumps(P,indent=2))
print(P)

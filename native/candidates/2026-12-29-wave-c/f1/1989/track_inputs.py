import json,hashlib
from pathlib import Path
p=Path(__file__).parent
v=json.loads((p/'verification.json').read_text());q=json.loads((p/'planform-measurement.json').read_text());g=json.loads((p/'geometry-receipt.json').read_text())
assert v['master_sha256']==g['blend_sha256']==hashlib.sha256((p/'TEEF-F1-1989-Racing-Plum.blend').read_bytes()).hexdigest() and all(t['pass']for t in v['tests'])
w=v['wheel_mesh_measurements'];f,fr,r,rr=w
xs=[1989,f['c'][0]-r['c'][0],f['c'][1]-fr['c'][1],r['c'][1]-rr['c'][1],f['radius'],r['radius'],g['mesh_measurement']['projected_frontal_area_m2'],q['front_union_area_m2'],q['front_span_m'],q['rear_union_area_m2'],q['rear_span_m'],q['floor_union_area_m2'],f['width'],r['width']]
(p/'geometry-1989-model.txt').write_text(' '.join(map(str,xs))+'\n')

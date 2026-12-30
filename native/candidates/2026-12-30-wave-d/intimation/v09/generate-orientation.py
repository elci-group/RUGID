# Generate exact source endpoint frame proxy table from independent catalogue.
from pathlib import Path
import json,hashlib
p=Path('joint-orientation.json');d=json.loads(p.read_text())
out=['#pragma once','// Source endpoint frames only; not measured anatomical pivots.','struct NativeFrameProxy{unsigned slot;V a,b,x,y,z;};','inline const std::array<std::array<NativeFrameProxy,42>,10> orientationFrames={{']
def v(a):return '{'+','.join(f'{float(x):.10g}f' if float(x)!=int(x) else str(int(x))+'.f' for x in a)+'}'
for actor,f in sorted(d['actor_frames'].items()):
 rows=sorted(f['frames'].values(),key=lambda r:r['slot'])
 assert len(rows)==42 and [r['slot'] for r in rows]==list(range(1,43))
 out.append(' {{')
 for r in rows:out.append(' {'+str(r['slot'])+','+','.join(v(x) for x in [r['source_start_m'],r['source_end_m'],*r['frame_xyz']])+'},')
 out.append(' }},')
out.extend(['}};','inline const char* orientationSourceSHA="'+hashlib.sha256(p.read_bytes()).hexdigest()+'";'])
old=Path('patched/orientation-native.hpp').read_text()
check=old[old.index('inline bool orientationBankValid()'):]
Path('patched/orientation-native.hpp').write_text('\n'.join(out)+'\n\n'+check)

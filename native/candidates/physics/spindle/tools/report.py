import pathlib as P,csv,statistics as st
p=P.Path(__file__).resolve().parent.parent
e=p/'evidence'
kv=lambda s:dict(x.split('=',1) for x in s.split()[1:])
cases=[]
for line in (e/'solver-benchmark.txt').read_text().splitlines():
 if line.startswith('case '):
  cases.append(kv(line));cases[-1]['stage']=[]
 elif line.startswith('stage='):
  cases[-1]['stage'].append(kv('prefix '+line))
 elif line.startswith('result '):
  cases[-1].update(kv(line))
assert len(cases)==11 and all('digest' in c for c in cases)
wet=[c for c in cases if c['wet_weather']=='true' and c['material'].startswith('polyester')]
fetch=lambda c,k: [float(a[k]) for a in c]
mid=lambda c,k: st.median(fetch(c,k))
dry=next(c for c in cases if c['wet_weather']=='false')
cotton=next(c for c in cases if c['material'].startswith('cotton'))
lines=[
 '# Spindle: variable-weather flag benchmark','',
 'Linux, AMD EPYC 9V74; solver pinned to CPU 8 on a shared VM. Each test uses a 1.5 m × 1.0 m flag at 120 Hz. Each resolution has three trials, with 1,440 timed updates each. The CPU percentiles below are the median of the three per-trial percentiles, not a pooled distribution. Across-trial max is provided separately.','',
 '| Cloth grid | Vertices | Triangles | Solver heap | Median per step | P95 | P99 | Worst across trials |',
 '|---:|---:|---:|---:|---:|---:|---:|---:|',
]
for grid in ['25x17','49x33','73x49']:
 c=[x for x in wet if x['grid']==grid];a=c[0]
 assert len({x['digest'] for x in c})==1 and all(float(x['max_pin_error_m'])==0 for x in c)
 lines.append(f"| {grid.replace('x',' × ')} | {a['vertices']} | {a['triangles']} | {int(a['heap_bytes'])/1024:.0f} KiB | {mid(c,'median_ms'):.2f} ms | {mid(c,'p95_ms'):.2f} ms | {mid(c,'p99_ms'):.2f} ms | {max(fetch(c,'worst_ms')):.2f} ms |")
ref=[x for x in wet if x['grid']=='49x33']
lines+=['',f"At 49 × 33, the polyester flag weighs {float(ref[0]['stage'][0]['mass_g']):.0f} g dry, {float(ref[0]['stage'][2]['mass_g']):.0f} g at the end of the rain stage and {float(ref[0]['stage'][3]['mass_g']):.0f} g after the accelerated drying fixture. Material-dependent motion was checked under identical wind: phase-end coordinates and vertex digests differ for wet polyester, dry polyester and wet cotton. The pinned edge moved exactly 0 m in all trials. Mean per-frame axial RMS error was {float(ref[0]['mean_axial_rms_pct']):.2f}%; the worst sampled single-edge error was {float(ref[0]['max_sampled_axial_pct']):.2f}%, so this is not calibrated cloth strain. The 73 × 49 run suffered worse tail times without demonstrating better strain convergence. Use 49 × 33 for this close-up and test 25 × 17 for distance or several flags.",'',
'| 49 × 33 control | Peak wetness | Mass at end of rain stage | Final corner XYZ (m) | Vertex digest |',
'|---|---:|---:|---|---|']
for c in [ref[0],dry,cotton]:
 a=c['stage'][3];label=('Polyester (rain)' if c==ref[0] else 'Polyester (dry control)' if c==dry else 'Cotton canvas (rain)')
 lines.append(f"| {label} | {float(c['max_wet']):.2f} | {float(c['stage'][2]['mass_g']):.1f} g | {a['end_x']}, {a['end_y']}, {a['end_z']} | `{c['digest']}` |")
lines+=['','## Native display A/B (20 weather poses per mode)',
'Same geometry and camera, same pole and 12,416 triangles in the scene (3,072 flag triangles). Only lighting on the flag was toggled. CPU staging includes flag normal calculation, vertex colours and draw-packet insertion; it does not include the solver. Draw + finish is whole-scene submission/wait on llvmpipe, not physical GPU profiling.',
'','| Run | Staging off / on, medians | ES2 draw + finish off / on, medians |',
'|---|---:|---:|']
for mode in ['live','replay']:
 s=(e/(mode+'.csv')).read_text().splitlines();idx=next(i for i,x in enumerate(s) if x.startswith('frame,'))
 ls=list(csv.DictReader(s[idx:])); assert len(ls)==40
 a,b=([r for r in ls if int(r['lit'])==j] for j in (0,1))
 assert all(int(r['off_flag_delta'])==0 for r in ls)
 assert all(int(r['light_hits'])==1617 for r in b)
 order=lambda r:[float(r[k]) for k in ('cloth_submit_ms','whole_es2_finish_ms')]
 v=[list(map(st.median,zip(*(order(x) for x in r)))) for r in (a,b)]
 if mode=='live': lo,hi=min(fetch(b,'pixels_vs_unlit')),max(fetch(b,'pixels_vs_unlit'))
 lines.append(f'| {mode.capitalize()} | {v[0][0]:.3f} / {v[1][0]:.3f} ms | {v[0][1]:.2f} / {v[1][1]:.2f} ms |')
lines+=['',f'Every pair passed matching geometry hashes and containment inside an independently drawn depth-tested flag mask (0 off-flag pixel changes). The live comparison changed {lo:,.0f}–{hi:,.0f} flag pixels per pose. All eight exported native live images matched the separate SPN1 replay byte-for-byte. Draw + finish varied by run and should not be treated as a LUMINAR-only cost. See the raw timing and test outputs in `evidence/`.','']
(p/'BENCHMARK.md').write_text('\n'.join(lines))

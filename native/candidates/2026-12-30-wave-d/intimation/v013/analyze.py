import numpy as np,re,json,glob,os
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
base=Path('final'); cases={}
for p in sorted(base.glob('trace-*.csv')):
 a=np.genfromtxt(p,delimiter=',',names=True)
 case=p.stem.removeprefix('trace-')
 v,who=map(int,case.split('-'))
 log=base/(f'render-{v}-{who}.log' if (base/f'render-{v}-{who}.log').exists() else f'run-{v}-{who}.log')
 lines=log.read_text().splitlines()
 metrics=dict(re.findall(r'(\w+)=([-\d.eE]+)(?=\s|$)',next(l for l in lines if l.startswith('variant='))))
 joints=dict(re.findall(r'(\w+)=([-\d.eE]+)(?=\s|$)',next(l for l in lines if l.startswith('arm_rotation_max'))))
 k={n:float(x) for n,x in metrics.items()};k.update({n:float(x) for n,x in joints.items()})
 k.update(head_side_mm_range=[float(a['head_side_m'].min()*1000),float(a['head_side_m'].max()*1000)],arm_bend_deg_range=[float(min(a['arm0_forearm_bend_deg'].min(),a['arm1_forearm_bend_deg'].min())),float(max(a['arm0_forearm_bend_deg'].max(),a['arm1_forearm_bend_deg'].max()))],arm_forward_range_m=[float(min(a['arm0_swing_forward'].min(),a['arm1_swing_forward'].min())),float(max(a['arm0_swing_forward'].max(),a['arm1_swing_forward'].max()))],wrist_bend_deg_max=float(max(a['wrist0_bend_deg'].max(),a['wrist1_bend_deg'].max())),arm_swing_correlation=float(np.corrcoef(a['arm0_swing_forward'],a['arm1_swing_forward'])[0,1]))
 cases[case]=k
a=[np.genfromtxt(base/f'trace-{i}-8.csv',delimiter=',',names=True) for i in range(3)]
gate=int(np.flatnonzero(a[1]['gate'])[0]);assert gate==129
for i in [0,2]:assert np.array_equal(a[1][:gate],a[i][:gate])
# Count actual planned arm endpoints and near mesh; one full near source mesh per accepted sample.
keys=['valid','actual_vertices','steps','rejected','AABB_overlap']
summary={k:sum(v[k] for v in cases.values()) for k in keys}
summary.update(cases=len(cases),minimum_clearance_m=min(v['obstacle_clearance'] for v in cases.values()),max_arm_tick_deg=max(v['arm_rotation_max_tick_deg'] for v in cases.values()),max_knee_flex_deg=max(v['maximum_knee_flex_deg'] for v in cases.values()),max_hinge_residual_deg=max(v['max_hinge_residual_deg'] for v in cases.values()),max_source_length_error_m=max(v['segment_length_error_m'] for v in cases.values()),max_wrist_bend_deg=max(v['wrist_bend_deg_max'] for v in cases.values()),min_head_side_mm=min(v['head_side_mm_range'][0] for v in cases.values()),max_head_side_mm=max(v['head_side_mm_range'][1] for v in cases.values()),pre_event_exact_ticks=gate)
at=[float(d['x'][np.argmin(abs(d['z']-7.1))]) for d in a];summary['x_near_gate_m']=at;summary['changed_routes_lateral_separation_m']=abs(at[1]-at[2])
json.dump({'summary':summary,'cases':cases},open('qualification.json','w'),indent=2)
print(json.dumps(summary,indent=2))
# Chart tracks of same body and environment, counterfactual barrier variants.
im=Image.new('RGB',(1500,1060),'#102028');d=ImageDraw.Draw(im)
font='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
def ft(size):return ImageFont.truetype(font,size)
def title(x,y,t,s=22,c='#edf4f2'):d.text((x,y),t,font=ft(s),fill=c)
title(40,30,'RUGID  /  INTIMATION 0.13',38);title(42,85,'One destination. One controller. Three different worlds.',24,'#a4c8c8')
for v in range(3):
 x0=50+v*490
 color=['#a7c4d0','#78dcb3','#efb46c'][v]
 d.rounded_rectangle((x0,145,x0+450,960),20,fill='#172e36')
 label=['CONTROL','BARRIER ON RIGHT','BARRIER ON LEFT'][v];title(x0+22,170,label,23,color)
 def pt(x,z):return (x0+225+x*75,905-z*45)
 for z in range(0,16,2):
  xx,yy=pt(-2.5,z);d.line((xx,yy,pt(2.5,z)[0],yy),fill='#29434a');title(x0+8,yy-8,str(z)+'m',12,'#8ba9ad')
 def box(x,z,hx,hz,c):
  d.rectangle([pt(x-hx,z+hz),pt(x+hx,z-hz)],fill=c)
 box(-.62,2.8,.47,.2,'#528ab2');box(.66,11.7,.48,.2,'#528ab2')
 if v:box(.65 if v==1 else -.65,7.1,.62,.2,'#d79b50')
 arr=a[v];path=[pt(x,z) for x,z in zip(arr['x'],arr['z'])];d.line(path,fill=color,width=6)
 for i in [0,gate,len(arr)-1]:
  x,y=path[i];d.ellipse((x-6,y-6,x+6,y+6),fill='#fff2d0')
 title(x0+20,930,f'Gate crossing X: {at[v]:+.2f} m',18,color)
title(42,987,f"Identical first {gate} ticks  •  changed routes separate by {abs(at[1]-at[2]):.2f} m at gate  •  no preauthored pose samples",21,'#b3d6d2')
im.save('RUGID-Intimation-Route-Comparison.png')

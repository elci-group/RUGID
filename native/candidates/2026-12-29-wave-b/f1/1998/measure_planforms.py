import bpy,json,numpy as np,math
from pathlib import Path
P=Path(__file__).resolve().parent
bpy.context.scene.frame_set(1)
def area(objects,pix=.002):
 vs=[(o,[o.matrix_world@v.co for v in o.data.vertices]) for o in objects]
 pts=[p for o,v in vs for p in v];xmin=min(p.x for p in pts)-pix;ymin=min(p.y for p in pts)-pix
 X=np.arange(xmin,max(p.x for p in pts)+pix,pix);Y=np.arange(ymin,max(p.y for p in pts)+pix,pix)
 mask=np.zeros((len(Y),len(X)),dtype=bool)
 for o,v in vs:
  o.data.calc_loop_triangles()
  for t in o.data.loop_triangles:
   a,b,c=(v[i] for i in t.vertices);den=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x)
   if abs(den)<1e-10:continue
   lo=max(0,int(math.floor((min(a.x,b.x,c.x)-xmin)/pix)));hi=min(len(X),int(math.ceil((max(a.x,b.x,c.x)-xmin)/pix))+1)
   lz=max(0,int(math.floor((min(a.y,b.y,c.y)-ymin)/pix)));hz=min(len(Y),int(math.ceil((max(a.y,b.y,c.y)-ymin)/pix))+1)
   xx=X[lo:hi][None,:]-a.x;yy=Y[lz:hz][:,None]-a.y
   u=(xx*(c.y-a.y)-yy*(c.x-a.x))/den;w=((b.x-a.x)*yy-(b.y-a.y)*xx)/den
   mask[lz:hz,lo:hi]|=(u>=0)&(w>=0)&(u+w<=1)
 return float(mask.sum()*pix*pix)
front=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Front wing fixed mainplane','Front wing fixed upper flap'))]
rear=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith(('Rear wing fixed lower profile','Rear wing fixed upper flap','Rear wing fixed supporting beam'))]
print([o.name for o in front],[o.name for o in rear])
floor=[o for o in bpy.data.objects if o.type=='MESH' and o.name.startswith('1998 single connected stepped underfloor')];span=lambda obs:max((o.matrix_world@v.co).y for o in obs for v in o.data.vertices)-min((o.matrix_world@v.co).y for o in obs for v in o.data.vertices);r={'front_span_m':span(front),'rear_span_m':span(rear),'resolution_m':.002,'floor_union_area_m2':area(floor),'front_selected_objects':[o.name for o in front],'rear_selected_objects':[o.name for o in rear],'front_union_area_m2':area(front),'rear_union_area_m2':area(rear),'note':'Actual horizontal projected union area for lifting-element meshes; excludes pylons/plates; aerodynamic effective area remains independent.'}
(P/'planform-measurement.json').write_text(json.dumps(r,indent=2))
print(r)

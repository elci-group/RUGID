import bpy,sys,collections,pathlib,json
R=pathlib.Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'scripts'));from parts import load
D,groups=load();source=collections.Counter();actual=collections.Counter()
q=lambda x:tuple(round(t*1e5) for t in x)
for k,g,tri,lo,hi,a,fs,mi in groups:
 for t in tri:
  keys=[]
  for i in fs[t]:
   x,y,z=a['POSITION'][i];u,v=a['TEXCOORD_0'][i];keys.append(q((x,-z,y,u,1-v)))
  source[k,tuple(sorted(keys))]+=1
for o in bpy.context.scene.objects:
 if 'source_primitive' not in o:continue
 d=o.data;d.calc_loop_triangles()
 for t in d.loop_triangles:
  keys=[q((*(o.matrix_world@d.vertices[i].co),*d.uv_layers[0].data[li].uv)) for i,li in zip(t.vertices,t.loops)]
  actual[o['source_primitive'],tuple(sorted(keys))]+=1
missing=sum((source-actual).values());extra=sum((actual-source).values());report=dict(missing=missing,extra=extra,corners=3*sum(source.values()),quantisation=1e-5,source_triangles=sum(source.values()),unchanged=(not missing and not extra),meaning='Joint triangle-corner multiset of XYZ and one source UV layer, source primitive by source primitive (proper glTF/Blender axis and UV conversion).')
(R/'QA/UV-corners.json').write_text(json.dumps(report,indent=2));print(report);assert report['unchanged']

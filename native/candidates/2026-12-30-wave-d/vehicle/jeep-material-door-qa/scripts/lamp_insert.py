# Original non-emissive game optics installed ahead of the two CARLA reflector discs.
# Outer lip and axis are sourced directly from each primitive 8 donor aperture. This is
# NOT a reconstruction of Jeep lamp engineering. The original backing and bezel remain unchanged.
import bmesh
lc=coll('03 | authored twin round reflector optics')
chrome,cp=plain('TM | PVD reflector · moulded carrier / aluminium / clear hardcoat',(.66,.73,.76),.118,.93);cp.inputs['Coat Weight'].default_value=.74;cp.inputs['Coat Roughness'].default_value=.08
rr,rp=plain('TM | lamp bezel · satin graphite over carrier',(.047,.054,.06),.31,.67)
mask,mp=plain('TM | lamp gasket · matte polymer',(.016,.021,.026),.64)
tip,tp=plain('TM | shield cap · anodised graphite',(.122,.129,.135),.23,.74)
pc,ppc=plain('TM | prismatic cover · optical polycarbonate / outer hardcoat',(.989,.995,1.0),.012);ppc.inputs['Transmission Weight'].default_value=1;ppc.inputs['IOR'].default_value=1.586;ppc.inputs['Coat Weight'].default_value=.2;ppc.inputs['Coat Roughness'].default_value=.02;ppc.inputs['Coat IOR'].default_value=1.49
mats={'reflector':chrome,'outer-bezel':rr,'gasket':mask,'shield':tip,'prismatic-cover':pc}
for k,g,ts,lo,hi,aa,faces,mi in groups:
 if k!=8:continue
 Y=-(lo[2]+hi[2])/2;Z=(lo[1]+hi[1])/2;base=hi[0]+.0005;R0=min(hi[2]-lo[2],hi[1]-lo[1])/2
 for part in mats:
  N=80 if part=='prismatic-cover' else 48
  # Self-closing revolved profiles, in multiples of measured aperture radius and mm X
  if part=='reflector':profile=[(.075,.6),(.30,1.8),(.48,4.0),(.66,7.6),(.82,11.9),(.955,16.4),(.955,15.9),(.82,11.4),(.66,7.1),(.48,3.5),(.30,1.3),(.075,.1)]
  elif part=='outer-bezel':profile=[(.97,15.7),(1.056,15.4),(1.07,13.8),(1.063,8.0),(1.048,7.4),(.97,8)]
  elif part=='gasket':profile=[(.947,16.55),(.964,16.9),(.988,16.5),(.993,15.4),(.978,15.0),(.949,15.5)]
  elif part=='shield':profile=[(.017,9.1),(.08,9.1),(.119,8.4),(.125,7.8),(.12,7.25),(.045,7.2),(.017,7.6)]
  else:profile=[(.002,22.7),(.18,22.5),(.36,21.95),(.54,21.0),(.72,19.7),(.87,18.0),(.947,16.9),(.947,15.85),(.87,16.95),(.72,18.65),(.54,19.95),(.36,20.90),(.18,21.45),(.002,21.65)]
  verts=[];faces=[];uvs=[]
  for i,(rad,mm) in enumerate(profile):
   for j in range(N):
    th=(j+(0.5 if part=='reflector' and i in (2,4,7,9) else 0))*2*math.pi/N;u=rad*math.cos(th);v=rad*math.sin(th)
    # Source-registered bowl sectors and pressed concentric cover microprisms, smooth external envelope.
    extra= .52*(j%2)*rad if part=='reflector' and 0<i<5 else .22*math.sin(36*th)*rad**1.5 if part=='prismatic-cover' and i>6 else 0.
    verts.append((base+(mm+extra)*.001,Y+u*R0,Z+v*R0));uvs.append((.5+.46*u,.5+.46*v))
  for i in range(len(profile)):
   i2=(i+1)%len(profile)
   for j in range(N):
    k2=(j+1)%N;A=i*N+j;B=i*N+k2;C=i2*N+k2;D=i2*N+j;faces.extend([(A,B,C),(A,C,D)])
  mesh=bpy.data.meshes.new('Lamp.'+part);mesh.from_pydata(verts,[],faces);mesh.update();bm=bmesh.new();bm.from_mesh(mesh);bmesh.ops.recalc_face_normals(bm,faces=bm.faces);bm.to_mesh(mesh);bm.free();mesh.update();mat=mats[part];mesh.materials.append(mat)
  uv=mesh.uv_layers.new(name='AssemblyProjection')
  for lp in mesh.loops:uv.data[lp.index].uv=uvs[lp.vertex_index]
  for poly in mesh.polygons:poly.use_smooth=part not in ('reflector','prismatic-cover')
  o=bpy.data.objects.new('Optic.Insert.'+('L' if Y>0 else 'R')+'.'+part,mesh);lc.objects.link(o);o.parent=root;o['authored_lamp_role']=part;o['axis_anchor_source']='donor primitive 8 component '+str(g);o['radius_reference_m']=R0;o['game_only']=True;o['material_stack']=mat.name

"""Source-exact discrete door-interference audit. Blender 4.x. No geometry writes."""
import bpy, json, pathlib, hashlib, math, collections, sys
from mathutils import Matrix
from mathutils.bvhtree import BVHTree
out=pathlib.Path(sys.argv[sys.argv.index('--')+1]); out.mkdir(exist_ok=True,parents=True)
p=pathlib.Path(bpy.data.filepath)
assert hashlib.sha256(p.read_bytes()).hexdigest()=='f84090a714ec6f234cf88596a6d469a67de6aaf5265ca439c39f1a32c2d9538d'
s=bpy.context.scene
src=sorted((o for o in s.objects if 'source_primitive' in o),key=lambda o:o.name)
assert len(src)==86
parents=[bpy.data.objects['Door.'+t] for t in ('FL','FR','RL','RR')]
assert all(all(x==0 for x in p.rotation_euler) for p in parents)
dep=bpy.context.evaluated_depsgraph_get()
def capture(obs,evaluated):
    v=[];f=[];own=[]
    for o in obs:
        x=o.evaluated_get(dep) if evaluated else o
        me=x.to_mesh() if evaluated else x.data
        me.calc_loop_triangles()
        off=len(v);v += [x.matrix_world@a.co for a in me.vertices]
        for t in me.loop_triangles:
            f.append(tuple(off+i for i in t.vertices));own.append(o.name)
        if evaluated: x.to_mesh_clear()
    return v,f,own
def bvh(v,f):return BVHTree.FromPolygons(v,f,all_triangles=True,epsilon=0)
def transform(v,pivot,angle):
    return [pivot+(Matrix.Rotation(angle,3,'Z')@(q-pivot)) for q in v]
def run(evaluated):
    results={}
    for p in parents:
        moving=[o for o in src if o.parent==p];fixed=[o for o in src if o.parent!=p]
        mv,mf,mo=capture(moving,evaluated);fv,ff,fo=capture(fixed,evaluated)
        ft=bvh(fv,ff);pivot=p.matrix_world.translation.copy()
        sign=1 if p['preview_open_deg']>0 else -1
        rest=set(bvh(mv,mf).overlap(ft));rows=[];new_union=set();groups=collections.Counter()
        for i in range(169):
            angle=i/4; rad=math.radians(sign*angle)
            pairs=set(bvh(transform(mv,pivot,rad),mf).overlap(ft))
            new=pairs-rest;new_union.update(new)
            for a,b in new:groups[(mo[a],fo[b])]+=1
            rows.append([angle,len(pairs),len(new),len(pairs&rest)])
        bad=[r[0] for r in rows if r[2]]
        cleanprefix=rows[0][0]
        for r in rows:
            if r[2]:break
            cleanprefix=r[0]
        # Compare the direct rigid transformation with actual Blender parent pose at the old every-7-degree checks.
        agreement=[]
        for deg in range(0,43,7):
            p.rotation_euler.z=math.radians(sign*deg);bpy.context.view_layer.update()
            sv,sf,so=capture(moving,evaluated);assert sf==mf and so==mo
            expected=transform(mv,pivot,math.radians(sign*deg))
            err=max((a-b).length for a,b in zip(sv,expected))
            x=set(bvh(sv,sf).overlap(ft))
            y=set(bvh(expected,mf).overlap(ft))
            agreement.append([deg,err,len(x^y),len(x-rest)])
        p.rotation_euler.z=0;bpy.context.view_layer.update()
        cv,cf,co=capture(moving,evaluated);assert cf==mf and co==mo
        closure=max((a-b).length for a,b in zip(cv,mv))
        assert closure==0
        results[p.name]={'moving_triangles':len(mf),'fixed_triangles':len(ff),'rest_pairs':len(rest),
            'first_new_flag_deg':bad[0] if bad else None,'last_unflagged_prefix_sample_deg':cleanprefix,
            'unflagged_nonzero_samples':sum(r[0]!=0 and r[2]==0 for r in rows),'flagged_samples':len(bad),
            'unique_new_pairs':len(new_union),'worst_new_sample':max(rows,key=lambda r:r[2]),
            'source_pair_sample_counts':[[a,b,n] for (a,b),n in groups.most_common(15)],
            'rigid_pose_agreement':agreement,'closure_error_m':closure,'rows':rows,
            'admission':'HOLD_DISCRETE_INTERFERENCE' if bad else 'HOLD_NO_CONTINUOUS_SWEEP'}
        print(evaluated,p.name,'first',bad[0] if bad else None,'samples',len(bad),'max',max(r[2] for r in rows),'closure',closure,flush=True)
    return results
result={'source_master_sha256':hashlib.sha256(pathlib.Path(bpy.data.filepath).read_bytes()).hexdigest(),
'method':'Exact donor rest geometry and evaluated shell separately; single leaf relative to all other donor components held closed. Rotations in .25 degree steps 0..42, new triangle overlap compared to exact same rest-pair baseline. Discrete BVH overlap flags, not penetration depth, continuous safety or physical hinge qualification. No source changed.',
'raw_source':run(False),'evaluated_shell':run(True)}
(out/'door-motion-audit.json').write_text(json.dumps(result,indent=2)+'\n')

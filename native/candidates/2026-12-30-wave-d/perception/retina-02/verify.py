#!/usr/bin/env python3
import pathlib,re,json,csv
D=pathlib.Path('.');log=(D/'mesh-final.log').read_text();native=(D/'native-final.log').read_text()
def vals(s):return dict(re.findall(r'(\w+)=([^\s]+)',s))
a=vals(next(x for x in log.splitlines() if x.startswith('all_source_triangles=')))
assert [int(a[k]) for k in ['all_source_triangles','opaque','unresolved','matched_oracle_rays','bvh_triangle_tests','exhaustive_triangle_tests']]==[34447,25159,9288,14055,375290,96830517]
assert float(a['max_depth_error_m'])<1e-10 and int(a['unresolved_actual_samples'])>0
d=vals(next(x for x in log.splitlines() if x.startswith('dynamic_frames=')));assert d['oracle_dynamic_rays']=='6220' and d['1_4_workers_exact']=='1' and d['delta_and_context_exact']=='1' and d['local_BLAS_reused']=='1' and d['world_bounds_refit']=='1'
for key in ['reverse_source_record_order_exact_variants=5','hidden_packet_equal=1','fixture_before_samples=0 after_samples=63','query_blocked=occluded query_revealed=visible','near_equal_chain_order_exact=1','unresolved_source_boundary_hidden_insertion_exact=1','concurrent_publications=60 concurrent_snapshot_observations=320','guard_checks=12','coplanar_tie_lowest_id=1']:assert key in log
m=[vals(x)for x in native.splitlines()if 'native_pixel_depth_probes=' in x];assert len(m)==2
for x in m:assert int(x['native_pixel_depth_probes'])==int(x['all_matches_2mm'])==3313 and x['missing_bvh']==x['missing_raster']==x['differing_depth']=='0' and x['stable_matches']==x['stable_surface_probes']
s=vals(next(x for x in native.splitlines() if x.startswith('source_opaque_triangles=')));assert s['source_opaque_triangles']=='5080' and s['target_source_face_samples_before']=='0' and 'target_source_face_samples_before=0 after=63' in native and s['replay_rgb_depth_exact']=='1'
assert 'native_rgb_input_exact_bytes=5529600' in native
trace=list(csv.DictReader((D/'dynamic.csv').open()));assert len(trace)==120 and all(int(t['target_samples'])==0 for t in trace[:30]) and all(int(t['target_samples'])>0 for t in trace[75:])
print(json.dumps({'scope':'actual source shelter triangles, unknown optical boundaries, native host fixture only','all_source':a,'dynamic':d,'native_depth':m,'native_fixture':s,'headless_log':log,'native_log':native},indent=2))

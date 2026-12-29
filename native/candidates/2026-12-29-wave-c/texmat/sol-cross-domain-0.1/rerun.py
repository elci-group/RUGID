import os,subprocess,pathlib,json,hashlib,concurrent.futures,re
P=pathlib.Path(__file__).resolve().parent;D=P/'proof'
env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=str(P/'source-assets/native-bank.bin'),TEEF_HUMAN_BANK=str(P/'source-assets/humans'))
def run(name,args,log=True,cwd=P,options=None):
 e=dict(env,**(options or {}))
 r=subprocess.run([str(P/'tests'/name),*args],env=e,cwd=cwd,capture_output=True,check=True)
 if log:(D/(name+("-"+args[-1] if args and args[-1] in ('raw','raw-off','normal','no-bank') else '')+'.log')).write_bytes(r.stderr+r.stdout)
 return r
def furniture():
 a=[str(P/'source-assets'/n)for n in ['park.dat','art.extra.raw','art.raw']]
 x=run('furniture-original',a+['raw'],False);y=run('furniture-merged',a+['raw-off'],False);z=run('furniture-merged',a+['raw'],False)
 mark=b'FURNITURE_RAW_V1\n';xb=x.stdout.split(mark,1)[1];yb=y.stdout.split(mark,1)[1];assert xb==yb
 old=(P/'src/furniture/candidate.log').read_bytes()
 assert z.stderr==old,(z.stderr[-200:],old[-200:])
 (D/'furniture-merged.log').write_bytes(z.stderr)
 return {'legacy_exact_bytes':len(xb),'legacy_sha256':hashlib.sha256(xb).hexdigest(),'isolated_candidate_log_exact':True}
def human():
 x=run('human-original',[]);y=run('human-merged',[]);ref=(P/'src/human/candidate.log').read_bytes()
 assert y.stderr+y.stdout==ref,(y.stdout[-250:],ref[-250:])
 def off(q):return [l for l in q.splitlines() if re.match(rb'^H\d.*-off tris=',l)]
 assert len(off(x.stdout))==11 and off(x.stdout)==off(y.stdout)
 return {'11_legacy_views_exact_hashes':True,'isolated_candidate_log_exact':True}
def wall():
 a=[str(P/'src/wall/facade-fixtures.bin')]
 x=run('wall-original',a+['raw'],False,P/'run');y=run('wall-merged',a+['raw'],False,P/'run')
 # startup line is included, must match as same 78-page bank.
 assert x.stdout==y.stdout,(len(x.stdout),len(y.stdout))
 z=run('wall-merged',a+['normal'],True,P/'run')
 ref=(P/'src/wall/native-extended.log').read_bytes()
 def normal(v): return re.sub(rb'sizeof_Tri=\d+',b'sizeof_Tri=SIZE',re.sub(rb'^TEEF TexMat v1: on .*\n',b'',v,flags=re.M))
 assert normal(ref)==normal(z.stdout)
 return {'isolated_candidate_log_exact_except_Tri_size_and_bank_startup':True,'merged_off_bytes_exact':len(x.stdout),'sha256':hashlib.sha256(x.stdout).hexdigest(),'raw_log':z.stdout.decode()[-1600:]}
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
 fs={n:pool.submit(f)for n,f in [('furniture',furniture),('human',human),('wall',wall)]}
 out={n:f.result()for n,f in fs.items()}
(D/'independent-rerun.json').write_text(json.dumps(out,indent=2))
print(json.dumps(out,indent=2))

import subprocess,os,zipfile,json,pathlib,hashlib
D=pathlib.Path(__file__).parent
Z='/tmp/sol-merge-1515/asset-input/TEEF-Pilot27-Exact-Neutral-Rest-Recovery-Kit.zip'
j=json.load(open(D/'kerb-audit.json'))
files=['surfaces.txt','kerbs.txt','lowered.txt','route-terrain.tld','railings.txt']
tmp=D/'fd-assets';tmp.mkdir(exist_ok=True)
fds=[];lines=[]
with zipfile.ZipFile(Z) as z:
 for n in files:
  fd=os.memfd_create('Wave10-'+n);fds.append(fd);os.write(fd,z.read('scene/assets/'+n));os.lseek(fd,0,os.SEEK_SET)
  a=tmp/n
  if a.is_symlink():a.unlink()
  a.symlink_to('/proc/self/fd/'+str(fd))
for i,r in enumerate(j['rows']):
 x,z=r['xz'];lines.append(f'{i} 0 -1 0 {x:.12f} {z:.12f}')
 if r['status']!='SOURCE_KERB_AND_ROLE_ADJACENCY_DIAGNOSTIC_ONLY':continue
 for q,s in enumerate(r['chain_samples']):
  x,z=s['xz'];lines.append(f'{i} {q+1} {s["source_segment"]} {s["parameter"]:.12f} {x:.12f} {z:.12f}')
  for k,v in enumerate(s['side_samples']):
   x,z=v['xz'];lines.append(f'{i} {100+4*q+k} -1 0 {x:.12f} {z:.12f}')
out=subprocess.check_output([D/'native',tmp],input=('\n'.join(lines)+'\n').encode(),pass_fds=tuple(fds))
out2=subprocess.check_output([D/'native',tmp],input=('\n'.join(lines)+'\n').encode(),pass_fds=tuple(fds))
assert out==out2
print(out.decode().splitlines()[0]);print('NATIVE EXACT REPEAT',len(lines),hashlib.sha256(out).hexdigest())
(D/'native-input.txt').write_text('\n'.join(lines)+'\n')
(D/'native-result.txt').write_bytes(out)
for n in files:(tmp/n).unlink()
tmp.rmdir()

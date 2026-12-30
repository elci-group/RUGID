#!/usr/bin/env python3
# Exact course/terrain from original Stage03 archive. The legacy Stage04
# route-surfaces header is supplied separately. No large extracted duplicates.
import os, pathlib, subprocess, sys, zipfile, json, hashlib
archive=pathlib.Path(sys.argv[1]); root=pathlib.Path(__file__).resolve().parent
files=['course.txt','assets/route-terrain.tld','assets/lowered.txt','assets/surfaces.txt','assets/kerbs.txt','assets/railings.txt']
run=root/'vfs'; run.mkdir(exist_ok=True); (run/'assets').mkdir(exist_ok=True)
fds=[]; hashes={}
with zipfile.ZipFile(archive) as z:
 for f in files:
  blob=z.read('vfs/'+f); hashes[f]=dict(bytes=len(blob),sha256=hashlib.sha256(blob).hexdigest())
  fd=os.memfd_create(pathlib.Path(f).name);os.write(fd,blob);os.lseek(fd,0,0);fds.append(fd)
  p=run/f
  if p.is_symlink():p.unlink()
  p.symlink_to(f'/proc/{os.getpid()}/fd/{fd}')
(root/'proof'/'course-inputs.json').write_text(json.dumps(hashes,indent=2)+'\n')
try:
  env=os.environ.copy()
  if len(sys.argv)>2:
   result=subprocess.run(sys.argv[2:],cwd=run,env=env)
   sys.exit(result.returncode)
finally:
 for f in files:(run/f).unlink()

from pathlib import Path
import os,sys,zipfile,subprocess,resource,struct,re,tempfile
D=Path(__file__).parent
CHAR=Path(os.environ.get('H06_CHARACTER_ROOT','/tmp/teef-character-rebuild-v02'))
MERGE=Path(os.environ.get('H06_MERGE_ROOT','/tmp/sol-merge-1515'))
en=os.environ.copy()
en.update(TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=str(MERGE/'source-assets/native-bank.bin'),TEEF_HUMAN_BANK=str(MERGE/'source-assets/humans'))
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
# The exact archived source is memory-backed. Never duplicate it on disk.
source=zipfile.ZipFile(CHAR/'TEEF-Character-0.2-Native-Qualification-HOLD.zip').read('native/H06.chruv.gz')
fd=os.memfd_create('source',0);os.write(fd,source);os.lseek(fd,0,0)
baseline=f'/proc/self/fd/{fd}'
with tempfile.TemporaryDirectory(dir='/dev/shm',prefix='h06-') as t:
 t=Path(t);prefix=str(t/'native');side=D/'H06-optical-uv-sidecar.bin'
 p=subprocess.run([str(D/'probe'),baseline,str(side),prefix],env=en,pass_fds=(fd,),capture_output=True,text=True)
 (D/'native.log').write_text(p.stdout+p.stderr)
 print(p.stdout,p.stderr,flush=True);p.check_returncode()
 os.lseek(fd,0,0)
 orig=side.read_bytes()
 def edit(at,data):return orig[:at]+data+orig[at+len(data):]
 bads={'wrong_magic':edit(0,b'NOPE'),'duplicate_face':edit(40,orig[12:16]),'out_of_bounds':edit(12,struct.pack('<I',26465)),'wrong_slot':edit(12,struct.pack('<I',0)),'nonfinite':edit(16,struct.pack('<f',float('nan'))),'wrong_pack_bin':edit(16,struct.pack('<f',.88)),'truncated':orig[:-1],'trailing':orig+b'A'}
 neg=[]
 for name,bad in bads.items():
  s=t/'bad';s.write_bytes(bad);os.lseek(fd,0,0)
  x=subprocess.run([str(D/'probe'),baseline,str(s),str(t/'rejected')],env=en,pass_fds=(fd,),capture_output=True)
  assert x.returncode<0 and b'Assertion' in x.stderr,(name,x.returncode,x.stderr)
  neg.append(name+' rejected')
 (D/'negative.log').write_text('\n'.join(neg)+'\n')
 subprocess.check_call([sys.executable,str(D/'review.py'),str(t),str(D)])

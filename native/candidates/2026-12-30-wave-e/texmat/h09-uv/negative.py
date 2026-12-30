import resource,struct,subprocess
from pathlib import Path
D=Path(__file__).parent
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
original=(D/'H09-optical-uv-sidecar.bin').read_bytes()
def edit(at,data):return original[:at]+data+original[at+len(data):]
bads={'wrong_magic':edit(0,b'NOPE'),'duplicate_face':edit(40,original[12:16]),'out_of_bounds':edit(12,struct.pack('<I',26242)),'wrong_slot':edit(12,struct.pack('<I',0)),'nonfinite':edit(16,struct.pack('<f',float('nan'))),'wrong_pack_bin':edit(16,struct.pack('<f',.88)),'truncated':original[:-1],'trailing':original+b'A'}
for name,bad in bads.items():
 p=D/'negative-sidecar.bin';p.write_bytes(bad)
 run=subprocess.run([str(D/'probe'),str(D/'H09-baseline.chruv.gz'),str(p),str(D/'rejected')],capture_output=True)
 assert run.returncode<0 and b'Assertion' in run.stderr,(name,run.stderr)
 print(name,'rejected')
p.unlink()

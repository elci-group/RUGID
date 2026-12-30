from pathlib import Path
import hashlib,zipfile
R=Path(__file__).resolve().parents[1];H=lambda b:hashlib.sha256(b).hexdigest()
src=[R/'NOTICE.md',R/'README.md',R/'C0579-Sprinter-W07.blend',R/'TEEF-C0579-Sprinter-Wave07-Review-R1.jpg',*map(R.joinpath,['source/record.json','source/CARLA-0.9.16-README.md','native/dependency-pins.sha256','native/run.sh','native/Sprinter.paint','native/Sprinter.meshz']),*sorted((R/'native/adapter').glob('*')),*(R/'QA'/n for n in ['75kg-static.json','archive.json','OEM-comparison.json','fresh-reopen.json','native-meta.json','final-native.log','sanitizer.log','source-components.txt','source-role-register.json']),*(R/'scripts'/n for n in ['archive_check.py','audit.py','build.py','guard-test.py','native_cook.py','occupancy.py','owners.py','parts.py','render.py','panel.py','package.py']),*(R/'proof'/n for n in ['native-frame.jpg','exterior.jpg','doors.jpg','driver.jpg'])]
assert all(f.is_file() for f in src);(R/'SHA256SUMS').write_text(''.join(H(f.read_bytes())+'  '+str(f.relative_to(R))+'\n' for f in sorted(src)));p=R/'TEEF-C0579-Sprinter-Wave07-HOLD-R1.zip'
with zipfile.ZipFile(p,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for f in sorted(src+[R/'SHA256SUMS']):z.write(f,str(f.relative_to(R)))
with zipfile.ZipFile(p) as z:assert z.testzip() is None and all(z.read(str(f.relative_to(R)))==f.read_bytes() for f in src)
for f in [p,R/'TEEF-C0579-Sprinter-Wave07-Review-R1.jpg',R/'C0579-Sprinter-W07.blend']:print(f.name,f.stat().st_size,H(f.read_bytes()))

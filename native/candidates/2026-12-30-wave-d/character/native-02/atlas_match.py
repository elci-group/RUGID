from pathlib import Path
import io,json,zipfile,hashlib,os
import numpy as np
from PIL import Image
import packread
D=Path(__file__).resolve().parent;Z=D/'TEEF-Junction-Cast-01-Offline-Source.zip'
bank=Path(os.environ.get('TEEF_HUMAN_BANK','/tmp/sol-merge-1515/source-assets/humans'))
sha=lambda b:hashlib.sha256(b).hexdigest()
idx={}
for p in sorted(bank.glob('human-??.thm')):
 data=p.read_bytes();m,_=packread.read(data)
 for q in m:
  if q['size']:idx[(q['size'],sha(q['tex'].tobytes()))]=None
with zipfile.ZipFile(Z) as z:
 for n in z.namelist():
  if n.startswith('src/') and n.lower().endswith(('.jpg','.jpeg','.png')):
   b=z.read(n)
   try:im=Image.open(io.BytesIO(b)).convert('RGBA')
   except:continue
   for size in (256,1024):
    for alpha in (True,False):
     x=im.copy()
     if not alpha:x.putalpha(255)
     r=x.convert('RGBa').resize((size,size),Image.Resampling.LANCZOS).convert('RGBA').transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes()
     k=(size,sha(r))
     if k in idx and idx[k] is None:idx[k]={'zip_member':n,'source_sha256':sha(b),'original_px':im.size,'alpha_source':alpha}
out={}
for p in sorted(bank.glob('human-??.thm')):
 m,_=packread.read(p.read_bytes())
 out[p.stem]=[dict(name=q['name'],atlas_bytes_sha256=sha(q['tex'].tobytes()) if q['size'] else None,size=q['size'],original=idx.get((q['size'],sha(q['tex'].tobytes()))) if q['size'] else None) for q in m]
print('slots',sum(len(a) for a in out.values()),'textured',sum(x['size']!=0 for a in out.values() for x in a),'restored_original',sum(x['original'] is not None for a in out.values() for x in a))
(D/'atlas-receipt.json').write_text(json.dumps(out,indent=2))

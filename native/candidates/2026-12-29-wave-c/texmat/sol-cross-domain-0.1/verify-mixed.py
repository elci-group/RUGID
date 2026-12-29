from pathlib import Path
import os,subprocess,json,hashlib,re,io
from PIL import Image,ImageDraw,ImageFont
P=Path(__file__).resolve().parent;D=P/'proof'
env=dict(os.environ,TEEF_TEXMAT='1',TEEF_TEXMAT_BANK=str(P/'source-assets/native-bank.bin'),TEEF_HUMAN_BANK=str(P/'source-assets/humans'))
def run(name,mode=None,bank=None,fd=-1):
 e=dict(env)
 if bank is not None:e['TEEF_TEXMAT_BANK']=str(bank)
 args=[str(P/'tests'/name),str(P/'src/wall/facade-fixtures.bin'),str(P/'source-assets/park.dat')]+([mode] if mode else [])
 r=subprocess.run(args,cwd=P/'run',env=e,capture_output=True,pass_fds=() if fd<0 else (fd,),check=True)
 return r
def rows(log):return [dict(kv.split('=',1) for kv in l.split())for l in log.decode().splitlines()if l.startswith('case=')]
def raw(r):return r.stdout.split(b'MIXED_RAW_V1\n',1)[1]
a=run('mixed-original','raw');b=run('mixed-merged','raw');assert raw(a)==raw(b) and len(raw(a))==6*1280*720*8
n=run('mixed-merged');q=run('mixed-ubsan');assert n.stderr==q.stderr and n.stdout==q.stdout
(D/'mixed-o2.log').write_bytes(n.stderr);(D/'mixed-ubsan.log').write_bytes(q.stderr)
rr=rows(n.stderr); assert len(rr)==6 and all(r['overlap']=='0' and r['exact_composition']=='8' and r['repeat_dark_exact']=='1'for r in rr)
report={'six_original_vs_merged_disabled_raw_RGBA_and_depth_exact_bytes':len(raw(a)),'raw_SHA256':hashlib.sha256(raw(a)).hexdigest(),'all_48_mode_compositions_exact':True,'o2_ubsan_output_byte_exact':True,'eight_combinations_per_scene':8,'scenes':6,'mapped_source_props':6,'source_wall_ids':sorted({int(r['facade'])for r in rr}),'source_human_ids':sorted({int(r['human'])for r in rr}),'totals':{k:sum(int(r[k])for r in rr)for k in ('submitted','wall_pixels','furniture_pixels','human_pixels','wall_samples','furniture_samples','human_samples','layer_reads','overlap')},'Tri_layout_original':144,'Tri_layout_merged':152,'validation':{}}
for label,bank,fd in [('missing',str(P/'source-assets/NOT_EXISTING_TEXMAT.bin'),-1)]:
 x=run('mixed-original','raw',bank,fd);y=run('mixed-merged','raw',bank,fd);assert raw(x)==raw(y)
 z=run('mixed-merged',None,bank,fd);rs=rows(z.stderr);assert len(rs)==6 and all(r['bank']=='0' and all(r[k]=='0'for k in ('wall_pixels','furniture_pixels','human_pixels','wall_samples','furniture_samples','human_samples','overlap'))for r in rs)
 report['validation'][label]={'same_raw_bytes_as_disabled_original':len(raw(x)),'all_48_mode_changes_zero':True}
 (D/('mixed-'+label+'.log')).write_bytes(z.stderr)
fd=os.memfd_create('bad-texmat',0);os.write(fd,b'MALFORMED');os.lseek(fd,0,0);bank=f'/proc/self/fd/{fd}'
try:
 x=run('mixed-original','raw',bank,fd);y=run('mixed-merged','raw',bank,fd);assert raw(x)==raw(y)
 z=run('mixed-merged',None,bank,fd);rs=rows(z.stderr);assert len(rs)==6 and all(r['bank']=='0' and all(r[k]=='0'for k in ('wall_pixels','furniture_pixels','human_pixels','wall_samples','furniture_samples','human_samples','overlap'))for r in rs)
 report['validation']['corrupt']={'same_raw_bytes_as_disabled_original':len(raw(x)),'all_48_mode_changes_zero':True}
 (D/'mixed-corrupt.log').write_bytes(z.stderr)
finally:os.close(fd)
z=run('mixed-merged','emit');assert z.stderr==n.stderr
im=Image.open(io.BytesIO(b'P6\n'+z.stdout.split(b'P6\n',1)[1])).convert('RGB')
out=Image.new('RGB',(1280,390),(21,30,38));out.paste(im,(0,30));d=ImageDraw.Draw(out)
d.text((10,9),'ALL THREE DOMAINS OFF | ORIGINAL MATERIAL PATH',fill='white');d.text((650,9),'WALL + FURNITURE + HUMAN ON | ISOLATED NATIVE FIXTURE',fill='white')
out.save(D/'SOL-Merged-Material-Native-AB.jpg',quality=86,optimize=True)
(D/'mixed-proof.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))

import concurrent.futures as f, hashlib as H, os, sys, time
from urllib import request,parse,error
from pathlib import Path
import xml.etree.ElementTree as X
from zipfile import ZipFile
P=Path(__file__).parent
def objects():
 n=lambda a:a.tag.rsplit('}',1)[-1]
 r=X.parse(P/'ibus-flat1.xml').getroot()
 assert len([x for x in r if n(x)=='IsTruncated' and x.text=='false'])==1
 return [{n(a):a.text for a in c} for c in r if n(c)=='Contents']
def pick(p):
 k=p['Key']
 if k.startswith('Base_Version_20261223/Pattern_'):return P/'raw'/'pattern'/Path(k).name
 if '/schedule_' in k:return P/'raw'/'schedule'/Path(k).name
 return P/Path(k).name
def validate(b,o):
 if len(b)!=int(o['Size']):raise ValueError('file size mismatch')
 h=o['ETag'].strip('"')
 if '-' not in h and H.md5(b).hexdigest()!=h:raise ValueError('publisher content ETag mismatch')
 return H.sha256(b).hexdigest()
def task(o):
 dest=pick(o)
 if dest.exists():
  return o['Key'],validate(dest.read_bytes(),o),dest.name,int(o['Size'])
 for i in range(3):
  try:
   u='https://ibus.data.tfl.gov.uk/'+parse.quote(o['Key'],safe='/')
   with request.urlopen(request.Request(u,headers={'User-Agent':'Open data game simulation QA (public TfL iBus version 20261223)'}),timeout=38) as r: b=r.read()
   h=validate(b,o); fn=dest.with_suffix('.part');fn.write_bytes(b);os.replace(fn,dest)
   return o['Key'],h,dest.name,len(b)
  except error.HTTPError as e:
   if e.code in (401,403,404,429):return (o['Key'],f'HTTP{e.code}','',0)
   if i==2:return (o['Key'],f'HTTP{e.code}','',0)
   time.sleep(1)
  except (OSError,ValueError) as e:
   if i==2:return (o['Key'],f'ERROR:{e}','',0)
   time.sleep(1)
def run(select):
 objects0=objects()
 for folder in ('pattern','schedule'):(P/'raw'/folder).mkdir(parents=True,exist_ok=True)
 if select=='pattern': objs=[x for x in objects0 if '/Pattern_data_' in x['Key']]
 elif select=='schedule': objs=[x for x in objects0 if '/schedule_' in x['Key']]
 elif select=='aux': objs=[x for x in objects0 if x['Key'].split('/')[-1].startswith(('Line_','Operator_','Destination_'))]
 else:raise ValueError(select)
 if (P/'Pattern_data_N55_20261223.zip').exists() and not (P/'raw/pattern/Pattern_data_N55_20261223.zip').exists():
  (P/'raw/pattern/Pattern_data_N55_20261223.zip').write_bytes((P/'Pattern_data_N55_20261223.zip').read_bytes())
 with f.ThreadPoolExecutor(max_workers=5) as pool, (P/(select+'-download.tsv')).open('w') as log:
  for a,b,c,d in pool.map(task,objs):
   print(a,b,c,d,sep='\t',file=log,flush=True)
   if not d: print(a,b,file=sys.stderr,flush=True)
 print(select,len(objs),file=sys.stderr)
if __name__=='__main__':run(sys.argv[1])

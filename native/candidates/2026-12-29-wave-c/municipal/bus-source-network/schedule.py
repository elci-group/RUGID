"""Parse exact publisher schedule ZIPs without expanding XML to disk.
Official profile only (iBus Base_Version_20261223); no invented timings.
"""
from __future__ import annotations
import argparse, json, pathlib, zipfile, gzip, io, re, time
from collections import defaultdict, Counter
from datetime import date, timedelta
from array import array
from lxml import etree as E
P=pathlib.Path(__file__).resolve().parent
FIRST=date(2026,12,22); END=date(2027,1,22)
DATES={str(FIRST+timedelta(days=i)):i for i in range((END-FIRST).days)}
assert len(DATES)==31
MASK=(1<<len(DATES))-1
VERSION='20261223'
def members(z,tag,op):
 return sorted(n for n in z.namelist() if re.fullmatch(re.escape(tag)+'_'+op+'_'+VERSION+r'(?:_\d{4})?\.xml',n))
def rows(z,name,tag):
 with z.open(name) as f:
  # Network and entity expansion are disabled; emit the unqualified publisher children.
  # Base version is checked even for valid empty operator documents.
  it=E.iterparse(f,events=('end',),tag=('Base_Version',tag),resolve_entities=False,no_network=True)
  version=False
  for _,e in it:
   if e.tag=='Base_Version':
    if version or e.text!=VERSION:raise ValueError((name,'version',e.text))
    version=True
   else:
    if not version:raise ValueError((name,'missing version before record'))
    yield e
   # lxml iterparse retains old siblings until explicitly released.
   e.clear()
   while e.getprevious() is not None:del e.getparent()[0]
  if not version:raise ValueError((name,'missing version'))
def num(e,k):
 v=e.findtext(k)
 if v is None or not re.fullmatch(r'\d+',v): raise ValueError(f'{e.tag}.{k}: invalid value')
 return int(v)
def attr(e,k):
 v=e.get(k)
 if v is None or not re.fullmatch(r'\d+',v):raise ValueError(f'{e.tag}.{k}: invalid attribute')
 return int(v)
def compact(lst):
 # Source duplicate links must never overwrite timing; caller later checks against the exact pattern topology.
 a={}
 for first,second in lst:
  if first in a and a[first]!=second:return None
  a[first]=second
 return a
def parse(path):
 op=path.name.split('_')[1];assert re.fullmatch('[A-Z]{2}',op)
 c=Counter()
 with zipfile.ZipFile(path) as z:
  sm={k:members(z,k,op) for k in ('Block','Block_CalendarDay','Journey','Journey_Drive_Time','Journey_Wait_Time')}
  if not all(sm.values()): raise ValueError((op,'missing required schedule members'))
  blocks={}
  for n in sm['Block']:
   for e in rows(z,n,'Block'):
    bid=attr(e,'aBlock_Idx');assert bid not in blocks
    blocks[bid]=[0,0];c['blocks']+=1
  for n in sm['Block_CalendarDay']:
   for e in rows(z,n,'Block_CalendarDay'):
    bid=attr(e,'aBlock_Idx');day=e.get('aCalendar_Day');flag=num(e,'Block_Runs_On_Day')
    if bid not in blocks or flag not in (0,1):raise ValueError((op,'bad calendar',bid,flag))
    c['calendar_records']+=1
    if day not in DATES:
     date.fromisoformat(day);c['outside_validity_calendar_rows']+=1;continue
    bit=1<<DATES[day]
    old_yes,old_no=blocks[bid]
    if ((old_no if flag else old_yes)&bit):raise ValueError((op,'conflicting calendar flags',bid,day))
    blocks[bid][0 if flag else 1]|=bit
  journeys={}
  for n in sm['Journey']:
   for e in rows(z,n,'Journey'):
    c['journey_records']+=1
    ji=attr(e,'aJourney_Idx');pt=attr(e,'aPattern_Idx');bid=attr(e,'aBlock_Idx')
    typ=num(e,'Type');start=num(e,'Start_Time')
    if not 1<=typ<=4 or start>=172800 or bid not in blocks:raise ValueError((op,'journey schema',ji,typ,start,bid))
    if typ==1:
     c['passenger_schedule_rows']+=1
     if ji in journeys:raise ValueError((op,'duplicate journey',ji))
     cal=blocks[bid][0]
     if not cal:c['passenger_no_admitted_day']+=1
     else:journeys[ji]=[pt,bid,start,cal,array('I'),array('I')];c['passenger_with_admitted_day']+=1
  for n in sm['Journey_Drive_Time']:
   for e in rows(z,n,'Journey_Drive_Time'):
    c['drive_rows_seen']+=1
    j=journeys.get(attr(e,'aJourney_Idx'))
    if j is not None:
     a=attr(e,'aStop_In_Pattern_From_Idx');b=attr(e,'aStop_In_Pattern_To_Idx');t=num(e,'Drive_Time')
     j[4].extend((a,b,t));c['joined_drive_rows']+=1
  for n in sm['Journey_Wait_Time']:
   for e in rows(z,n,'Journey_Wait_Time'):
    c['wait_rows_seen']+=1
    j=journeys.get(attr(e,'aJourney_Idx'))
    if j is not None:
     a=attr(e,'aStop_In_Pattern_Idx');t=num(e,'Wait_Time')
     j[5].extend((a,t));c['joined_explicit_wait_rows']+=1
  out=P/'parse'/f'{op}.ndjson.gz'
  tmp=out.with_suffix('.part')
  with tmp.open('wb') as raw,gzip.GzipFile(fileobj=raw,mode='wb',filename='',mtime=0,compresslevel=5) as f:
   for ji,(pt,bid,t,cal,drive,wait) in sorted(journeys.items()):
    f.write((json.dumps([op,ji,pt,bid,t,cal,drive.tolist(),wait.tolist()],separators=(',',':'))+'\n').encode())
  tmp.replace(out)
  return dict(c)
def main():
 a=argparse.ArgumentParser();a.add_argument('--only',nargs='*');x=a.parse_args()
 (P/'parse').mkdir(exist_ok=True)
 r={}
 for p in sorted((P/'raw'/'schedule').glob('*.zip')):
  if x.only and p.name.split('_')[1] not in x.only: continue
  tic=time.time();op=p.name.split('_')[1]
  r[op]=parse(p)
  print(op,round(time.time()-tic,2),json.dumps(r[op],sort_keys=True),flush=True)
 (P/'schedule-parse-receipt.json').write_text(json.dumps(dict(base=VERSION,timezone='Europe/London',valid_first_day=str(FIRST),valid_end_day_exclusive=str(END),operators=r),indent=2))
if __name__=='__main__':main()

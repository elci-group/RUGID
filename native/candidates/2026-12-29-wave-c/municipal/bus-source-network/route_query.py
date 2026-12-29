"""Find exact runs/times by source contract line and date. Planned service only."""
from __future__ import annotations
from datetime import date
from functools import lru_cache
import argparse,json
from playback import checked_day,FIRST,END,D,SV,nd,readgz,Trip,localtime

@lru_cache(maxsize=16)
def network(contract_line):
    cat={r[0]:r[1] for r in json.loads((D/'lines.json').read_text())}
    if contract_line not in cat: raise ValueError('unknown contract line; no substitute route')
    p={r['id']:r for r in nd(D/'patterns.ndjson.gz') if r['line']==contract_line and r['type']==1}
    q={r['pattern_id']:r for r in nd(D/'shape-joins.ndjson.gz') if r['line']==contract_line}
    route={(r['direction'],r['run']):r for r in nd(D/'run-geometry.ndjson.gz') if r['line']==contract_line}
    lanes=[r for r in readgz(D/'lane-joins.json.gz') if r['contract_line']==contract_line]
    laneby={x['id']:x for x in readgz(D/'lane-register.json.gz')['features'] if any(l['lane']==x['id'] for l in lanes)}
    return cat[contract_line],p,q,route,lanes,laneby

def scheduled(contract_line,day,direction=None,operator=None):
    if not FIRST<=day<END: raise ValueError('service date outside pinned data version')
    if direction not in (None,1,2): raise ValueError('unsupported source direction')
    label,p,q,_,_,_=network(contract_line)
    for fn in sorted(SV.glob('*.ndjson.gz')):
        if operator is not None and fn.name!=operator+'.ndjson.gz': continue
        for j in nd(fn):
            if j[2] not in p or not j[5]&(1<<(day-FIRST).days): continue
            pattern=p[j[2]]
            if direction is not None and pattern['direction']!=direction: continue
            yield {'journey':j,'contract_line':contract_line,'public_label':label,'direction':pattern['direction'],
                   'service_day':str(day),'pattern':pattern,'shape_join':q.get(j[2])}

def instantiate(e):
    if not e['journey'][-1] or not e['shape_join']: raise ValueError('movement on HOLD; timetable only')
    _,_,_,routes,lanes,lb=network(e['contract_line'])
    key=(e['direction'],e['shape_join']['run'])
    return Trip.build(e,routes[key],[r for r in lanes if (r['direction'],r['run'])==key],lb)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('contract_line');p.add_argument('date',type=date.fromisoformat);p.add_argument('--direction',type=int,choices=(1,2))
    p.add_argument('--operator');p.add_argument('--journey',type=int);p.add_argument('--at-service-second',type=int)
    a=p.parse_args()
    if a.at_service_second is not None and (a.journey is None or a.operator is None):
        p.error('a position query needs an exact --operator and --journey')
    n=0
    for e in scheduled(a.contract_line,a.date,a.direction,a.operator):
        j=e['journey']
        if a.journey is not None and a.journey!=j[1]: continue
        n+=1
        out={'op_journey':f'{j[0]}:{j[1]}','contract_line':a.contract_line,'public_label':e['public_label'],'source_direction':e['direction'],
          'service_day':str(a.date),'planned_start_local':localtime(a.date,j[4]).isoformat(),
          'pattern':j[2],'call_count':len(j[7]),'movement':'ADMITTED_HEADLESS' if j[-1] else 'TIMETABLE_ONLY'}
        if a.at_service_second is not None:
            out['position']=instantiate(e).query(a.at_service_second) if j[-1] else {'phase':'HOLD_TIMETABLE_ONLY'}
        print(json.dumps(out,separators=(',',':')))
    if not n: raise SystemExit('No exact planned journey in the selected scope.')
if __name__=='__main__':main()

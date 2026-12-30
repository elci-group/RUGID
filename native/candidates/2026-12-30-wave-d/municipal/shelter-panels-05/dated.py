"""Exact scheduled departure windows from the pinned TfL iBus 20261223 snapshot."""
from __future__ import annotations
import bisect,csv,gzip,hashlib,json,re
from collections import Counter,defaultdict,OrderedDict
from dataclasses import dataclass
from datetime import date,datetime,timedelta,time,timezone
from pathlib import Path
from zoneinfo import ZoneInfo

HERE=Path(__file__).resolve().parent
VERSION='20261223'
FIRST=date(2026,12,22)
END=date(2027,1,22)
MASK=(1<<(END-FIRST).days)-1
LONDON=ZoneInfo('Europe/London')
UTC=timezone.utc
BH={date(2026,12,25),date(2026,12,28),date(2027,1,1)}
BH_MASK=sum(1<<(x-FIRST).days for x in BH)
MAX_HORIZON=180
PINS=json.loads((HERE/'source-pins.json').read_text())
PIN_ALIASES={'Base_Version.xml':'provenance/Base_Version.xml','source-receipt.json':'provenance/sources.json'}
def sha(p):
    with Path(p).open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def canonical(obj):
    return json.dumps(obj,sort_keys=True,separators=(',',':'),ensure_ascii=True).encode()
def utc(value):
    # Caller must provide an explicit offset; neither host timezone nor DST fold is guessed.
    if isinstance(value,str):
        if not re.fullmatch(r'\d{4}-\d\d-\d\dT\d\d:\d\d(?::\d\d)?(?:Z|[+-]\d\d:\d\d)',value):raise ValueError('offset-required ISO instant')
        value=datetime.fromisoformat(value.replace('Z','+00:00'))
    if not isinstance(value,datetime) or value.utcoffset() is None or value.microsecond:raise ValueError('integer-second aware instant required')
    return value.astimezone(UTC)
def service_instant(day,offset):
    # Treat source values as nominal local seconds after *service date* midnight.
    # This version contains no DST transitions. For another version, fail closed
    # rather than guess nonexistent or ambiguous local departure times.
    naive=datetime.combine(day,time())+timedelta(seconds=offset)
    guesses=set()
    for fold in (0,1):
        v=naive.replace(tzinfo=LONDON,fold=fold).astimezone(UTC)
        if v.astimezone(LONDON).replace(tzinfo=None)==naive:guesses.add(v)
    if len(guesses)!=1:raise ValueError('ambiguous or nonexistent source local departure time')
    return guesses.pop()
def nd(path):
    with gzip.open(path,'rt',encoding='utf-8') as f:
        yield from (json.loads(line) for line in f)
@dataclass(frozen=True,slots=True)
class Call:
    stop:str
    ibus:int
    order:int
    call:int
    contract:str
    public:str
    direction:int
    terminal_id:int
    terminal:str
    destination:str
    destination_source:str
    destination_id:int|None

@dataclass(frozen=True,slots=True)
class Template:
    op:str
    jid:int
    pid:int
    block:int
    arrive:int
    depart:int
    mask:int
    call:Call

class Index:
    def __init__(self,root,selected):
        root=Path(root)
        actual={n:sha(root/n if (root/n).exists() or n not in PIN_ALIASES else root/PIN_ALIASES[n]) for n in PINS['files']}
        if actual!=PINS['files']:raise ValueError('pinned schedule/identity inputs mismatch')
        self.revision=hashlib.sha256(canonical(actual)).hexdigest()
        stops={x['id']:x for x in nd(root/'data/stops.ndjson.gz')}
        placements={x['atco']:x for x in nd(root/'data/placements.ndjson.gz')}
        all_ids=set()
        with open(root/'data/hackney-stop-anchors.csv',newline='') as f:
            for x in csv.DictReader(f):
                a=x['atco'] if 'atco' in x else x['ATCOCode']
                if a not in placements:raise ValueError('placement join missing')
                all_ids.add(a)
        self.selected=frozenset(selected)
        if not self.selected or not self.selected<=all_ids:raise ValueError('explicit Hackney marked point candidate IDs required')
        self.placements={i:placements[i] for i in self.selected}
        aliases={}
        for a in all_ids:
            p=placements[a]
            if not p['ibs_matches']:raise ValueError('unverified physical alias')
            for n in p['ibs_matches']:
                s=stops[n]
                if s['atco']!=a or n in aliases or sum((q-w)**2 for q,w in zip(p['point_xy'],s['xy']))>144:raise ValueError('stop alias identity/distance conflict')
                aliases[n]=a
        lines={a:b for a,b,_ in json.load(open(root/'data/lines.json'))}
        dest={int(k):(long,short) for k,long,short in json.load(open(root/'data/destinations.json'))}
        pp={};bad_labels=set();calendar_stats=Counter();hit=Counter();active=Counter();terminating=Counter();n_patterns=Counter()
        for z in nd(root/'data/patterns.ndjson.gz'):
            if z['type']!=1:continue
            pid=z['id'];contract=z['line'];label=lines.get(contract);direction=z['direction'];calls=z['calls']
            if direction not in (1,2) or not label or not calls or any(a[0]>=b[0] for a,b in zip(calls,calls[1:])):raise ValueError('pattern schema')
            final=calls[-1];stop=stops[final[2]];final_name=stop['name'];d=dest.get(final[3])
            display=(d[0] or d[1]) if d and (d[0] or d[1]) else final_name
            source='tfl_destination_at_final_call' if d and (d[0] or d[1]) else 'tfl_final_stop_name'
            if not display:bad_labels.add(pid)
            matched=[]
            for pos,(order,cid,si,_,_) in enumerate(calls):
                a=aliases.get(si)
                if not a:continue
                n_patterns[a]+=1
                matched.append((pos,Call(a,si,order,cid,contract,label,direction,final[2],final_name,display or 'Destination not supplied',source if display else 'unknown',final[3])))
            pp[pid]=(len(calls),tuple(matched))
        self.by={i:[] for i in self.selected};stats=Counter();max_end=0
        for filename in sorted(n for n in actual if n.startswith('service/')):
            expected=Path(filename).name.split('.')[0]
            prev=-1
            for op,jid,pid,block,start,mask,drive,wait,movement_ok in nd(root/filename):
                if op!=expected or jid<=prev or not 0<mask<=MASK or not 0<=start<172800 or not isinstance(movement_ok,bool):raise ValueError('journey scope/order/calendar')
                prev=jid;n,matched=pp[pid]
                if n!=len(wait) or n!=len(drive)+1 or any(type(x) is not int or x<0 for x in drive+wait):raise ValueError('schedule link/offset')
                stats['templates']+=1;stats['dated_journeys']+=mask.bit_count()
                end=start+sum(drive)+sum(wait)
                if end>=259200:raise ValueError('unexpected >3 service-day durations')
                max_end=max(end,max_end)
                offsets=[];t=start
                if matched:
                    for i,w in enumerate(wait):
                        offsets.append((t,t+w))
                        if i<len(drive):t+=w+drive[i]
                    for pos,c in matched:
                        if pos==n-1:
                            terminating[c.stop]+=1;continue
                        hit[c.stop]+=1;active[c.stop]+=mask.bit_count()
                        arr,dep=offsets[pos]
                        if c.stop in self.by:self.by[c.stop].append(Template(op,jid,pid,block,arr,dep,mask,c))
                        if mask & BH_MASK:calendar_stats['holiday_active_stop_call_templates']+=1
        assert stats['templates']==451311 and stats['dated_journeys']==2594080 and len(all_ids)==381
        self.max_offset=max_end
        self.first=service_instant(FIRST,0);self.end=service_instant(END,0)
        self.warmup=self.first+timedelta(seconds=max(0,self.max_offset-86400))
        self.offsets={}
        for s,b in self.by.items():
            b.sort(key=lambda a:(a.depart,a.op,a.jid,a.pid,a.call.call))
            self.offsets[s]=[x.depart for x in b]
        self.stats=dict(stats)|{'operator_schedule_files':29,'hackney_point_candidates':len(all_ids),
           'point_candidates_with_nonterminal_scheduled_calls':len(hit),'point_candidates_without_indexed_calls':len(all_ids)-len(hit),
           'indexed_call_templates_all_hackney':sum(hit.values()),'dated_call_instances_all_hackney':sum(active.values()),
           'excluded_terminal_call_templates':sum(terminating.values()),'max_service_seconds_in_source':max_end,
           'first_safe_utc_asof':self.warmup.isoformat(),'selected_call_templates':{k:len(v) for k,v in sorted(self.by.items())},
           'pattern_labels_missing':len(bad_labels),'source_holiday_flags_used':True}|dict(calendar_stats)
    def query(self,stop,at,horizon=90,limit=8,route=None,direction=None):
        if stop not in self.by:raise ValueError('unbound stop ID')
        if type(horizon) is not int or not 1<=horizon<=MAX_HORIZON or type(limit) is not int or not 1<=limit<=10:raise ValueError('query bounds')
        if route is not None and (not isinstance(route,str) or not 1<=len(route)<=12 or not re.fullmatch(r'[A-Z0-9]+',route)):raise ValueError('public route filter')
        if direction is not None and (type(direction) is not int or direction not in (1,2)):raise ValueError('source direction filter')
        start=utc(at);end=start+timedelta(minutes=horizon)
        lf=start.astimezone(LONDON);lt=end.astimezone(LONDON)
        out={'source':VERSION,'source_rev':self.revision,'stop':stop,'name':self.placements[stop]['name'],'flag':self.placements[stop]['flag'],
          'xy':self.placements[stop]['point_xy'],'timezone':'Europe/London','query_local':lf.isoformat(),
          'end_local_exclusive':lt.isoformat(),'horizon_min':horizon,'limit':limit,'route':route,'direction':direction,'live':False,'event_count':0,'departures':[]}
        if start<self.warmup or end>self.end:
            out['status']='SNAPSHOT_BOUNDARY_HELD';return out
        b=self.by[stop];secs=self.offsets[stop];found=[]
        first_index=max(0,(lf.date()-FIRST).days-self.max_offset//86400)
        last_index=min((END-FIRST).days-1,(lt.date()-FIRST).days)
        for i in range(first_index,last_index+1):
            day=FIRST+timedelta(days=i)
            # Window service offsets by local wall clock, then require exact UTC ordering.
            lo=max(0,int((lf.replace(tzinfo=None)-datetime.combine(day,time())).total_seconds()))
            hi=int((lt.replace(tzinfo=None)-datetime.combine(day,time())).total_seconds())
            if hi<=0 or lo>self.max_offset:continue
            for t in b[bisect.bisect_left(secs,lo):bisect.bisect_left(secs,hi)]:
                c=t.call
                if not t.mask&(1<<i) or (route is not None and c.public!=route) or (direction is not None and c.direction!=direction):continue
                when=service_instant(day,t.depart)
                if not start<=when<end:continue
                ar=service_instant(day,t.arrive)
                found.append((when,t.op,t.jid,t.pid,c.order,i,
                  {'operator':t.op,'journey':t.jid,'pattern':t.pid,'block':t.block,'order':c.order,'call':c.call,'ibus':c.ibus,
                   'contract':c.contract,'route':c.public,'direction':c.direction,'service_day':day.isoformat(),'bank_holiday_service_day':day in BH,
                   'arrival_service_seconds':t.arrive,'departure_service_seconds':t.depart,'arrival_local':ar.astimezone(LONDON).isoformat(),
                   'departure_local':when.astimezone(LONDON).isoformat(),'overnight':day!=when.astimezone(LONDON).date(),
                   'terminal_ibus':c.terminal_id,'terminal_name':c.terminal,'destination':c.destination,'destination_source':c.destination_source,'destination_id':c.destination_id}))
        found.sort(key=lambda a:a[:6])
        out['event_count']=len(found);out['departures']=[x[-1] for x in found[:limit]]
        out['status']='DATED_SCHEDULE' if found else 'NO_INDEXED_DEPARTURES_IN_WINDOW'
        out['scheduled_not_realtime']=True
        return out

"""Reference runtime candidate: stop-local poster & map draw command generation.
Caller supplies validated stop identities, calendar-resolved departures (service-day
seconds, may exceed 86400), geometry and monotonically changing dataset revision.
No real arrival predictions are fabricated, and missing data fails closed.
"""
from collections import OrderedDict
from dataclasses import dataclass, replace
from html import escape
import math, hashlib, json
from datetime import date
@dataclass(frozen=True)
class Departure:
    route: str
    destination: str
    seconds: int
@dataclass(frozen=True)
class MapLine:
    name: str
    points: tuple  # metre offsets in the local map; coordinates need verified provenance
    kind: str = "street"  # street/route
@dataclass(frozen=True)
class Stop:
    stop_id: str
    name: str
    pos: tuple  # shared RUGID local metres (x,y,z)
    revision: str
    source_state: str  # VERIFIED_SCHEDULE, SIMULATION, UNAVAILABLE
    departures: tuple
    lines: tuple
    map_stops: tuple  # (name, x, y) relative to stop centre
    service_date: str = '2026-12-29'
def validate(s):
    if not s.stop_id or len(s.stop_id)>80 or len(s.name)>160 or not s.revision:raise ValueError('identity')
    if date.fromisoformat(s.service_date).isoformat()!=s.service_date:raise ValueError('service date')
    if len(s.pos)!=3 or not all(math.isfinite(v) for v in s.pos):raise ValueError('world position')
    if s.source_state not in ('VERIFIED_SCHEDULE','SIMULATION','UNAVAILABLE'):raise ValueError('source state')
    if len(s.departures)>65536 or len(s.lines)>256 or len(s.map_stops)>256:raise ValueError('dataset bounds')
    for d in s.departures:
        if not isinstance(d.seconds,int) or not 0<=d.seconds<172800 or not d.route or len(d.route)>16 or len(d.destination)>160:raise ValueError('departure')
    for line in s.lines:
        if line.kind not in ('street','route') or not 2<=len(line.points)<=4096 or len(line.name)>160:raise ValueError('line')
        for pt in line.points:
            if len(pt)!=2 or not all(math.isfinite(n) and abs(n)<=200000 for n in pt):raise ValueError('point')
    for name,x,y in s.map_stops:
        if len(name)>160 or not all(math.isfinite(v) and abs(v)<=200000 for v in [x,y]):raise ValueError('map stop')
def clock(seconds):
    sec=seconds%86400
    return f'{sec//3600:02}:{sec//60%60:02}'+(' +1' if seconds>=86400 else '')
def svg(s,minute):
    validate(s); now=minute*60
    def line(text,x,y,size=17,weight='normal',color='#18232b'):
        return f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{color}">{escape(text)}</text>'
    v=['<svg xmlns="http://www.w3.org/2000/svg" width="800" height="600" viewBox="0 0 800 600" font-family="sans-serif">','<rect width="800" height="600" fill="#fbfaf4"/>','<rect width="800" height="62" fill="#9c1521"/>',line(s.name[:62],20,40,28,'bold','#ffffff'),line(s.stop_id,20,85,12),line('Service '+s.service_date+' | '+clock(now),370,85,13)]
    header={'VERIFIED_SCHEDULE':'Scheduled departures — not live predictions','SIMULATION':'SIMULATION DATA — NOT LIVE SERVICE','UNAVAILABLE':'Timetable unavailable'}[s.source_state]
    v.append(line(header,20,113,16,'bold'))
    if s.source_state!='UNAVAILABLE':
        dep=sorted((d for d in s.departures if now<=d.seconds<now+5400),key=lambda d:(d.seconds,d.route,d.destination))[:8]
    else:dep=[]
    for i,d in enumerate(dep):
        y=146+i*47;v.append(f'<rect x="20" y="{y-25}" width="340" height="39" rx="4" fill="{("#e8edf0" if i%2==0 else "#f3f2e9")}"/>')
        v += [line(d.route,30,y,20,'bold','#a11923'),line(d.destination[:24],90,y,14),line(clock(d.seconds),285,y,16,'bold')]
    if not dep:v.append(line('No departures supplied',20,160,15))
    v.append('<rect x="385" y="126" width="390" height="418" fill="#e9ece9" stroke="#708080"/>')
    v.append(line('Local route and street map',400,151,16,'bold'))
    # Fixed 1.2km map around source stop, clipped so large route lists cannot escape poster.
    scale=.27;center=(580,340)
    def xy(pt):return (center[0]+pt[0]*scale,center[1]-pt[1]*scale)
    v.append('<clipPath id="map"><rect x="390" y="165" width="380" height="370"/></clipPath><g clip-path="url(#map)">')
    for m in sorted(s.lines,key=lambda m:(m.kind!='street',m.name,m.points)):
        # Stable per route palette; streets muted and thin. No external map graphics.
        clr='#acb4b2' if m.kind=='street' else ['#97243b','#237d80','#886a24','#356097'][int(hashlib.sha256(m.name.encode()).hexdigest()[:2],16)%4]
        coords=' '.join(f'{a:.2f},{b:.2f}' for a,b in map(xy,m.points))
        v.append(f'<polyline points="{coords}" stroke="{clr}" stroke-width="{2 if m.kind=="street" else 5}" fill="none" stroke-linejoin="round"/>')
    for name,x,y in s.map_stops:
        a,b=xy((x,y));v.append(f'<circle cx="{a:.2f}" cy="{b:.2f}" r="4" fill="#fff" stroke="#26353c"/>');v.append(line(name[:26],a+6,b-5,10))
    v.append(f'<circle cx="{center[0]}" cy="{center[1]}" r="8" fill="#9c1521" stroke="#fff" stroke-width="2"/>')
    v.append(line('You are here',center[0]+10,center[1]+15,11,'bold'));v.append('</g>')
    v.append(line('Map from supplied route/road vectors; no live map tiles.',20,565,12));v.append('</svg>')
    return ''.join(v)
class Pool:
    enter=24.;leave=32.;max_active=16;max_entries=64;max_new=4
    def __init__(self):self.active=set();self.cache=OrderedDict();self.builds=0
    def update(self,viewer,stops,service_seconds):
        if len(viewer)!=3 or not all(math.isfinite(x) for x in viewer) or not isinstance(service_seconds,int) or not 0<=service_seconds<172800:raise ValueError('viewer/time')
        seen=set();near=[]
        for s in stops:
            if s.stop_id in seen:raise ValueError('duplicate identity')
            seen.add(s.stop_id)
            if len(s.pos)!=3 or not all(math.isfinite(x) for x in s.pos):raise ValueError('position')
            distance=math.dist(viewer,s.pos)
            if distance<=(self.leave if s.stop_id in self.active else self.enter):near.append((distance,s.stop_id,s))
        near.sort(key=lambda x:(x[0],x[1]));near=near[:self.max_active];self.active={s.stop_id for _,_,s in near}
        builds=0;out={}
        for _,_,s in near:
            key=(s.stop_id,s.revision,s.service_date,service_seconds//60)
            if key in self.cache:self.cache.move_to_end(key);out[s.stop_id]=self.cache[key]
            elif builds<self.max_new:
                v=svg(s,service_seconds//60);self.cache[key]=v;builds+=1;self.builds+=1;out[s.stop_id]=v
                while len(self.cache)>self.max_entries:self.cache.popitem(last=False)
            else:out[s.stop_id]=None # caller shows pending/blank, never stale stop data
        return out
def fixture(i=0,pos=(0,0,0),name='Example stop'):
    return Stop('SIM'+str(i),name,pos,'fixture-v1','SIMULATION',
        (Departure('SIM1','North test terminus',86410),Departure('SIM2','South test terminus',86580),Departure('SIM1','North test terminus',86940)),
        (MapLine('east-west',((-580,0),(0,0),(580,50))),MapLine('north-south',((0,-550),(0,0),(70,550))),MapLine('SIM1',((-580,0),(0,0),(70,550)),'route'),MapLine('SIM2',((580,50),(0,0),(0,-550)),'route')),
        (('North example',70,550),('South example',0,-550),('East example',580,50)))
if __name__=='__main__':
    p=Pool();s=fixture(); assertions=0
    def ck(x):
        global assertions
        assert x;assertions+=1
    ck(p.update((25,0,0),[s],86400)=={})
    out=p.update((24,0,0),[s],86400);a=out[s.stop_id];ck('+1' in a and 'SIMULATION DATA' in a and 'polyline' in a)
    ck(p.update((31.,0,0),[s],86403)[s.stop_id]==a)
    ck(p.builds==1 and p.update((32.01,0,0),[s],86403)=={})
    ck(p.update((31.,0,0),[s],86403)=={})
    many=[replace(fixture(i,(i*.2,0,0),f'Example & <stop {i}>'),revision='fixture-v2') for i in range(100)]
    for sec in range(86400,90000,60):
        out=p.update((0,0,0),many,sec);ck(len(out)==16);ck(sum(v is not None for v in out.values())<=16);ck(len(p.cache)<=64)
        ck(all('&lt;stop' in v for v in out.values() if v))
        for _ in range(3):p.update((0,0,0),many,sec)
        ck(all(v is not None for v in p.update((0,0,0),many,sec).values()))
    ck(svg(s,1440)==svg(s,1440)); ck(svg(s,1440)!=svg(s,1442))
    try:p.update((0,0,0),[s,s],86400);ck(False)
    except ValueError:ck(True)
    # missing data explicit: no guess or previously cached timetable
    missing=Stop('MISSING','No schedule',(0,0,0),'rev','UNAVAILABLE',(),(),())
    ck('Timetable unavailable' in svg(missing,1440) and 'No departures supplied' in svg(missing,1440))
    print(json.dumps({'assertions':assertions,'active_bound':p.max_active,'cache_bound':p.max_entries,'new_builds_per_update':p.max_new,'actual_final_cache':len(p.cache),'builds':p.builds,'sample_hash':hashlib.sha256(a.encode()).hexdigest()}))
    from pathlib import Path
    Path(__file__).with_name('Example-stop-information.svg').write_text(a)

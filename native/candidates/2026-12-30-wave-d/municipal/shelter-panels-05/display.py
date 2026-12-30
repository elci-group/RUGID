"""Generate dated, immutable SVG/RGBA panel payloads under exact stop/source ownership."""
from __future__ import annotations
from collections import OrderedDict
from collections.abc import Mapping
from datetime import timedelta
from hashlib import sha256
from html import escape
from pathlib import Path
import argparse,json,math,os,re,sys,time,subprocess
from dated import Index, PINS, HERE, utc, canonical, sha, VERSION, LONDON, BH
LAYOUT='TEEF-Municipal-W05-dated-0.1'
STOPS=('490003314R','490012462N','490014373LC','4900001127H')
BASE='2026-12-30T00:20:00+00:00'
REVISED='2027-01-01T00:20:00+00:00'
def templates_dir(path):
    p=Path(path)
    if any(sha(p/k)!=PINS['native_Wave04'][k] for k in ('panels.py','bridge.py','shelters.bin')):raise ValueError('Wave04 dependency pin')
    sys.path.insert(0,str(p))
    from panels import Registry
    return Registry(Path(os.environ.get('TEEF_MUNICIPAL_REGISTER',p/'TEEF-London-Bus-Register-0.1-HOLD.zip')),p/'snapshots.json')
def fitted(t,maxchars):
    return t if len(t)<=maxchars else t[:maxchars-1]+'…'
def svg(registry,q,fmt):
    if fmt not in ('wide','portrait'):raise ValueError('format')
    wide=fmt=='wide'; W,H=(800,600)if wide else(432,800)
    if tuple(q['xy'])!=(registry.rows[q['stop']]['e'],registry.rows[q['stop']]['n']):raise ValueError('map/ATCO coordinate mismatch')
    e,n=q['xy'];x0,y0,mw,mh=(429,164,351,331)if wide else(18,445,396,244)
    def txt(x,y,t,size=16,fill='#142b38',bold=False):
        return f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}"'+(' font-weight="bold"' if bold else '')+'>'+escape(str(t))+'</text>'
    v=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" font-family="DejaVu Sans, sans-serif">',
       f'<rect width="{W}" height="{H}" fill="#f4f7f4"/><rect width="{W}" height="83" fill="#153646"/>',
       txt(18,31,fitted(q['name'],47 if wide else 31),23 if wide else 20,'white',True),
       txt(18,59,f"{q['flag']} · {q['stop']}",17,'white'),
       txt(18,108,'PUBLISHED SCHEDULE · NOT LIVE',17,'#9e2643',True),
       txt(18,132,f"{utc(q['query_local']).astimezone(LONDON):%a %d %b %Y %H:%M} London · {q['horizon_min']} min",14),
       txt(18,154,('Route '+q['route'] if q['route'] else 'All indexed bus routes')+(f" · direction {q['direction']}" if q['direction'] else ''),14)]
    if q['status']=='DATED_SCHEDULE':
        v.extend([txt(18,183,'DEPART',14,'#426170',True),txt(95,183,'ROUTE / TOWARDS',14,'#426170',True)])
        # Fit both views independently; rows never split across panel boundaries.
        max_display=6 if wide else 5
        for j,t in enumerate(q['departures'][:max_display]):
            y=210+j*(42 if wide else 39)
            qtime=utc(t['departure_local']).astimezone(LONDON)
            new_day=qtime.date()!=utc(q['query_local']).astimezone(LONDON).date()
            display_time=qtime.strftime('%H:%M')+(' +1' if new_day else '')
            v.append(f'<rect x="14" y="{y-19}" width="393" height="36" rx="3" fill="{len(v)%2 and "#e7efed" or "#f4f7f4"}"/>')
            v.extend([txt(18,y,display_time,17,'#1e4858',True),txt(95,y,t['route'],17,'#153646',True),
               txt(160,y,fitted(t['destination'],28 if wide else 26),14),
               txt(160,y+14,f"Service {t['service_day']}"+(' · holiday' if t['bank_holiday_service_day'] else ''),10,'#426170')])
        if q['event_count']>max_display:
            v.append(txt(18,(481 if wide else 413),f"Showing {min(len(q['departures']),max_display)} of {q['event_count']} scheduled calls in this window.",11))
        elif any(utc(t['departure_local']).astimezone(LONDON).date()!=utc(q['query_local']).astimezone(LONDON).date() for t in q['departures']):
            v.append(txt(18,(465 if wide else 411),'+1 = next civil date',11))
    elif q['status']=='SNAPSHOT_BOUNDARY_HELD':
        v.extend([txt(18,213,'Snapshot window not covered',20,'#9e2643',True),txt(18,245,'No departures shown outside verified bounds.',13)])
    else:
        v.extend([txt(18,213,'No indexed departures here',20,'#153646',True),txt(18,243,'for the selected date and time window.',14),txt(18,269,'This is not a guarantee of no service.',13)])
    v.extend([txt(x0,y0-12,'Local transport points · 1 km',15,'#426170',True),
              f'<defs><clipPath id="map"><rect x="{x0}" y="{y0}" width="{mw}" height="{mh}"/></clipPath></defs>',
              f'<rect x="{x0}" y="{y0}" width="{mw}" height="{mh}" fill="#e6ebe7" stroke="#829893"/>',
              '<g clip-path="url(#map)">'])
    scale=min(mw,mh)/1030;cx,cy=x0+mw/2,y0+mh/2
    xy=lambda x,y:(cx+scale*(x-e),cy-scale*(y-n))
    for line in registry.map_lanes(e,n):
        pts=' '.join(f'{a:.2f},{b:.2f}' for a,b in (xy(*p) for p in line))
        v.append(f'<polyline points="{pts}" fill="none" stroke="#778fa2" stroke-width="2" stroke-dasharray="4 2"/>')
    for _,i in registry.near(e,n,500):
        if i==q['stop']:continue
        row=registry.rows[i];x,y=xy(row['e'],row['n'])
        v.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="3" fill="#fff" stroke="#253a47"/>')
    v.extend([f'<circle cx="{cx}" cy="{cy}" r="7" fill="#9e2643" stroke="#fff"/>',
              txt(cx+10,cy-4,'This stop',11),'</g>',
              txt(x0,y0+mh+16,'Dashed: bus-lane references, not routes.',11),
              txt(x0,y0+mh+32,'Circles: active stop points, not shelters.',11),
              txt(18,H-43,f'TfL iBus base {VERSION} · static schedule snapshot',12,'#426170',True),
              txt(18,H-24,'Data provided by Transport for London · DfT NaPTAN (OGL v3.0)',10),
              txt(18,H-9,'No live ETA, dispatch, site admission or service guarantee.',10),'</svg>'])
    return ''.join(v)
def revision(registry,q):
    return sha256(canonical({'layout':LAYOUT,'map_rev':registry.rev,'window':q})).hexdigest()
class Pool:
    """Caller-authorized source fixture cache; BNG horizontal prefilter only."""
    def __init__(self,reg,idx,allowed):
        self.reg=reg;self.idx=idx;self.allowed=frozenset(allowed);self.active=set();self.cache=OrderedDict()
        self.surface_cost=dict(allowed) if isinstance(allowed,Mapping) else dict.fromkeys(self.allowed,2)
        if any(type(c) is not int or not 1<=c<=3 for c in self.surface_cost.values()):raise ValueError("source surface-slot budget")
        self.max_active=8;self.max_slots=16;self.max_builds=4;self.max_cached=64
        if not self.allowed<=idx.selected or not self.allowed<=reg.hackney or any(reg.rows[s]['BusStopType']!='MKD' for s in self.allowed):raise ValueError('owner points must be accepted Hackney marked stops')
    def update(self,e,n,at,enabled=True):
        if not enabled:self.active.clear();return {},0
        if not all(math.isfinite(a)for a in (e,n)):raise ValueError('finite BNG only')
        t=utc(at);t=t.replace(second=0)
        ids=[];slots=0
        for d,s in self.reg.near(e,n,32):
            if s not in self.allowed or d>(32 if s in self.active else 24)**2:continue
            if slots+self.surface_cost[s]>self.max_slots:continue
            ids.append(s);slots+=self.surface_cost[s]
            if len(ids)==self.max_active:break
        self.active=set(ids);nnew=0;out={}
        for s in ids:
            key=(s,t,self.idx.revision,self.reg.rev)
            if key in self.cache:
                self.cache.move_to_end(key);out[s]=self.cache[key];continue
            if nnew==self.max_builds:out[s]=None;continue
            q=self.idx.query(s,t,90,6)
            self.cache[key]=out[s]=(revision(self.reg,q),svg(self.reg,q,'wide'),svg(self.reg,q,'portrait'))
            nnew+=1
            while len(self.cache)>self.max_cached:self.cache.popitem(last=False)
        return out,nnew
def write_payloads(reg,queries,out):
    from PIL import Image
    out.mkdir(exist_ok=True,parents=True);rows=[]
    for label,q in queries:
        rev=revision(reg,q);e,n=q['xy']
        for fmt in ('wide','portrait'):
            name=f"{q['stop']}-{fmt}-{label}";p=out/(name+'.svg');p.write_text(svg(reg,q,fmt))
            png=out/(name+'.png')
            subprocess.run(['inkscape',str(p),'--export-filename='+str(png)],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
            im=Image.open(png).convert('RGBA');pixels=im.tobytes();w,h=im.size
            assert (w,h)==((800,600)if fmt=='wide' else (432,800))
            (out/(name+'.rgba')).write_bytes(pixels)
            rows.append(dict(stop=q['stop'],format=fmt,revision=rev,w=w,h=h,sha256=sha256(pixels).hexdigest(),path=name+'.rgba',e=e,n=n,status=q['status'],label=label))
    (out/'manifest.json').write_text(json.dumps(rows,indent=2,sort_keys=True)+'\n')
    with open(out/'manifest.tsv','w')as f:
        for x in rows:f.write('\t'.join(str(x[k])for k in ('stop','format','revision','w','h','sha256','path','e','n','status','label'))+'\n')
    return rows
def main():
    p=argparse.ArgumentParser()
    p.add_argument('source',type=Path);p.add_argument('wave04',type=Path)
    p.add_argument('--out',type=Path,default=HERE/'generated');p.add_argument('--only-svg',action='store_true')
    a=p.parse_args();t=time.monotonic();reg=templates_dir(a.wave04);idx=Index(a.source,STOPS)
    queries=[('04a',idx.query(s,BASE,120,6,'N55',2))for s in STOPS[:3]]
    queries.append(('04a',idx.query(STOPS[3],BASE,120,6)))
    queries.append(('04b',idx.query(STOPS[0],REVISED,120,6,'N55',2)))
    cases={s:idx.query(STOPS[2],s+'T08:00:00Z',60,10,'106',2)for s in ('2026-12-25','2026-12-28','2027-01-01')}
    cases['ordinary']=idx.query(STOPS[2],'2026-12-29T08:00:00Z',60,10,'106',2)
    cases['untimed']=idx.query(STOPS[3],BASE,120,6)
    cases['expired']=idx.query(STOPS[0],'2027-01-22T00:00:00Z',60,6)
    cases['edge_first_unsafe']=idx.query(STOPS[0],'2026-12-22T08:06:59Z',60,6)
    cases['edge_first_safe']=idx.query(STOPS[0],'2026-12-22T08:07:00Z',60,6)
    cases['edge_last_clipped_hold']=idx.query(STOPS[0],'2027-01-21T23:00:01Z',60,6)
    cases['edge_last_safe']=idx.query(STOPS[0],'2027-01-21T23:00:00Z',60,6)
    cases['straddles_midnight']=idx.query(STOPS[0],'2026-12-29T23:30:00Z',180,8,'N55',2)
    assert cases['straddles_midnight']['departures'] and all(x['overnight'] for x in cases['straddles_midnight']['departures'])
    cross_svg=svg(reg,cases['straddles_midnight'],'wide')
    assert '+1 = next civil date' in cross_svg and '01:37 +1' in cross_svg
    cases['opposite_direction']=idx.query(STOPS[2],BASE,120,6,'N55',1)
    cases['utc_offset_equivalent']=idx.query(STOPS[2],'2026-12-29T19:20:00-05:00',120,6,'N55',2)
    first=queries[2][1]['departures'][0]
    cases['inclusive_start']=idx.query(STOPS[2],first['departure_local'],1,6,'N55',2)
    assert cases['inclusive_start']['departures'][0]['call']==first['call']
    before=utc(first['departure_local'])-timedelta(minutes=1)
    cases['exclusive_end']=idx.query(STOPS[2],before,1,6,'N55',2)
    assert not cases['exclusive_end']['departures']
    assert cases['utc_offset_equivalent']==queries[2][1]
    assert all(cases[k]['status']=='SNAPSHOT_BOUNDARY_HELD' for k in ('expired','edge_first_unsafe','edge_last_clipped_hold'))
    assert all(cases[k]['status']!='SNAPSHOT_BOUNDARY_HELD' for k in ('edge_first_safe','edge_last_safe'))
    assert not cases['opposite_direction']['departures'] and not cases['untimed']['departures']
    assert all(all(x['overnight'] for x in q['departures']) for _,q in queries[:3])
    assert all(q['event_count']>0 for _,q in queries[:3]) and all(q['live'] is False for q in (*[q for _,q in queries],*cases.values()))
    # A prior accepted query version cannot persist when crossing into a new minute/day.
    pool=Pool(reg,idx,STOPS);e,n=queries[0][1]['xy']
    for at,dx,found,b in [(BASE,25,False,0),(BASE,24,True,1),(BASE,32,True,0),(BASE,32.0001,False,0),
                          (BASE,0,True,0),('2026-12-30T00:21:00Z',0,True,1),(REVISED,0,True,1)]:
        got,c=pool.update(e+dx,n,at);assert (STOPS[0]in got)==found and c==b
    assert not pool.update(e,n,BASE,False)[0]
    invalid=0
    for f in (lambda:idx.query('bad',BASE),lambda:idx.query(STOPS[0],'2026-12-30T00:20:00'),lambda:idx.query(STOPS[0],BASE,181),
       lambda:idx.query(STOPS[0],BASE,direction=True),lambda:idx.query(STOPS[0],BASE,route='55<script>'),lambda:pool.update(float('nan'),0,BASE)):
        try:f()
        except ValueError:invalid+=1
    assert invalid==6
    out=a.out;out.mkdir(exist_ok=True,parents=True)
    (out/'queries.json').write_text(json.dumps({'payloads':queries,'controls':cases},indent=2,sort_keys=True)+'\n')
    if not a.only_svg:write_payloads(reg,queries,out)
    report=idx.stats|{'native_source_fixtures':list(STOPS),'published_source_revision':idx.revision,'tests_invalid_rejected':invalid,
       'pool_max_active':pool.max_active,'pool_max_native_slots':pool.max_slots,'pool_max_new_groups':pool.max_builds,'pool_cache_max_groups':pool.max_cached,
       'physical_placement_or_dispatched':False}
    (out/'report.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    print(json.dumps(report,sort_keys=True));print('elapsed_wall_seconds',round(time.monotonic()-t,3))
if __name__=='__main__':main()

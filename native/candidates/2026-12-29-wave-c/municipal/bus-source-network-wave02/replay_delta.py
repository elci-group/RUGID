"""Replay a Wave02 exact dated trip or emit five proof trips using the Wave01 runtime."""
import argparse,os,sys,gzip,json,csv
from pathlib import Path
from datetime import date
P=Path(__file__).resolve().parent;W=Path(os.environ.get('TEEF_WAVE01_ROOT','/tmp/teef-london-bus-wave01-swarm/root')).resolve()
sys.path.insert(0,str(W));import playback as pb
D=P/'data';O=W/'data'
def load(args):
 if args.operator:
  candidate=next((x for x in pb.nd(D/'new-movement-service.ndjson.gz') if (x[0],x[1])==(args.operator,args.journey)),None)
  if not candidate:raise ValueError('No exact Wave02 movement promotion')
  q=next(x for x in pb.nd(D/'projection-shapes.ndjson.gz') if x['pattern_id']==candidate[2])
  p=next(x for x in pb.nd(O/'patterns.ndjson.gz') if x['id']==candidate[2])
  entries=[{'journey':candidate,'shape_join':q,'pattern':p,'contract_line':p['line'],'direction':p['direction'],'service_day':args.service_day}]
 else: entries=json.loads((D/'demo-journeys.json').read_text())
 keys={(e['contract_line'],e['direction'],e['shape_join']['run']) for e in entries}
 r={(q['line'],q['direction'],q['run']):q for q in pb.nd(O/'run-geometry.ndjson.gz') if (q['line'],q['direction'],q['run']) in keys}
 lanes=pb.readgz(O/'lane-joins.json.gz')+pb.readgz(D/'new-lane-joins.json.gz')
 lby={q['id']:q for q in pb.readgz(O/'lane-register.json.gz')['features']}
 for e in entries:
  k=(e['contract_line'],e['direction'],e['shape_join']['run'])
  yield pb.Trip.build(e,r[k],[q for q in lanes if (q['contract_line'],q['direction'],q['run'])==k],lby)
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--operator');p.add_argument('--journey',type=int);p.add_argument('--service-day',default='2026-12-29');p.add_argument('--at-service-second',type=int)
 p.add_argument('--step',type=int,default=5);a=p.parse_args()
 if bool(a.operator)!=bool(a.journey):p.error('operator and exact journey ID must both be supplied')
 if not 1<=a.step<=60:p.error('step must be 1–60 seconds')
 for t in load(a):
  if a.at_service_second is not None:
   print(json.dumps({'trip':t.id,'line':t.pattern['line'],'query':t.query(a.at_service_second)},separators=(',',':')))
  else:
   for s in sorted(set(range(t.arr[0],t.dep[-1]+1,a.step))|set(t.arr)|set(t.dep)):
    print(json.dumps({'trip':t.id,'line':t.pattern['line'],'query':t.query(s)},separators=(',',':')))
if __name__=='__main__':main()

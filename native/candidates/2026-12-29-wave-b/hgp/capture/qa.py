import json,gzip,hashlib,collections,subprocess,math
from pathlib import Path
p=Path('.'); assert (p/'capture-exit.txt').read_text().strip()=='0'
proof=json.loads((p/'race-proof.json').read_text());state=proof['state'];trace=[json.loads(x) for x in gzip.open(p/'frame-trace.jsonl.gz','rt')]
assert state['phase']=='DONE'; assert trace[-1]['phase']=='DONE'; assert len(trace)>100
assert [f['i'] for f in trace]==list(range(len(trace)))
assert all(a['t']<=b['t'] for a,b in zip(trace,trace[1:]))
assert trace[0]['phase']=='GRID';assert 'LIGHTS' in {x['phase'] for x in trace}
assert all(x['camera']['width']==1920 and x['camera']['height']==1080 for x in trace)
laps=set(x['laps'] for x in trace)
assert laps==set(range(state['winnerLaps']+1)),(laps,state['winnerLaps'])
assert state['totalStops']==sum(c['stops'] for c in state['cars'])
assert state['totalStops']>=22 and len(state['cars'])==22
assert state['winnerLaps']==state['cars'][0]['lap']
assert state['signalTime']>7200
video=p/'HGP-Full-Race-1080p.mp4'
probe=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-show_format','-of','json',str(video)]))
s=probe['streams'][0]
assert s['width']==1920 and s['height']==1080 and s['codec_name']=='h264'
assert len(probe['streams'])==1 and s['avg_frame_rate']=='15/1'
assert int(s['nb_frames'])==len(trace)+75,(s['nb_frames'],len(trace))
print('race final',state['phase'],state['flag'],state['t'],state['signalTime'],state['winnerLaps'],state['totalStops'],state['nCases'],'classified',sum(c['classified'] for c in state['cars']))
print('grid->finish frames',len(trace),'video frames',s['nb_frames'],'seconds',s['duration'],'bytes',video.stat().st_size)
print('phases',collections.Counter(x['phase'] for x in trace),'flags',collections.Counter(x['flag'] for x in trace),'player pits',collections.Counter(x['playerPit'] for x in trace),'replay rates',collections.Counter(x['speedup'] for x in trace))
print('cars',[(c['name'],c['lap'],c['stops'],c['penalty'],c['served'],c['classified']) for c in state['cars']])
print('SHA256',hashlib.file_digest(video.open('rb'),'sha256').hexdigest())
print('events',len(proof['events']),'stewards',len(proof['stewards']))
idx=next(x['i'] for x in trace if x['playerPit']=='SERVICE')
print('sample decoded pit frame',idx,'seconds',idx/15)

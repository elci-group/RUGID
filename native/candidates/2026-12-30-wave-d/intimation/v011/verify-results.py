from pathlib import Path
import re,json,hashlib
base=Path('evidence');base=base if base.is_dir() else Path('.')
def rd(n):return (base/n).read_text()
logs=[rd('qa-'+l+'.log') for l in ('near','mid','far')]
def v(src,key):return float(re.search(r'\b'+re.escape(key)+r' ([\deE.+-]+)',src).group(1))
measures={}
for k in ['poses','lowerEndpointsBitwise','shoePointsBitwise','skinVerticesChecked','contactSamples','contactWithin4mm','all mesh vertices']:
 measures[k]=int(sum(v(l,k) for l in logs))
for k in ['armLengthError','maxAbsContactGap','maxBoxInside','maxTableInside','loadError','maxWristSpeed','shoulderAdvanceDiff']:measures[k]=max(v(l,k) for l in logs)
measures['sourceTriangleBoxBroadPhaseCandidates']=sum(int(s) for l in logs for s in re.findall(r'triangle SAT .*? total (\d+)',l))
measures['triangleBoxNarrowPhaseTests']=sum(int(s) for l in logs for s in re.findall(r'triangle SAT .*? narrow (\d+)',l))
assert measures['poses']==28800 and measures['contactSamples']==measures['contactWithin4mm']==29100
assert measures['maxAbsContactGap']<1e-5 and measures['armLengthError']<.000001
for l in logs:
 assert len(re.findall('interiorHit 0 at 0.000020000',l))==4 and 'boxN 0 tableN 0 apronDepth 0 benchLegDepth 0' in l
assert rd('optout-010.sha256')==rd('optout-011.sha256')
assert '3840' in rd('guards.log') and '768' in rd('guards.log') and '96' in rd('guards.log')
assert 'worldFixedHoldChecks 408' in rd('rotated.log')
video=json.loads(rd('video-info.json'))
assert len(video['streams'])==1 and video['streams'][0]['width']==1280 and video['streams'][0]['height']==720 and video['streams'][0]['nb_read_frames']=='384' and video['format']['duration']=='16.000000'
result=dict(version='0.11',status='HOST_CANDIDATE_HOLD',reference='See REFERENCES.md; no calibrated human ground truth',scope='stationary mirrored bench transfer; 60 Hz exact frame samples',measures=measures,video=video)
print(json.dumps(result,indent=2))

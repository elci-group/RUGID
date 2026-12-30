#!/usr/bin/env python3
from decimal import Decimal as D
from pathlib import Path
from hashlib import sha256
import csv, json, re
root=Path(__file__).resolve().parent; p=root/'proof'
modes={'mapped':('.18','32.4'),'hysteresis':('.1999','32.4'),'empty':('0','32.4'),'no-fuel':('0','0'),'full':('1','32.4'),'fault':('.18','32.4'),'pure-ev':('.18','32.4'),'deplete':('0','.001')}
cap=D('24.2')*3600000; lhv=D('32000000'); step=D(1)/240
totals=dict(ticks=0,checks=0,actualRole31Reads=0,groundReads=0)
summary={}
for mode,(soc,fuel) in modes.items():
 rows=list(csv.DictReader((p/f'rex-{mode}.csv').open()))
 mx=[D(0)]*4
 prev=[D(0)]*4
 for j,row in enumerate(rows):
  x={k:D(v)for k,v in row.items()}
  err=[abs(x['storedJ']-D(soc)*cap+x['packDrawJ']-x['packChargeJ']),
       abs(D(fuel)*lhv-x['fuelRemainingJ']-x['fuelSpentJ']),
       abs(x['fuelSpentJ']-x['generatorElectricalJ']-x['generatorHeatJ']),
       abs(x['sourceDirectJ']+x['sourcePackJ']-x['shaftW']*D('.92')*step)]
  mx=list(map(max,mx,err))
  assert max(err)<D('.006'),(mode,j,err)
  assert x['sourceDirectJ']>=0 and x['sourcePackJ']>=0 and x['regenJ']>=0
  assert x['sourceDirectJ']+x['sourcePackJ']<=x['sourceOfferJ']+D('0.000001')
  assert (x['sourcePackJ']+x['regenJ'])/step<=D('45000.001')
  assert x['shaftW']<=D('60000.001')
  assert x['storedJ']>=0 and x['storedJ']<=cap and x['fuelRemainingJ']>=0
  for i,k in enumerate(('fuelSpentJ','generatorElectricalJ','packDrawJ','packChargeJ')):
   assert x[k]+D('1e-8')>=prev[i];prev[i]=x[k]
 log=(p/f'rex-{mode}.log').read_text().strip().split()
 assert log[:2]==['PASS',mode]
 fields=dict(zip(log[2::2],log[3::2]))
 for k in totals:totals[k]+=int(fields[k])
 # Final sampled row and native terminal report independent agreement.
 # All runs write last tick, except early hysteresis break; use log for its terminal.
 if mode!='hysteresis':
  assert int(rows[-1]['tick'])+1==int(fields['ticks'])
  assert abs(D(rows[-1]['generatorElectricalJ'])-D(fields['sourceJ']))<D('.001')
 assert abs(D(fields['fuelJ'])-D(fields['sourceJ'])-D(fields['heatJ']))<D('.001')
 assert abs(D(fields['directJ'])+D(fields['packJ'])-D(fields['sourceJ']))<D('.001')
 assert D(fields['forceResidualNs'])<D('1e-6')
 summary[mode]={'sample_rows':len(rows),'max_rounded_pack_fuel_heat_shaft_residual_J':[str(v)for v in mx],'native':fields,
  'csv_sha256':sha256((p/f'rex-{mode}.csv').read_bytes()).hexdigest(),'log_sha256':sha256((p/f'rex-{mode}.log').read_bytes()).hexdigest()}
legacy={}
for m in ('mapped','split','full','empty'):
 a=p/f'ev-{m}.csv';b=root/'baseline'/f'{m}-new.csv';assert a.read_bytes()==b.read_bytes()
 legacy[f'TX-{m}']={'bytes':a.stat().st_size,'sha256':sha256(a.read_bytes()).hexdigest()}
for m in ('unloaded','loaded','split'):
 a=p/f'mini-after-{m}.csv';b=p/f'mini-before-{m}.csv';assert a.read_bytes()==b.read_bytes()
 legacy[f'MINI-{m}']={'bytes':a.stat().st_size,'sha256':sha256(a.read_bytes()).hexdigest()}
out=dict(scope='Independent Decimal sampled-output and terminal energy check; native full tick assertions are separate',totals=totals,
 sample_rows=sum(x['sample_rows']for x in summary.values()),scenarios=summary,legacy_exact=legacy)
(p/'independent.json').write_text(json.dumps(out,indent=2)+'\n')
print(json.dumps({k:v for k,v in out.items() if k!='scenarios'},indent=2))

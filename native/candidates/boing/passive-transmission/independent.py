import csv, math, collections
r=list(csv.DictReader(open("shift.csv")))
by=collections.defaultdict(list)
for row in r:
    by[int(row["mode"])].append({k:float(v) for k,v in row.items()})
ratios=[0,12.4,8.3,5.55,4.25,3.4,2.85]
max_impulse=max_passive=max_total=0
for mode,rows in sorted(by.items()):
    initial_rpm=max(900.,[0.,8.,16.,24.][mode]/.315*ratios[[1,1,3,4][mode]]*30/math.pi)
    initial_energy=.5*.19*(initial_rpm*math.pi/30)**2
    gears=[];swaps=0;zero=0
    for v in rows:
        gear=int(v['gear'])
        if not gears or gear!=gears[-1]:
            if gears:
                assert v['clutch']==0 and v['torque']==0 and v['wheelWork']==0
                swaps+=1
            gears.append(gear)
        assert v['ratio']==ratios[gear] and 0<=v['clutch']<=1 and v['heat']>=-1e-10
        if v['clutch']==0:
            zero+=1;assert v['torque']==0 and v['wheelWork']==0 and v['engineWork']==0 and v['heat']==0
        max_impulse=max(max_impulse,abs(v['impulse']*v['ratio']*120-v['torque']))
        max_passive=max(max_passive,abs(v['engineWork']+v['wheelWork']+v['heat']))
        max_total=max(max_total,abs(.5*.19*(v['rpm']*math.pi/30)**2-initial_energy+v['accumWheel']+v['accumClutchHeat']-v['accumGas']+v['accumFriction']))
    print(f"mode {mode}: {len(rows)} rows, gear order {gears}, {swaps} disconnected ratio changes, {zero} sampled zero-clutch rows")
assert len(by)==4 and max_impulse<1e-8 and max_passive<1e-8 and max_total<1e-4
print(f"independent {len(r)} rows, impulse residual {max_impulse:.3g} Nm, passive {max_passive:.3g} J, total {max_total:.3g} J")

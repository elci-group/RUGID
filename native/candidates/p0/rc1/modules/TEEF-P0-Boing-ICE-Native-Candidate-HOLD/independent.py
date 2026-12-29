import csv,math,importlib.util,sys,wave,struct,hashlib
spec=importlib.util.spec_from_file_location("foundation","foundation-powertrain.py")
p=importlib.util.module_from_spec(spec);sys.modules[spec.name]=p;spec.loader.exec_module(p)
maxerr=0;count=0
for theta,rpm,gas,torque in (map(float,row) for row in csv.reader(open('curve.csv'))):
 expected=p.combustion(p.PROFILES[0],theta,rpm,gas) if rpm>=200 else 0.
 maxerr=max(maxerr,abs(expected-torque));count+=1
assert maxerr<1e-9
print(f"Foundation torque parity {count} samples, max error={maxerr:.3g} Nm")
for name in ['mapped','split']:
 maxres=0;prev=0;count=0;norms=[]
 for row in csv.DictReader(open(name+'.csv')):
  f={k:float(v) for k,v in row.items()};a=f['engine_rpm']*math.pi/30
  res=.5*.19*(a*a-(900*math.pi/30)**2)+f['wheelJ']+f['clutchHeatJ']-f['gasJ']+f['frictionJ']
  maxres=max(maxres,abs(res));assert f['clutchHeatJ']>=prev-1e-10;prev=f['clutchHeatJ']
  assert abs(f['torqueFL']-f['torqueFR'])<1e-10
  norms.extend(f[k] for k in ['nFL','nFR','nRL','nRR']);count+=1
 assert maxres<1e-5 and min(norms)>0
 print(f"{name}: independent {count} rows, cumulative energy residual {maxres:.3g} J, normals {min(norms):.3f}..{max(norms):.3f} N")
with wave.open('crank.wav','rb') as w:
 assert w.getframerate()==24000 and w.getnchannels()==1 and w.getsampwidth()==2 and w.getnframes()==288000
 raw=w.readframes(w.getnframes());x=struct.unpack('<288000h',raw)
 print(f"audio: 12s / 288000 samples, nonzero {sum(v!=0 for v in x)}, peak {max(abs(v) for v in x)}, RMS {math.sqrt(sum(v*v for v in x)/len(x)):.2f}, SHA256={hashlib.sha256(raw).hexdigest()}")

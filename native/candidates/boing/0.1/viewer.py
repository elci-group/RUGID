import subprocess,json,tempfile,pathlib,os
with tempfile.TemporaryDirectory() as tmp:
    exe=tmp+'/trace'
    subprocess.run([os.getenv('CXX','c++'),'-std=c++17','trace.cpp','libboing.a','-o',exe],check=True)
    rows=[list(map(float,r.split())) for r in subprocess.check_output([exe],text=True).splitlines()]
assert len(rows)==24*361 and all(len(r)==11 for r in rows)
pathlib.Path('Boing-Lab.html').write_text(pathlib.Path('lab.in').read_text().replace('TRACE_DATA',json.dumps(rows,separators=(',',':'),allow_nan=False)))

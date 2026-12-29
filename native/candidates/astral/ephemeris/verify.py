"""Offline source pin, binary recook and native numerical gate verification."""
import pathlib,hashlib,json,sys,subprocess,tempfile
P=pathlib.Path(__file__).resolve().parent
m=json.loads((P/'source-manifest.json').read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
for name,r in m['sources'].items():
 f=P/name
 assert f.stat().st_size==r['bytes'] and sha(f)==r['sha256']
 assert f.with_suffix('.url').read_text().strip()==r['url']
b=P/'astral-de441-2024-2032.bin'
c=P/'topocentric-fixtures.csv'
old_c=sha(c)
assert sha(b)==m['sha256'] and b.stat().st_size==m['table_bytes']
subprocess.run([sys.executable,str(P/'pack.py')],cwd=P,check=True)
assert sha(b)==m['sha256'] and sha(c)==old_c
with tempfile.TemporaryDirectory(prefix='astral_verify_') as t:
 exe=pathlib.Path(t)/'test'
 subprocess.run(['g++','-std=c++17','-O2','-Wall','-Wextra','-Werror',str(P/'test.cpp'),'-o',str(exe)],check=True,cwd=P)
 subprocess.run([str(exe),str(b)],cwd=P,check=True)
print('FULL OFFLINE SOURCE RECOOK + NATIVE GATE PASS')

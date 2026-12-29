import re,csv,pathlib
P=pathlib.Path(__file__).parent
S={}
for l in (P/'delporte-constell.txt').read_text().splitlines():
 for a,b in re.findall(r'\|\s*([A-Z]{3}\d?)\s*\|\s*([^|]+?)\s*\|',l):S[a]=b.strip()
assert len(S)==89
rom={r['iau3'].upper():r['iau3']for r in csv.DictReader(open(P/'constellation-boundaries.csv'))}
names={rom[k]:v for k,v in S.items()if k in rom};names['Ser']='Serpens'
# Correct historical doc spelling and preserve modern official IAU nomenclature.
names['Ant']='Antlia';names['Boo']='Boötes';names['Cam']='Camelopardalis'
assert len(names)==88
with (P/'constellation-names.csv').open('w',newline='',encoding='utf-8')as f:
 w=csv.writer(f,lineterminator='\n');w.writerow(['iau3','latin_name']);w.writerows(sorted(names.items()))
with (P/'hip-unqualified-seven.csv').open('w',newline='')as z:
 w=csv.writer(z,lineterminator='\n');w.writerow(['hip','vmag','ra_hms_source','dec_dms_source','status'])
 for s in (P/'hip_main.dat').open():
  v=s[41:46].strip()
  if v and float(v)<=7 and not(s[51:63].strip()and s[64:76].strip()):w.writerow([s[8:14].strip(),v,s[17:28].strip(),s[29:40].strip(),'no astrometric solution; not admitted'])

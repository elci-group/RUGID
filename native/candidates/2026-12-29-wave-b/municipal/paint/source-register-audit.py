from pathlib import Path
import sys,hashlib,zipfile,csv,io,json,collections
p=Path(sys.argv[1])
assert hashlib.sha256(p.read_bytes()).hexdigest()=="fd5ad29e95f4c56fab9e1ec72ab6bc4d7d45615a23a6a797081fdf99e5f5f0d0"
with zipfile.ZipFile(p) as z:
 assert z.testzip() is None
 rows=list(csv.DictReader(io.TextIOWrapper(z.open("bus-stops.csv"))))
 lanes=list(csv.DictReader(io.TextIOWrapper(z.open("tfl-lane-admission.csv"))))
 active=[r for r in rows if r["Status"]=="active" and r["StopType"]=="BCT"]
 assert len(active)==20039 and len({r["ATCOCode"] for r in active})==20039
 kinds=collections.Counter(r["BusStopType"] for r in active)
 assert kinds=={"MKD":18877,"HAR":1126,"CUS":36}
 assert all(r["PaintAdmission"].startswith("HOLD") for r in active)
 assert len(lanes)==1232 and all(r["PaintAdmission"]=="HOLD_LANE_REFERENCE_ONLY" for r in lanes)
 print(json.dumps({"source_active_BCT":len(active),"source_marked":kinds["MKD"],"source_hail_and_ride":kinds["HAR"],"source_custom":kinds["CUS"],"source_lane_references":len(lanes),"actual_markings_admitted":0,"policy":"Measured or independently verified paint geometry with carriageway owner ID required; source coordinates alone never instantiate paint."},sort_keys=True))

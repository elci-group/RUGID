from pathlib import Path
import sys,shutil
src=Path(sys.argv[1]);out=Path(sys.argv[2]);root=Path(__file__).resolve().parent
out.mkdir(parents=True,exist_ok=True)
assert (src/'mrmr.hpp').read_bytes()==(root/'mrmr.rc1.hpp').read_bytes(),"MRMR core conflict: review instead of overwriting"
for n in ('durable.hpp','test.cpp','loopback.cpp','pressure.cpp','test_session.py','test_overflow.py','test_durable.py','wakefield.hpp'):
 shutil.copyfile(src/n,out/n)
shutil.copyfile(root/'mrmr.hpp',out/'mrmr.hpp');shutil.copyfile(root/'budget-test.cpp',out/'budget-test.cpp')
s=(src/'server.cpp').read_text()
def once(a,b):
 global s
 assert s.count(a)==1,a
 s=s.replace(a,b)
once('Server s; array<Stream,2> sess;', 'Server s; AdaptiveBudget sharedBudget{}; bool sharedEnabled=false; size_t budgetGrants=0,globalHardExcess=0,maxRecords=0,hardRecords=0,normalRecords=0; Tick oldestDebt=0; array<Stream,2> sess;')
once('auto b=s.schedule();deferred+=','auto b=s.schedule(sharedEnabled?&sharedBudget:nullptr);budgetGrants+=b.adaptiveGranted;globalHardExcess+=b.globalHardExcess;oldestDebt=max(oldestDebt,b.oldestDebt);maxRecords=max(maxRecords,b.updates.size());size_t hardThis=0;for(auto&u:b.updates)hardThis+=u.urgent;hardRecords+=hardThis;normalRecords+=b.updates.size()-hardThis;if(sharedEnabled)assert(b.updates.size()<=size_t(sharedBudget.global)||(hardThis==b.updates.size()&&hardThis>size_t(sharedBudget.global)));deferred+=')
once('int main(int argc,char**argv){if(argc<2||argc>3)return 2;', '''int main(int argc,char**argv){if(argc<2||argc>3)return 2;
 auto parseBudget=[](const char* key,int cap,int fallback){const char* v=getenv(key);if(!v)return fallback;char* end=nullptr;errno=0;long n=strtol(v,&end,10);if(errno||end==v||*end||n<0||n>cap)throw invalid_argument(key);return int(n);};
 try{int n=parseBudget("MRMR_ADAPTIVE_GLOBAL",1000000,-1);if(n>=0){sharedEnabled=true;sharedBudget={n,parseBudget("MRMR_ADAPTIVE_EXTRA",10000,8)};}}catch(const exception&e){cerr<<"invalid adaptive policy: "<<e.what()<<endl;return 2;}''')
once('<<",\\"sessions\\":["','<<",\\"adaptive_global\\":"<<(sharedEnabled?sharedBudget.global:-1)<<",\\"adaptive_extra_per_observer\\":"<<(sharedEnabled?sharedBudget.extraPerObserver:0)<<",\\"adaptive_grants\\":"<<budgetGrants<<",\\"global_hard_excess\\":"<<globalHardExcess<<",\\"oldest_debt_ticks\\":"<<oldestDebt<<",\\"max_scheduled_records\\":"<<maxRecords<<",\\"hard_records\\":"<<hardRecords<<",\\"normal_records\\":"<<normalRecords<<",\\"sessions\\":["')
(out/'server.cpp').write_text(s)

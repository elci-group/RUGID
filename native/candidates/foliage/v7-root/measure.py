import os,sys,json,time,resource
from pathlib import Path
log=Path(sys.argv[1]);args=sys.argv[2:];begin=time.monotonic()
pid=os.fork()
if pid==0:
 fd=os.open(log,os.O_CREAT|os.O_WRONLY|os.O_TRUNC,0o644);os.dup2(fd,1);os.dup2(fd,2);os.close(fd);os.execvpe(args[0],args,os.environ)
_,status,usage=os.wait4(pid,0)
r={'exit':os.waitstatus_to_exitcode(status),'peak_rss_kib':usage.ru_maxrss,'peak_rss_bytes':usage.ru_maxrss*1024,'wall_s':time.monotonic()-begin,'limit_bytes':256000000}
print(r);log.with_suffix('.measure.json').write_text(json.dumps(r,indent=2));raise SystemExit(r['exit'])

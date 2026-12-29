#pragma once
#include "mrmr.hpp"
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <array>
#include <cerrno>
#include <cstring>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <filesystem>
#include <algorithm>
#include <signal.h>
namespace rugid::mrmr::durable {
using namespace std;
struct Error:runtime_error{using runtime_error::runtime_error;};
struct Capacity:Error{using Error::Error;};
constexpr size_t MaxBytes=262144,MaxEvents=256,MaxBodies=512,MaxGates=32,Header=24;
struct Principal{int64_t inputSeq=0;Tick ackTick=0;size_t ackCursor=0;vector<Event> events;size_t floor=0;};
struct Snapshot{Tick tick=0;bool pressure=false;map<int,Body> bodies;vector<Portal> gates;vector<Observer> users;array<Principal,2> principals;};
inline void require(bool x,const char*m){if(!x)throw Error(m);}
inline uint64_t fnv(const string&s){uint64_t h=14695981039346656037ULL;for(unsigned char c:s)h=(h^c)*1099511628211ULL;return h;}
inline void put64(string&b,uint64_t n){for(int i=0;i<8;i++)b.push_back(char((n>>(8*i))&255));}
inline uint64_t get64(const string&b,size_t o){require(o+8<=b.size(),"header truncated");uint64_t n=0;for(int i=0;i<8;i++)n|=uint64_t((unsigned char)b[o+i])<<(8*i);return n;}
inline bool validBody(const Body&b){return b.zone>=0&&b.zone<=1&&isfinite(b.x)&&abs(b.x)<1e6&&isfinite(b.v)&&abs(b.v)<=10&&b.channel>=1&&b.channel<=All&&b.owner>=-1&&b.owner<2&&b.revision>=0&&isfinite(b.value);}
inline string encode(const Snapshot&s,size_t bytes,size_t events,bool compact=false){
 require(s.tick>=0&&s.users.size()==2&&s.bodies.size()<=MaxBodies&&s.gates.size()<=MaxGates,"invalid snapshot shape");
 ostringstream w;w<<setprecision(17)<<s.tick<<' '<<s.pressure<<' '<<s.bodies.size()<<' '<<s.gates.size()<<' '<<s.users.size()<<'\n';
 auto body=[&](const Body&b){require(validBody(b),"invalid body");w<<b.zone<<' '<<b.x<<' '<<b.v<<' '<<b.channel<<' '<<b.owner<<' '<<b.revision<<' '<<b.value;};
 for(auto&[id,b]:s.bodies){w<<id<<' ';body(b);w<<'\n';}
 for(auto g:s.gates)w<<g.a<<' '<<g.b<<' '<<g.mask<<' '<<g.x<<' '<<g.strength<<'\n';
 for(auto o:s.users)w<<o.id<<' '<<o.zone<<' '<<o.x<<' '<<o.budget<<'\n';
 for(auto&p:s.principals){
  if(p.events.size()>events)throw Capacity("event cap");
  require(p.inputSeq>=0&&p.ackTick>=0&&p.ackTick<=s.tick&&p.floor<=numeric_limits<size_t>::max()-1-p.events.size()&&p.ackCursor>=p.floor&&p.ackCursor<=p.floor+p.events.size()&&(compact||p.floor==0),"invalid cursor");
  w<<p.inputSeq<<' '<<p.ackTick<<' '<<p.ackCursor<<' ';
  if(compact)w<<p.floor<<' ';
  w<<p.events.size()<<'\n';
  for(size_t i=0;i<p.events.size();++i){const auto&e=p.events[i];w<<p.floor+i+1<<' '<<e.tick<<' '<<e.entity<<' '<<e.kind<<' ';body(e.state);w<<'\n';}
 }
 string payload=w.str();if(payload.size()+Header>bytes)throw Capacity("byte cap");
 string out(compact?"MRMRD03\0":"MRMRD02\0",8);put64(out,payload.size());put64(out,fnv(payload));out+=payload;return out;
}
inline Snapshot decode(const string&raw,size_t bytes,size_t events,bool allowCompact=false){
 const bool compact=raw.size()>=Header&&raw.compare(0,8,string("MRMRD03\0",8))==0;
 require(raw.size()>=Header&&raw.size()<=bytes&&(raw.compare(0,8,string("MRMRD02\0",8))==0||(allowCompact&&compact)),"checkpoint magic/length");
 require(get64(raw,8)==raw.size()-Header,"checkpoint truncated");auto payload=raw.substr(Header);require(fnv(payload)==get64(raw,16),"checkpoint checksum");
 istringstream r(payload);Snapshot s;size_t nb,ng,nu;int pflag;
 require(bool(r>>s.tick>>pflag>>nb>>ng>>nu)&&s.tick>=0&&pflag>=0&&pflag<=1&&nb<=MaxBodies&&ng<=MaxGates&&nu==2,"checkpoint counts");s.pressure=bool(pflag);
 auto rdBody=[&](){Body b{};require(bool(r>>b.zone>>b.x>>b.v>>b.channel>>b.owner>>b.revision>>b.value)&&validBody(b),"checkpoint body");return b;};
 for(size_t j=0;j<nb;j++){int id;require(bool(r>>id)&&id>0,"checkpoint id");require(s.bodies.emplace(id,rdBody()).second,"duplicate body");}
 for(size_t j=0;j<ng;j++){Portal g{};require(bool(r>>g.a>>g.b>>g.mask>>g.x>>g.strength)&&g.a>=0&&g.a<=1&&g.b>=0&&g.b<=1&&g.a!=g.b&&g.mask>=0&&g.mask<=All&&isfinite(g.x)&&isfinite(g.strength)&&g.strength>=0,"checkpoint gate");s.gates.push_back(g);}
 for(size_t j=0;j<nu;j++){Observer o{};require(bool(r>>o.id>>o.zone>>o.x>>o.budget)&&o.id==(int)j&&o.zone>=0&&o.zone<=1&&isfinite(o.x)&&abs(o.x)<=50&&o.budget>=0&&o.budget<=1024,"checkpoint observer");s.users.push_back(o);}
 for(auto&p:s.principals){size_t n;require(bool(r>>p.inputSeq>>p.ackTick>>p.ackCursor),"checkpoint stream header");
  if(compact)require(bool(r>>p.floor),"checkpoint stream floor");
  require(bool(r>>n)&&p.inputSeq>=0&&p.ackTick>=0&&p.ackTick<=s.tick&&n<=events&&p.floor<=numeric_limits<size_t>::max()-1-n&&p.ackCursor>=p.floor&&p.ackCursor<=p.floor+n,"checkpoint stream count");Tick last=0;
  for(size_t j=0;j<n;j++){size_t seq;Event e{};require(bool(r>>seq>>e.tick>>e.entity>>e.kind)&&seq==p.floor+j+1&&e.tick>=last&&e.tick<=s.tick&&s.bodies.count(e.entity)&&(e.kind=="claim"||e.kind=="cross"||e.kind=="stop"||e.kind=="breach"),"checkpoint event");last=e.tick;e.state=rdBody();p.events.push_back(e);}
 }
 string extra;require(!(r>>extra),"checkpoint trailing data");
 // Canonical round-trip precludes ignored/extra fields and noncanonical encodings.
 require(encode(s,bytes,events,compact)==raw,"checkpoint noncanonical");return s;
}
class Store {
 string stage()const{return path+".stage";}
 string path;size_t byteCap,eventCap;bool compactMode=false;
 static void writeAll(int fd,const string&data){
  size_t pos=0;while(pos<data.size()){ssize_t n=::write(fd,data.data()+pos,data.size()-pos);if(n<0&&errno==EINTR)continue;if(n<=0)throw Error("checkpoint write");pos+=n;}
 }
 static void syncfd(int fd,const char*msg){int n;do{n=fsync(fd);}while(n<0&&errno==EINTR);if(n<0)throw Error(msg);}
 void syncdir()const{filesystem::path par=filesystem::path(path).parent_path();if(par.empty())par=".";int dir=open(par.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);require(dir>=0,"checkpoint directory open");try{syncfd(dir,"checkpoint directory fsync");}catch(...){close(dir);throw;}close(dir);}
 void clearStageAfterRecovery(){struct stat st{};if(lstat(stage().c_str(),&st)==0){require(S_ISREG(st.st_mode),"checkpoint stage not regular");require(unlink(stage().c_str())==0,"checkpoint stage cleanup");syncdir();}else require(errno==ENOENT,"checkpoint stage stat");}

public:
 uint64_t writes=0;size_t lastBytes=0,maxBytesSeen=0;bool wasRecovered=false,loadedLegacy=false;
 Store(string p,size_t bc=MaxBytes,size_t ec=MaxEvents,bool compact=false):path(move(p)),byteCap(bc),eventCap(ec),compactMode(compact){
  require(!path.empty()&&byteCap>=4096&&byteCap<=MaxBytes&&eventCap>=1&&eventCap<=MaxEvents,"durable resource configuration");
 }
 bool exists()const{struct stat st{};if(lstat(path.c_str(),&st)==0){require(S_ISREG(st.st_mode),"checkpoint not regular");return true;}if(errno==ENOENT){struct stat stageStat{};require(lstat(stage().c_str(),&stageStat)!=0&&errno==ENOENT,"orphan stage without canonical checkpoint");return false;}throw Error("checkpoint stat");}
 Snapshot load(bool recovery=true){int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC);require(fd>=0,"checkpoint open");string raw;
  try{struct stat st{};require(fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_size>=0&&(uint64_t)st.st_size<=byteCap,"checkpoint size");raw.resize(size_t(st.st_size));size_t pos=0;while(pos<raw.size()){ssize_t n=read(fd,raw.data()+pos,raw.size()-pos);if(n<0&&errno==EINTR)continue;require(n>0,"checkpoint read");pos+=n;}char c;require(read(fd,&c,1)==0,"checkpoint grew");close(fd);fd=-1;}
  catch(...){if(fd>=0)close(fd);throw;}
  auto r=decode(raw,byteCap,eventCap,compactMode);loadedLegacy=raw.compare(0,8,string("MRMRD02\0",8))==0;lastBytes=raw.size();maxBytesSeen=max(maxBytesSeen,lastBytes);if(recovery){clearStageAfterRecovery();wasRecovered=true;}return r;
 }
 void commit(const Snapshot&s){
  auto raw=encode(s,byteCap,eventCap,compactMode);string tmp=stage();
  int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);require(fd>=0,"checkpoint temp open");
  try{writeAll(fd,raw);syncfd(fd,"checkpoint fsync");
#ifdef MRMR_FAULT_INJECTION
   // Qualification binary only: crash after staged data fsync, before publication.
   if(const char*f=getenv("MRMR_FAULT_EVENT")){size_t target=stoul(f);if(target&&s.principals[0].events.size()==target)kill(getpid(),SIGKILL);}
   if(const char*f=getenv("MRMR_FAULT_FLOOR")){size_t target=stoul(f);if(compactMode&&target&&s.principals[0].floor==target)kill(getpid(),SIGKILL);}
#endif
   require(close(fd)==0,"checkpoint close");fd=-1;
   require(rename(tmp.c_str(),path.c_str())==0,"checkpoint rename");
   syncdir();
   ++writes;lastBytes=raw.size();maxBytesSeen=max(maxBytesSeen,lastBytes);
  }catch(...){if(fd>=0)close(fd);unlink(tmp.c_str());throw;}
 }
};
}

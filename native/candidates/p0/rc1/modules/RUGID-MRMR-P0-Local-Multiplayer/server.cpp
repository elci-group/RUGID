#include "mrmr.hpp"
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <chrono>
#include <deque>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <fstream>
#include <cassert>
#include <array>
#include <cerrno>
#include <cstring>
using namespace rugid::mrmr;
using Clock=std::chrono::steady_clock;
constexpr size_t MaxFrame=1024, MaxIn=8192,MaxOut=1<<20,Replay=64;
struct Stream {size_t next=1; deque<pair<size_t,Event>> journal; int fd=-1; int64_t lastSeq=0; Tick ackTick=0,baselineTick=-1;vector<pair<int,int>> baselineRevs;size_t ackCursor=0,acks=0,baselineAcknowledged=0; set<int> presented; size_t bytesOut=0,bytesIn=0,events=0,updates=0,removals=0,stale=0,inputs=0,reconnections=0,resetCount=0;};
struct Conn {int fd=-1,id=-1;string in,out;int commands=0;};
struct Cmd {int user;int64_t seq;Tick base;string op;int entity=0,zone=0;double value=0;};
Server s; array<Stream,2> sess;vector<Observer> users{{0,0,0,5},{1,0,0,8}};map<int,Conn> con; vector<Cmd> pending; bool started=false; bool stopFlag=false; unsigned duplicateConn=0, malformed=0,overflows=0,maxQ=0,ticks=0;size_t deferred=0,overdue=0,critical=0;vector<double> tickTimes;
string body(const Body &b){ostringstream q;q<<setprecision(17)<<b.zone<<' '<<b.x<<' '<<b.v<<' '<<b.channel<<' '<<b.owner<<' '<<b.revision<<' '<<b.value;return q.str();}
void closec(int fd){auto i=con.find(fd);if(i==con.end())return;if(i->second.id>=0&&sess[i->second.id].fd==fd)sess[i->second.id].fd=-1;close(fd);con.erase(i);}
bool queue(int fd,string msg){auto i=con.find(fd);if(i==con.end())return false;msg+='\n';if(i->second.out.size()+msg.size()>MaxOut){++overflows;closec(fd);return false;}i->second.out+=msg;maxQ=max<unsigned>(maxQ,i->second.out.size());return true;}
bool sendUser(int i,string msg){return sess[i].fd>=0&&queue(sess[i].fd,move(msg));}
map<int,int> reach(int zone){map<int,int> r{{zone,All}}; vector<int> todo{zone};while(!todo.empty()){int z=todo.back();todo.pop_back();for(auto p:s.gates){if(p.a!=z&&p.b!=z)continue;int d=p.a==z?p.b:p.a;int newBits=r[z]&p.mask&~r[d];if(newBits){r[d]|=newBits;todo.push_back(d);}}}return r;}
set<int> visible(int id){auto r=reach(users[id].zone);set<int> v;for(auto &[i,b]:s.bodies)if(r[b.zone]&b.channel)v.insert(i);return v;}
void event(int id,size_t seq,const Event &e){if(sendUser(id,"E "+to_string(seq)+" "+to_string(e.tick)+" "+to_string(e.entity)+" "+e.kind+" "+body(e.state)))++sess[id].events;}
void baseline(int id){auto&st=sess[id];sendUser(id,"B "+to_string(s.now));st.presented=visible(id);st.baselineTick=s.now;st.baselineRevs.clear();for(auto i:st.presented){st.baselineRevs.push_back({i,s.bodies.at(i).revision});sendUser(id,"S "+to_string(s.now)+" "+to_string(i)+" "+body(s.bodies.at(i)));}sendUser(id,"T "+to_string(s.now));}
void hello(int fd,int id,const string&token,size_t cursor){auto&c=con.at(fd);if(c.id>=0||id<0||id>=2||token!=string("local-fixture-")+to_string(id)){++malformed;queue(fd,"ERR HELLO");return;}
 auto &st=sess[id];if(st.fd>=0&&st.fd!=fd){++duplicateConn;queue(fd,"ERR ACTIVE");return;}
 if(cursor>=st.next){queue(fd,"ERR CURSOR");return;} c.id=id;if(st.next>1||st.inputs)st.reconnections++;st.fd=fd;c.commands=0;
 size_t base=st.journal.empty()?st.next:st.journal.front().first;queue(fd,"W "+to_string(id)+" "+to_string(s.now)+" "+to_string(st.lastSeq)+" "+to_string(st.next-1));
 if(cursor+1<base){++st.resetCount;queue(fd,"RESET "+to_string(base-1));cursor=base-1;}
 for(auto &[q,e]:st.journal)if(q>cursor)event(id,q,e);
 baseline(id);if(sess[0].fd>=0&&sess[1].fd>=0)started=true;
}
bool validInput(const Cmd &c){return isfinite(c.value)&&c.seq>0&&c.base>=0&&c.base<=s.now+2&&c.base+12>=s.now;}
void handle(int fd,string line){auto it=con.find(fd);if(it==con.end())return;auto&c=it->second;istringstream q(line);string op,extra;q>>op;
 if(op=="HELLO"){int id;size_t cursor;string token;if(q>>id>>token>>cursor&&!(q>>extra))hello(fd,id,token,cursor);else ++malformed;return;}
 if(c.id<0){++malformed;queue(fd,"ERR AUTH");return;}int id=c.id;auto&st=sess[id];
 if(op=="RACK"){Tick tick;size_t cursor;if(q>>tick>>cursor&&!(q>>extra)&&tick>=st.ackTick&&tick<=s.now&&cursor>=st.ackCursor&&cursor<st.next){st.ackTick=tick;st.ackCursor=cursor;++st.acks;if(st.baselineTick>=0&&tick>=st.baselineTick){assert(s.acknowledgeBaseline(id,st.baselineTick,st.baselineRevs));st.baselineTick=-1;st.baselineRevs.clear();++st.baselineAcknowledged;}}else ++malformed;return;}
 if(op=="PING"){uint64_t v;if(q>>v&&!(q>>extra))queue(fd,"PONG "+to_string(v)+" "+to_string(s.now));else ++malformed;return;}
 if(op!="CMD"){++malformed;queue(fd,"ERR OPCODE");return;}
 Cmd v{};v.user=id;if(!(q>>v.seq>>v.base>>v.op>>v.entity>>v.zone>>v.value)||q>>extra||!validInput(v)){++st.stale;queue(fd,"A "+to_string(v.seq)+" INVALID "+to_string(s.now));return;}
 if(v.seq<=st.lastSeq){++st.stale;queue(fd,"A "+to_string(v.seq)+" STALE_SEQ "+to_string(s.now));return;}
 if(v.seq!=st.lastSeq+1){++st.stale;queue(fd,"A "+to_string(v.seq)+" SEQ_GAP "+to_string(s.now));return;}
 if(c.commands>=8||pending.size()>=16){queue(fd,"A "+to_string(v.seq)+" BUSY "+to_string(s.now));return;}
 ++c.commands;++st.inputs;st.lastSeq=v.seq;pending.push_back(v);
}
void process(){s.join(users);sort(pending.begin(),pending.end(),[](auto a,auto b){return tie(a.seq,a.user)<tie(b.seq,b.user);});
 map<int,vector<pair<int,int>>> claims;vector<Cmd> claimCmd;int order=0;
 for(auto c:pending){auto &u=users[c.user];bool ok=false;if(c.op=="MOVE"){
  if(c.entity==0&&abs(c.value-u.x)<=4&&abs(c.value)<=50){
   if(c.zone==u.zone){u.x=c.value;ok=true;}
   else for(auto p:s.gates)if((p.mask&Matter)&&((p.a==u.zone&&p.b==c.zone)||(p.b==u.zone&&p.a==c.zone))&&abs(u.x-p.x)<=1&&abs(c.value-p.x)<=1){u.x=c.value;u.zone=c.zone;ok=true;break;}
  }
 }else if(c.op=="CLAIM"){
  if(s.bodies.count(c.entity)&&c.zone==u.zone&&c.value==0&&s.bodies[c.entity].owner==-1&&s.bodies[c.entity].zone==u.zone&&abs(s.bodies[c.entity].x-u.x)<=1.5){claims[c.entity].push_back({order++,c.user});claimCmd.push_back(c);continue;}
 }else if(c.op=="DRIVE"){
  if(s.bodies.count(c.entity)&&s.bodies[c.entity].owner==c.user&&s.bodies[c.entity].zone==u.zone&&c.zone==u.zone&&abs(c.value)<=1){s.bodies[c.entity].v=c.value;ok=true;}
 }
 sendUser(c.user,"A "+to_string(c.seq)+(ok?" OK ":" REJECT ")+to_string(s.now));
 }
 s.join(users);for(auto &[id,req]:claims)s.claim(id,req);
 for(auto c:claimCmd)sendUser(c.user,"A "+to_string(c.seq)+(s.bodies[c.entity].owner==c.user?" OK ":" LOST ")+to_string(s.now));
 pending.clear();
 for(auto &[fd,c]:con)c.commands=0;
}
void tick(){auto t=Clock::now();process();s.advance();auto b=s.schedule();deferred+=b.deferred;overdue+=b.overdue;critical+=b.criticalExcess;
 for(int id=0;id<2;++id){auto&st=sess[id];for(auto&e:s.drainEvents(id)){size_t i=st.next++;st.journal.push_back({i,e});if(st.journal.size()>Replay)st.journal.pop_front();event(id,i,e);} }
 array<set<int>,2> reached{visible(0),visible(1)};
 for(auto &u:b.updates)if(u.urgent)reached[u.observer].insert(u.entity);
 for(int i=0;i<2;i++){auto&st=sess[i];if(st.fd<0)continue;for(auto j:st.presented)if(!reached[i].count(j)){if(sendUser(i,"D "+to_string(s.now)+" "+to_string(j)))st.removals++;}for(auto j:reached[i])if(!st.presented.count(j))sendUser(i,"S "+to_string(s.now)+" "+to_string(j)+" "+body(s.bodies.at(j)));st.presented=reached[i];}
 for(auto&u:b.updates){if(sess[u.observer].fd>=0&&sendUser(u.observer,"S "+to_string(u.tick)+" "+to_string(u.entity)+" "+body(u.state)))++sess[u.observer].updates;}
 for(int i=0;i<2;i++){sendUser(i,"T "+to_string(s.now));}tickTimes.push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());++ticks;
}
void sig(int){stopFlag=true;}
int main(int argc,char**argv){if(argc<2||argc>3)return 2;bool pressure=argc==3&&string(argv[2])=="overflow";signal(SIGTERM,sig);signal(SIGINT,sig);signal(SIGPIPE,SIG_IGN);int listener=socket(AF_INET,SOCK_STREAM,0);assert(listener>=0);fcntl(listener,F_SETFL,O_NONBLOCK);
 sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);addr.sin_port=0;assert(bind(listener,(sockaddr*)&addr,sizeof(addr))==0&&listen(listener,8)==0);socklen_t len=sizeof(addr);assert(getsockname(listener,(sockaddr*)&addr,&len)==0);
 s.gates.push_back({0,1,Matter,4,1e12});s.bodies[10]={0,0,0};s.bodies[11]={0,.5,0};s.bodies[30]={0,0,0};s.bodies[20]={0,12,0,Light,-1,0,.2};s.bodies[21]={1,12,0,Light,-1,0,.8};s.bodies[22]={0,10,0,Sound,-1,0,.4};s.bodies[23]={1,10,0,Sound,-1,0,.7};for(int i=100;i<132;i++)s.bodies[i]={0,double(10+i-100),0};
 if(pressure)for(int i=200;i<270;i++)s.bodies[i]={0,0,0};
 s.join(users);s.advance();cout<<ntohs(addr.sin_port)<<endl;
 auto next=Clock::now();while(!stopFlag&&ticks<600){
  vector<pollfd> p{{listener,POLLIN,0}};for(auto&[fd,c]:con)p.push_back({fd,short(POLLIN|(c.out.empty()?0:POLLOUT)),0});int pr=poll(p.data(),p.size(),2);if(pr<0&&errno!=EINTR)break;
  if(p[0].revents&POLLIN){while(true){int fd=accept(listener,nullptr,nullptr);if(fd<0)break;if(con.size()>=8){close(fd);continue;}fcntl(fd,F_SETFL,O_NONBLOCK);int one=1;setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof(one));con[fd]=Conn{fd,-1,"","",0};}}
  for(size_t k=1;k<p.size();k++){auto fd=p[k].fd;if(!con.count(fd))continue;
   if(p[k].revents&(POLLERR|POLLHUP|POLLNVAL)){closec(fd);continue;}
   if(p[k].revents&POLLIN){char buf[4096];int z=recv(fd,buf,sizeof(buf),0);if(z<=0){if(z==0||errno!=EAGAIN)closec(fd);continue;}
    auto&c=con.at(fd);if(c.id>=0)sess[c.id].bytesIn+=z;c.in.append(buf,z);if(c.in.size()>MaxIn){++malformed;closec(fd);continue;}
    while(con.count(fd)){auto&line=con.at(fd).in;auto at=line.find('\n');if(at==string::npos){if(line.size()>MaxFrame){++malformed;closec(fd);}break;}if(at>MaxFrame){++malformed;closec(fd);break;}string msg=line.substr(0,at);line.erase(0,at+1);handle(fd,msg);}
   }
   if(con.count(fd)&&(p[k].revents&POLLOUT)){auto &c=con.at(fd);auto z=send(fd,c.out.data(),c.out.size(),MSG_NOSIGNAL);if(z>0){if(c.id>=0)sess[c.id].bytesOut+=z;c.out.erase(0,z);}else if(z<0&&errno!=EAGAIN)closec(fd);}
  }
  auto now=Clock::now();if(started&&now>=next){tick();next+=std::chrono::microseconds(16667);if(next<now)next=now+std::chrono::microseconds(16667);}else if(!started)next=now;
 }
 for(auto &[fd,c]:con){close(fd);}close(listener);ofstream out(argv[1]);sort(tickTimes.begin(),tickTimes.end());auto pct=[&](double p){return tickTimes.empty()?0.:tickTimes[min(tickTimes.size()-1,size_t(p*tickTimes.size()))];};auto maxus=tickTimes.empty()?0:tickTimes.back();
 out<<"{\"ticks\":"<<ticks<<",\"tick_p50_us\":"<<pct(.50)<<",\"tick_p95_us\":"<<pct(.95)<<",\"tick_max_us\":"<<maxus<<",\"max_out_queue_bytes\":"<<maxQ<<",\"auth_or_malformed\":"<<malformed<<",\"duplicate_session_rejected\":"<<duplicateConn<<",\"overflow_disconnects\":"<<overflows<<",\"deferred_records\":"<<deferred<<",\"overdue_records\":"<<overdue<<",\"critical_excess\":"<<critical<<",\"sessions\":[";
 for(int i=0;i<2;i++){auto&st=sess[i];if(i)out<<",";out<<"{\"id\":"<<i<<",\"application_bytes_out\":"<<st.bytesOut<<",\"application_bytes_in\":"<<st.bytesIn<<",\"event_pushes\":"<<st.events<<",\"updates\":"<<st.updates<<",\"removals\":"<<st.removals<<",\"stale_rejected\":"<<st.stale<<",\"inputs\":"<<st.inputs<<",\"reconnects\":"<<st.reconnections<<",\"reset_baselines\":"<<st.resetCount<<",\"ack_tick\":"<<st.ackTick<<",\"ack_cursor\":"<<st.ackCursor<<",\"acks\":"<<st.acks<<",\"baseline_acknowledged\":"<<st.baselineAcknowledged<<",\"journal_size\":"<<st.journal.size()<<",\"latest_event\":"<<st.next-1<<"}";}out<<"]}\n";
}

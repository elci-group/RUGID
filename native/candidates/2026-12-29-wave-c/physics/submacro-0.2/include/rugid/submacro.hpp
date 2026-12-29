#pragma once
// RUGID Submacro 0.2 (0.1 reference retained), standalone CPU finite-volume pore-water / enthalpy reference.
// All persistent numerical state is integer; edge workers read immutable snapshots.
// Authored engineering candidate, no atomistic or calibrated material claims.
#include "submacro_pool.hpp"
#include <deque>
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>
namespace rugid_submacro {
using I=std::int64_t; using U=std::uint64_t;
constexpr I Q=65536, L=334; // latent µJ per µg of water; quantized cp below
constexpr I Ambient=20000, Tmin=-80000, Tmax=80000; // mK relative to 0°C
constexpr int Side=8, Limit=32760;
constexpr std::size_t MaxTiles=4096, MaxCells=MaxTiles*512, MaxEvents=65536, MaxNotices=200000;
struct Key {int x=0,y=0,z=0;
 bool operator<(Key b)const{return std::tie(x,y,z)<std::tie(b.x,b.y,b.z);}
 bool operator==(Key b)const{return x==b.x&&y==b.y&&z==b.z;}
};
inline Key plus(Key p,Key q){return{p.x+q.x,p.y+q.y,p.z+q.z};}
inline constexpr std::array<Key,6> dirs={{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}}};
inline int floor8(int x){return x>=0?x/Side:-((-x+Side-1)/Side);}
inline Key tile(Key c){return{floor8(c.x),floor8(c.y),floor8(c.z)};}
inline bool validTile(Key p){return p.x>=-Limit&&p.x<=Limit&&p.y>=-Limit&&p.y<=Limit&&p.z>=-Limit&&p.z<=Limit;}
inline bool validCell(Key p){return p.x>=-Limit*Side&&p.x<(Limit+1)*Side&&p.y>=-Limit*Side&&p.y<(Limit+1)*Side&&p.z>=-Limit*Side&&p.z<(Limit+1)*Side;}
inline Key cell(Key t,int x,int y,int z){return{t.x*Side+x,t.y*Side+y,t.z*Side+z};}
struct Profile {I capacity=250000,dryCp=1700000,waterQ=32768,heatQ=32768;
 bool valid()const{return capacity>=1&&capacity<=2000000&&dryCp>=1000&&dryCp<=20000000&&waterQ>=0&&waterQ<=Q&&heatQ>=0&&heatQ<=Q;}
 bool operator==(Profile p)const{return capacity==p.capacity&&dryCp==p.dryCp&&waterQ==p.waterQ&&heatQ==p.heatQ;}
};
struct State {I water=0,E=0; // µg water (liquid+ice), µJ relative to dry solid + ice at 0°C
 bool operator==(State s)const{return water==s.water&&E==s.E;} bool operator!=(State s)const{return !(*this==s);}
};
inline State base(Profile p){return{0,Ambient*p.dryCp/1000};}
inline I minE(Profile p,I m){return Tmin*(p.dryCp+2*m)/1000;}
inline I maxE(Profile p,I m){return Tmax*(p.dryCp+4*m)/1000+L*m;}
inline bool valid(Profile p,State s){return s.water>=0&&s.water<=p.capacity&&s.E>=minE(p,s.water)&&s.E<=maxE(p,s.water);}
struct Phase {I T=0,liquid=0,ice=0,cp=0;};
inline Phase phase(Profile p,State s){
 if(s.E<0)return{s.E*1000/(p.dryCp+2*s.water),0,s.water,p.dryCp+2*s.water};
 if(s.E<L*s.water){I w=s.E/L;return{0,w,s.water-w,p.dryCp+2*s.water+2*w};}
 return{(s.E-L*s.water)*1000/(p.dryCp+4*s.water),s.water,0,p.dryCp+4*s.water};
}
// Liquid carries enthalpy. 4 µJ/(µg K), quantized from water's sensible cp.
inline I liquidE(I mass,I temp){return mass*L+mass*4*std::max<I>(temp,0)/1000;}
enum class Kind:std::uint8_t{WaterIn=1,WaterOut=2,Energy=3};
struct Event {U tick=0,id=0;Key pos;Kind kind=Kind::Energy;I amount=0,temp=0;
 bool operator==(const Event& e)const{return tick==e.tick&&id==e.id&&pos==e.pos&&kind==e.kind&&amount==e.amount&&temp==e.temp;}
};
enum class Admission {Queued,Duplicate,Conflict,Stale,Invalid,Full};
struct Flux {I water=0,energy=0;}; // signed from edge.first to edge.second
struct Edge {Key a,b;bool operator<(const Edge& e)const{return a<e.a||(!(e.a<a)&&b<e.b);}};
struct Limits {std::size_t edges=300000,dirty=100000,notices=MaxNotices,scratchTiles=MaxTiles;};
struct BudgetExceeded:std::runtime_error{using std::runtime_error::runtime_error;};
struct StepReport {U tick=0;std::size_t activeTiles=0,edges=0,movingEdges=0,dirty=0,eventCount=0;I externalWater=0,externalE=0;std::size_t notices=0;};
struct Macro {
 I water=0,energy=0,ice=0,meanTemp=Ambient,surfaceWetQ=0,surfaceIceQ=0;
};
struct Optical { I albedoQ=Q,roughQ=Q,frostQ=0; };
inline Optical optical(Profile p,State s){
 auto f=phase(p,s);
 I wet=f.liquid*Q/p.capacity,ice=f.ice*Q/p.capacity;
 // Explicitly illustrative wet-darkening, roughness reduction, ice scatter.
 return{Q-wet*19661/Q+ice*6554/Q,Q-wet*26214/Q+ice*9830/Q,ice};
}
enum NoticeFlag:unsigned {WetOn=1,WetOff=2,IceOn=4,IceOff=8,OpticalBand=16};
inline unsigned transition(Profile p,State a,State b){
 auto A=phase(p,a),B=phase(p,b);auto oa=optical(p,a),ob=optical(p,b);
 bool wa=A.liquid*100>=p.capacity,wb=B.liquid*100>=p.capacity;
 bool ia=A.ice*100>=p.capacity,ib=B.ice*100>=p.capacity;
 unsigned r=0;if(wa!=wb)r|=wb?WetOn:WetOff;if(ia!=ib)r|=ib?IceOn:IceOff;
 if(oa.albedoQ/2048!=ob.albedoQ/2048||oa.roughQ/2048!=ob.roughQ/2048||oa.frostQ/2048!=ob.frostQ/2048)r|=OpticalBand;
 return r;
}
struct Notice {U tick=0;Key pos;State before,after;unsigned flags=0;};
inline I checkedAdd(I a,I b){
 if((b>0&&a>std::numeric_limits<I>::max()-b)||(b<0&&a<std::numeric_limits<I>::min()-b))throw std::overflow_error("ledger overflow");
 return a+b;
}
class World {
 std::map<Key,Profile> tiles_;
 std::map<Key,State> delta_;
 std::map<U,Event> queue_,seen_;
 U tick_=0,acked_=0;
 std::vector<Notice> outbox_;
 I externalM_=0,externalE_=0;
 using States=std::map<Key,State>;
 const Profile& profile(Key p)const{
   if(!validCell(p))throw std::out_of_range("cell coordinate");
   auto i=tiles_.find(tile(p));if(i==tiles_.end())throw std::out_of_range("sealed cell");
   return i->second;
 }
 State lookup(const States& s,Key p)const{auto it=s.find(p);return it==s.end()?base(profile(p)):it->second;}
 void store(States& s,Key p,State v)const{
   auto q=profile(p);if(!valid(q,v))throw std::domain_error("state outside material bounds");
   if(v==base(q))s.erase(p);else s[p]=v;
 }
 bool boundary(Key p)const{for(auto d:dirs)if(!contains(plus(p,d)))return true;return false;}
 bool validEvent(const Event&e)const{
   if(!e.id||!e.tick||!contains(e.pos)||!e.amount)return false;
   if(e.kind==Kind::Energy)return e.temp==0&&e.amount>=-10000000000LL&&e.amount<=10000000000LL;
   if((e.kind!=Kind::WaterIn&&e.kind!=Kind::WaterOut)||!boundary(e.pos)||e.amount<=0||e.amount>profile(e.pos).capacity)return false;
   return e.kind==Kind::WaterIn?(e.temp>=0&&e.temp<=Tmax):e.temp==0;
 }
 // Per-edge caps allocate at most 1/6 donor liquid and 1/6 receiver free
 // pore space from the old snapshot, so simultaneous six-face flux cannot overdraw.
 static Flux flux(Profile pa,State a,Profile pb,State b){
   Phase A=phase(pa,a),B=phase(pb,b);I wa=A.liquid*Q/pa.capacity,wb=B.liquid*Q/pb.capacity;
   I dw=0,advection=0;
   if(wa>wb){
     dw=std::min({(wa-wb)*std::min(pa.capacity,pb.capacity)/Q*std::min(pa.waterQ,pb.waterQ)/Q/12,A.liquid/6,(pb.capacity-b.water)/6});
     advection=liquidE(dw,A.T);
   }else if(wb>wa){
     I m=std::min({(wb-wa)*std::min(pa.capacity,pb.capacity)/Q*std::min(pa.waterQ,pb.waterQ)/Q/12,B.liquid/6,(pa.capacity-a.water)/6});
     dw=-m;advection=-liquidE(m,B.T);
   }
   I conduct=(A.T-B.T)*std::min(A.cp,B.cp)/1000*std::min(pa.heatQ,pb.heatQ)/Q/12;
   return{dw,conduct+advection};
 }
 #include "submacro_tiles.inc"
 static U hash(const std::vector<std::uint8_t>& b,std::size_t n){U h=14695981039346656037ULL;for(std::size_t i=0;i<n;++i){h^=b[i];h*=1099511628211ULL;}return h;}
 struct Out{
   std::vector<std::uint8_t> b;
   void put(U x){for(unsigned k=0;k<8;++k)b.push_back(std::uint8_t(x>>(8*k)));}
   void si(I x){put(static_cast<U>(x));} void key(Key p){si(p.x);si(p.y);si(p.z);}
   void event(Event e){put(e.tick);put(e.id);key(e.pos);put(static_cast<U>(e.kind));si(e.amount);si(e.temp);}
   void notice(Notice n){put(n.tick);key(n.pos);si(n.before.water);si(n.before.E);si(n.after.water);si(n.after.E);put(n.flags);}
 };
 struct In{
   const std::vector<std::uint8_t>& b;std::size_t p=0,end;
   U get(){if(p>end||end-p<8)throw std::invalid_argument("short snapshot");U x=0;for(unsigned k=0;k<8;++k)x|=U(b[p++])<<(8*k);return x;}
   I si(){U x=get();if(x<=U(std::numeric_limits<I>::max()))return I(x);return -1-I(~x);}
   Key key(){I x=si(),y=si(),z=si();if(x<std::numeric_limits<int>::min()||x>std::numeric_limits<int>::max()||y<std::numeric_limits<int>::min()||y>std::numeric_limits<int>::max()||z<std::numeric_limits<int>::min()||z>std::numeric_limits<int>::max())throw std::invalid_argument("snapshot coordinate");return{int(x),int(y),int(z)};}
   Event event(){Event e;e.tick=get();e.id=get();e.pos=key();auto k=get();if(k<1||k>3)throw std::invalid_argument("event kind");e.kind=Kind(k);e.amount=si();e.temp=si();return e;}
 };
public:
 static constexpr U SnapshotVersion=2;
 bool addTile(Key t,Profile p={}){
   if(tick_||!delta_.empty()||!queue_.empty()||!seen_.empty()||!validTile(t)||!p.valid()||tiles_.size()>=MaxTiles)return false;
   return tiles_.emplace(t,p).second;
 }
 bool contains(Key p)const{return validCell(p)&&tiles_.count(tile(p));}
 U tick()const{return tick_;} std::size_t dirty()const{return delta_.size();}
 std::size_t tileCount()const{return tiles_.size();}
 const std::vector<Notice>& notices()const{return outbox_;}
 U acknowledgedThrough()const{return acked_;}
 // Consumer persists its (tick,cell) watermark, then acknowledges complete generations.
 bool acknowledgeThrough(U t){
   if(t<acked_||t>tick_)return false;
   auto i=std::upper_bound(outbox_.begin(),outbox_.end(),t,[](U v,const Notice& n){return v<n.tick;});
   outbox_.erase(outbox_.begin(),i);acked_=t;return true;
 }
 std::size_t pending()const{return queue_.size();} std::size_t receiptCount()const{return seen_.size();}
 I externalWater()const{return externalM_;}I externalEnergy()const{return externalE_;}
 State state(Key p)const{return lookup(delta_,p);}
 Profile material(Key p)const{return profile(p);}
 Phase phases(Key p)const{return phase(profile(p),state(p));}
 std::pair<I,I> totals()const{
   I m=0,e=0;
   for(const auto&t:tiles_)e=checkedAdd(e,base(t.second).E*512);
   for(const auto&s:delta_){m=checkedAdd(m,s.second.water);e=checkedAdd(e,s.second.E-base(profile(s.first)).E);}
   return{m,e};
 }
 Admission submit(Event e){
   auto m=seen_.find(e.id);if(m!=seen_.end())return m->second==e?Admission::Duplicate:Admission::Conflict;
   m=queue_.find(e.id);if(m!=queue_.end())return m->second==e?Admission::Duplicate:Admission::Conflict;
   if(e.tick<=tick_)return Admission::Stale;
   if(!validEvent(e)||e.tick-tick_>1000000000ULL)return Admission::Invalid;
   if(seen_.size()+queue_.size()>=MaxEvents)return Admission::Full;
   queue_.emplace(e.id,e);return Admission::Queued;
 }
 bool cancel(U id){return queue_.erase(id)!=0;} // uncommitted only
 // A commit is transactional: all tick events, edge deltas, ledgers and receipts
 // are staged; state/queues/tick only swap after every validation succeeds.
 StepReport step(unsigned workers=1,Limits limits={}){return stepImpl(workers,limits,nullptr);}
 StepReport step(Pool& pool,Limits limits={}){
   if(!limits.scratchTiles||limits.scratchTiles>MaxTiles)throw std::invalid_argument("scratch tile count");
   return stepImpl(pool.lanes(),limits,&pool);
 }
private:
 StepReport stepImpl(unsigned workers,Limits limits,Pool* pool){
   if(tiles_.empty()||workers<1||workers>32||tick_==std::numeric_limits<U>::max()||!limits.edges||limits.edges>6*MaxCells||!limits.dirty||limits.dirty>MaxCells||limits.notices>MaxNotices)throw std::invalid_argument("step configuration");
   if(delta_.size()>limits.dirty||outbox_.size()>limits.notices)throw BudgetExceeded("existing state exceeds budget");
   States work=delta_;
   I dm=0,de=0;std::vector<Event> selected;
   for(const auto& q:queue_)if(q.second.tick==tick_+1)selected.push_back(q.second);
   for(const auto&e:selected){
     State v=lookup(work,e.pos);auto p=profile(e.pos);auto f=phase(p,v);
     I mass=0,energy=0;
     if(e.kind==Kind::WaterIn){mass=e.amount;energy=liquidE(mass,e.temp);}
     else if(e.kind==Kind::WaterOut){if(f.liquid<e.amount)throw std::domain_error("not enough liquid");mass=-e.amount;energy=-liquidE(e.amount,f.T);}
     else energy=e.amount;
     v.water=checkedAdd(v.water,mass);v.E=checkedAdd(v.E,energy);store(work,e.pos,v);
     if(work.size()>limits.dirty)throw BudgetExceeded("state budget");
     dm=checkedAdd(dm,mass);de=checkedAdd(de,energy);
   }
   FastReport fr;
   if(pool)fr=solveTiles(work,*pool,limits);else{
   std::set<Edge> sedges;std::set<Key> active;
   for(const auto& s:work){
     active.insert(tile(s.first));
     for(auto d:dirs){Key b=plus(s.first,d);if(!contains(b))continue;active.insert(tile(b));Key a=s.first;if(b<a)std::swap(a,b);sedges.insert({a,b});if(sedges.size()>limits.edges)throw BudgetExceeded("edge budget");}
   }
   std::vector<Edge> edges(sedges.begin(),sedges.end());
   struct Input{Profile a,b;State sa,sb;};std::vector<Input> in;in.reserve(edges.size());
   for(auto e:edges)in.push_back({profile(e.a),profile(e.b),lookup(work,e.a),lookup(work,e.b)});
   std::vector<Flux> out(edges.size());
   auto task=[&](std::size_t a,std::size_t b){for(;a<b;++a)out[a]=flux(in[a].a,in[a].sa,in[a].b,in[a].sb);};
   unsigned n=std::max(1u,std::min(workers,unsigned(edges.size())));
   if(n==1)task(0,edges.size());else{
     std::vector<std::thread> ts;ts.reserve(n);
     try{for(unsigned j=0;j<n;++j)ts.emplace_back(task,edges.size()*j/n,edges.size()*(j+1)/n);}
     catch(...){for(auto&t:ts)t.join();throw;}
     for(auto&t:ts)t.join();
   }
   // Canonical, ordered integer reduction. No concurrent mutation or output depends on completion order.
   std::map<Key,State> changes;std::size_t moved=0;
   for(std::size_t j=0;j<edges.size();++j){auto f=out[j];if(f.water==0&&f.energy==0)continue;++moved;auto&a=changes[edges[j].a];auto&b=changes[edges[j].b];a.water=checkedAdd(a.water,-f.water);a.E=checkedAdd(a.E,-f.energy);b.water=checkedAdd(b.water,f.water);b.E=checkedAdd(b.E,f.energy);}
   I mBalance=0,eBalance=0;
   for(const auto& d:changes){auto v=lookup(work,d.first);v.water=checkedAdd(v.water,d.second.water);v.E=checkedAdd(v.E,d.second.E);store(work,d.first,v);mBalance=checkedAdd(mBalance,d.second.water);eBalance=checkedAdd(eBalance,d.second.E);}
   if(mBalance||eBalance)throw std::logic_error("nonconservative reduction");
   fr={active.size(),edges.size(),moved};}
   if(work.size()>limits.dirty)throw BudgetExceeded("state budget");
   // Derive durable transitions from full pre-commit vs final state, coalesced per cell.
   // Ordered union traversal yields stable (tick,cell) keys independent of worker count.
   auto nextOutbox=outbox_;std::size_t oldNotices=nextOutbox.size();
   auto a=delta_.cbegin();auto b=work.cbegin();
   while(a!=delta_.cend()||b!=work.cend()){
     Key k=(b==work.cend()||(a!=delta_.cend()&&a->first<b->first))?a->first:b->first;
     auto p=profile(k);State before=base(p),after=before;
     if(a!=delta_.cend()&&a->first==k){before=a->second;++a;}
     if(b!=work.cend()&&b->first==k){after=b->second;++b;}
     if(before!=after){unsigned flags=transition(p,before,after);if(flags){
       if(nextOutbox.size()>=limits.notices)throw BudgetExceeded("unacknowledged event budget");
       nextOutbox.push_back({tick_+1,k,before,after,flags});
     }}
   }
   const I newM=checkedAdd(externalM_,dm),newE=checkedAdd(externalE_,de);
   // Allocate receipts before commit to preserve strong exception guarantee.
   auto nextQueue=queue_,nextSeen=seen_;
   for(auto e:selected){nextQueue.erase(e.id);nextSeen.emplace(e.id,e);}
   std::size_t newNotices=nextOutbox.size()-oldNotices;delta_.swap(work);queue_.swap(nextQueue);seen_.swap(nextSeen);outbox_.swap(nextOutbox);externalM_=newM;externalE_=newE;++tick_;
   return{tick_,fr.active,fr.edges,fr.moved,delta_.size(),selected.size(),dm,de,newNotices};
 }
public:
 // Fast-forward only provably quiescent dry baseline; delayed events fence the skip.
 void runTo(U target,unsigned workers=1){
   if(target<tick_||workers<1||workers>32||tiles_.empty())throw std::invalid_argument("runTo");
   while(tick_<target){
     if(delta_.empty()){
       U fence=target;for(auto q:queue_)if(q.second.tick<=fence)fence=q.second.tick-1;
       if(fence>tick_){tick_=fence;continue;}
     }
     step(workers);
   }
 }
 Macro macro(Key t)const{
   auto it=tiles_.find(t);if(it==tiles_.end())throw std::out_of_range("unknown macro tile");
   auto p=it->second;Macro a;I T=0,wet=0,ice=0;
   for(int z=0;z<Side;++z)for(int y=0;y<Side;++y)for(int x=0;x<Side;++x){auto s=state(cell(t,x,y,z));auto f=phase(p,s);a.water+=s.water;a.energy+=s.E;a.ice+=f.ice;T+=f.T;if(y==Side-1){wet+=f.liquid*Q/p.capacity;ice+=f.ice*Q/p.capacity;}}
   a.meanTemp=T/512;a.surfaceWetQ=wet/64;a.surfaceIceQ=ice/64;return a;
 }
 Optical top(Key t,int x,int z)const{
   if(x<0||x>=Side||z<0||z>=Side)throw std::out_of_range("chart");
   auto c=cell(t,x,Side-1,z);return optical(profile(c),state(c));
 }
 std::vector<std::uint8_t> checkpoint()const{
   Out o;o.put(0x314f5243494d4752ULL);o.put(SnapshotVersion);o.put(tick_);o.put(acked_);o.si(externalM_);o.si(externalE_);
   o.put(tiles_.size());for(auto&t:tiles_){o.key(t.first);auto p=t.second;o.si(p.capacity);o.si(p.dryCp);o.si(p.waterQ);o.si(p.heatQ);}
   o.put(delta_.size());for(auto&s:delta_){o.key(s.first);o.si(s.second.water);o.si(s.second.E);}
   o.put(queue_.size());for(auto&e:queue_)o.event(e.second);
   o.put(seen_.size());for(auto&e:seen_)o.event(e.second);
   o.put(outbox_.size());for(auto n:outbox_)o.notice(n);
   o.put(hash(o.b,o.b.size()));return o.b;
 }
 static World restore(const std::vector<std::uint8_t>& b){
   if(b.size()<96||b.size()>140000000)throw std::invalid_argument("snapshot length");
   In tail{b,b.size()-8,b.size()};if(tail.get()!=hash(b,b.size()-8))throw std::invalid_argument("snapshot checksum");
   In in{b,0,b.size()-8};if(in.get()!=0x314f5243494d4752ULL||in.get()!=SnapshotVersion)throw std::invalid_argument("snapshot magic/version");
   World w;w.tick_=in.get();w.acked_=in.get();if(w.acked_>w.tick_)throw std::invalid_argument("ack watermark");w.externalM_=in.si();w.externalE_=in.si();
   U nt=in.get();if(!nt||nt>MaxTiles)throw std::invalid_argument("tile count");
   Key prev{};bool first=true;
   for(U j=0;j<nt;++j){auto k=in.key();Profile p{in.si(),in.si(),in.si(),in.si()};if(!validTile(k)||!p.valid()||(!first&&!(prev<k)))throw std::invalid_argument("tile record");w.tiles_.emplace(k,p);prev=k;first=false;}
   U nc=in.get();if(nc>nt*512)throw std::invalid_argument("delta count");first=true;
   for(U j=0;j<nc;++j){Key k=in.key();State s{in.si(),in.si()};if(!w.contains(k)||(!first&&!(prev<k))||!valid(w.profile(k),s)||s==base(w.profile(k)))throw std::invalid_argument("delta record");w.delta_.emplace(k,s);prev=k;first=false;}
   U nq=in.get();if(nq>MaxEvents)throw std::invalid_argument("pending count");U id=0;
   for(U j=0;j<nq;++j){auto e=in.event();if(e.id<=id||e.tick<=w.tick_||e.tick-w.tick_>1000000000ULL||!w.validEvent(e))throw std::invalid_argument("pending record");w.queue_.emplace(e.id,e);id=e.id;}
   U ns=in.get();if(ns>MaxEvents-nq)throw std::invalid_argument("receipt count");id=0;
   for(U j=0;j<ns;++j){auto e=in.event();if(e.id<=id||e.tick>w.tick_||w.queue_.count(e.id)||!w.validEvent(e))throw std::invalid_argument("receipt record");w.seen_.emplace(e.id,e);id=e.id;}
   U nn=in.get();if(nn>MaxNotices)throw std::invalid_argument("notice count");
   U lastTick=0;Key lastCell{};w.outbox_.reserve(nn);
   for(U j=0;j<nn;++j){
     Notice n;n.tick=in.get();n.pos=in.key();n.before={in.si(),in.si()};n.after={in.si(),in.si()};U flags=in.get();
     if(n.tick<=w.acked_||n.tick>w.tick_||n.tick<lastTick||(n.tick==lastTick&&!(lastCell<n.pos))||!w.contains(n.pos)||flags==0||flags>31)throw std::invalid_argument("notice record");
     auto p=w.profile(n.pos);if(!valid(p,n.before)||!valid(p,n.after)||transition(p,n.before,n.after)!=flags)throw std::invalid_argument("notice transition");
     n.flags=unsigned(flags);w.outbox_.push_back(n);lastTick=n.tick;lastCell=n.pos;
   }
   if(in.p!=in.end)throw std::invalid_argument("trailing snapshot bytes");
   auto total=w.totals();I baseline=0;for(auto&t:w.tiles_)baseline=checkedAdd(baseline,base(t.second).E*512);
   if(total.first!=w.externalM_||total.second-baseline!=w.externalE_)throw std::invalid_argument("ledger mismatch");
   return w;
 }
};
} // namespace rugid_submacro

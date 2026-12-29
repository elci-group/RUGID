#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#include <openssl/sha.h>

namespace rugid::tree {
using Bytes=std::vector<uint8_t>;
using Digest=std::array<uint8_t,32>;
inline void require(bool ok,const char* why) { if(!ok) throw std::runtime_error(why); }
inline Digest digest(const Bytes& x) { Digest h{}; SHA256(x.data(),x.size(),h.data()); return h; }
inline std::string hex(const Digest& h) { static const char c[]="0123456789abcdef"; std::string s; for(auto x:h){s+=c[x>>4];s+=c[x&15];}return s; }
inline void put(Bytes& a,uint64_t n,unsigned sz){for(unsigned i=0;i<sz;i++)a.push_back(uint8_t(n>>(8*i)));}
inline void put_hash(Bytes& a,const Digest& h){a.insert(a.end(),h.begin(),h.end());}
struct Reader {
 const Bytes& bytes;size_t p=0;
 uint64_t get(unsigned sz){require(sz<=8&&p<=bytes.size()&&sz<=bytes.size()-p,"truncated");uint64_t n=0;for(unsigned i=0;i<sz;i++)n|=uint64_t(bytes[p++])<<(8*i);return n;}
 Digest hash(){Digest h{};for(auto&v:h)v=uint8_t(get(1));return h;}
 void tail()const{require(p==bytes.size(),"trailing bytes");}
};
inline uint64_t mix(uint64_t x){x+=0x9e3779b97f4a7c15ULL;x=(x^(x>>30))*0xbf58476d1ce4e5b9ULL;x=(x^(x>>27))*0x94d049bb133111ebULL;return x^(x>>31);}
inline uint64_t stable_id(uint32_t tree,uint16_t branch,uint16_t slot=0){return (uint64_t(tree)<<32)|(uint64_t(branch)<<16)|slot;}
constexpr uint32_t HOURS_PER_YEAR=365u*24, Q=65535;
constexpr uint16_t MAX_BRANCH=781, MAX_SLOT=192;
enum class Species:uint8_t { LondonPlane, Lime, PedunculateOak, SilverBirch, Sycamore, HorseChestnut };
struct Preset { const char* name; uint32_t height_mm; uint16_t trunk_radius_mm, mature_years;uint8_t children[4];uint16_t spread_permille[4],len_permille[4];uint16_t leaves_per_twig,blade_mm,bud_day,fall_day; };
inline constexpr Preset PRESETS[]={
 {"London plane (visual archetype)",24000,580,28,{5,5,4,4},{630,850,950,900},{385,520,520,480},128,142,99,302},
 {"Lime (visual archetype)",21000,420,25,{5,4,5,3},{570,750,870,850},{390,500,540,470},160,94,103,297},
 {"Pedunculate oak (visual archetype)",22500,650,42,{4,5,4,4},{800,950,975,950},{385,570,540,500},144,113,108,309},
 {"Silver birch (visual archetype)",18000,255,22,{5,4,4,3},{480,620,710,800},{320,480,550,510},128,53,92,282},
 {"Sycamore (visual archetype)",23500,520,32,{5,5,4,3},{640,800,915,900},{370,530,520,500},160,124,96,292},
 {"Horse chestnut (visual archetype)",22000,610,30,{4,5,4,3},{720,880,960,930},{390,560,530,490},112,205,95,284}
};
inline const Preset& preset(Species s){require(unsigned(s)<sizeof(PRESETS)/sizeof(*PRESETS),"species");return PRESETS[unsigned(s)];}
struct Loss {uint16_t branch,slot;uint32_t cohort; bool operator<(const Loss& b)const{return branch<b.branch||(branch==b.branch&&(slot<b.slot||(slot==b.slot&&cohort<b.cohort)));}bool operator==(const Loss& b)const{return branch==b.branch&&slot==b.slot&&cohort==b.cohort;}};
struct State {
 uint32_t tree_id=0; uint64_t seed=0; Species species=Species::LondonPlane;
 uint32_t tick=0,seq=0;
 uint16_t health=Q, water=Q;
 uint64_t growth_hours_q=0; // exact vitality integral; no truncation on event splits
 std::vector<uint16_t> cuts;std::vector<Loss> losses;
 Digest head{};
};
inline uint32_t cohort(uint32_t tick){return tick/HOURS_PER_YEAR;}
inline int32_t mul_div(int64_t a,int64_t b,int64_t d){return int32_t((a*b)/d);}
inline uint16_t parent_index(uint16_t i){return i==1?0:uint16_t((i-2)/5+1);}
inline uint16_t child_index(uint16_t p,unsigned slot){return uint16_t((p-1)*5+2+slot);}
inline unsigned depth_of(uint16_t i){unsigned d=0;while(i>1){i=parent_index(i);++d;}return d;}
inline bool valid_branch(Species s,uint16_t i){
 if(i==0||i>MAX_BRANCH)return false;
 const auto& p=preset(s);
 while(i>1){unsigned dep=depth_of(i);if(dep>4||unsigned((i-2)%5)>=p.children[dep-1])return false;i=parent_index(i);}return true;
}
inline bool cut(const State& s,uint16_t i){while(i){if(std::binary_search(s.cuts.begin(),s.cuts.end(),i))return true;i=parent_index(i);}return false;}
inline void validate_state(const State& s){
 require(s.tree_id!=0,"tree id 0 reserved");preset(s.species);
 require(s.growth_hours_q<=uint64_t(std::numeric_limits<uint32_t>::max())*Q,"growth range");
 require(s.cuts.size()<=MAX_BRANCH&&s.losses.size()<=size_t(MAX_BRANCH)*MAX_SLOT,"sparse record bound");
 require(std::is_sorted(s.cuts.begin(),s.cuts.end())&&std::adjacent_find(s.cuts.begin(),s.cuts.end())==s.cuts.end(),"cut set noncanonical");
 require(std::is_sorted(s.losses.begin(),s.losses.end())&&std::adjacent_find(s.losses.begin(),s.losses.end())==s.losses.end(),"loss set noncanonical");
 for(auto i:s.cuts)require(valid_branch(s.species,i),"invalid cut");
 for(auto a:s.losses)require(valid_branch(s.species,a.branch)&&depth_of(a.branch)==4&&a.slot&&a.slot<=preset(s.species).leaves_per_twig&&a.cohort==cohort(s.tick),"invalid loss");
}
inline Bytes state_core(const State&s){
 validate_state(s);Bytes b;put(b,0x314d4354,4);put(b,1,2);put(b,s.tree_id,4);put(b,s.seed,8);put(b,uint8_t(s.species),1);put(b,s.tick,4);put(b,s.seq,4);put(b,s.health,2);put(b,s.water,2);put(b,s.growth_hours_q,8);put(b,s.cuts.size(),2);
 for(auto c:s.cuts)put(b,c,2);
 put(b,s.losses.size(),4);for(auto l:s.losses){put(b,l.branch,2);put(b,l.slot,2);put(b,l.cohort,4);}return b;
}
inline State make_tree(uint32_t id,uint64_t seed,Species species,uint32_t initial_age_hours=0,uint32_t tick=0){
 State s;s.tree_id=id;s.seed=seed;s.species=species;s.tick=tick;s.growth_hours_q=uint64_t(initial_age_hours)*Q;s.head=digest(state_core(s));return s;
}
inline void advance(State& s,uint32_t tick){
 require(tick>=s.tick,"decreasing tick");const uint64_t dt=tick-s.tick;
 const uint64_t vitality=std::min(s.health,s.water); // integrated old health/water until event
 const uint64_t cap=uint64_t(std::numeric_limits<uint32_t>::max())*Q;
 s.growth_hours_q=std::min(cap,s.growth_hours_q+dt*vitality);
 if(cohort(s.tick)!=cohort(tick)){s.losses.clear();} s.tick=tick;
}
inline Bytes snapshot(const State&s){
 Bytes b=state_core(s);put_hash(b,s.head);auto h=digest(b);put_hash(b,h);return b;
}
inline State rehydrate(const Bytes& b){
 require(b.size()>=64&&b.size()<=uint64_t(MAX_BRANCH)*MAX_SLOT*8+4096,"snapshot size");
 Bytes body(b.begin(),b.end()-32);Digest expected{};std::copy(b.end()-32,b.end(),expected.begin());require(digest(body)==expected,"snapshot checksum");
 Reader r{body};require(r.get(4)==0x314d4354&&r.get(2)==1,"snapshot magic/version");State s;
 s.tree_id=r.get(4);s.seed=r.get(8);s.species=Species(r.get(1));s.tick=r.get(4);s.seq=r.get(4);s.health=r.get(2);s.water=r.get(2);s.growth_hours_q=r.get(8);
 auto n=r.get(2);require(n<=MAX_BRANCH,"cut count");for(uint64_t i=0;i<n;i++)s.cuts.push_back(r.get(2));n=r.get(4);require(n<=size_t(MAX_BRANCH)*MAX_SLOT,"loss count");
 for(uint64_t i=0;i<n;i++){Loss l;l.branch=r.get(2);l.slot=r.get(2);l.cohort=r.get(4);s.losses.push_back(l);}
 s.head=r.hash();r.tail();validate_state(s);require(snapshot(s)==b,"snapshot noncanonical");return s;
}
// Fixed event schema: version, tree, sequence, effective tick, operation, branch/slot/value, parent SHA-256, current SHA-256.
// Integrity is not authentication/signing; callers must secure the journal and checkpoint.
enum class Op:uint8_t{Advance=1,Health=2,Water=3,Prune=4,Restore=5,LeafLoss=6};
struct Event {uint32_t tree_id,seq,tick;Op op;uint16_t branch,slot,value;Digest parent{},hash{};};
inline Bytes event_core(const Event&e){Bytes b;put(b,0x314a4354,4);put(b,1,2);put(b,e.tree_id,4);put(b,e.seq,4);put(b,e.tick,4);put(b,uint8_t(e.op),1);put(b,e.branch,2);put(b,e.slot,2);put(b,e.value,2);put_hash(b,e.parent);return b;}
inline Bytes encode(const Event&e){auto b=event_core(e);put_hash(b,e.hash);return b;}
constexpr size_t EVENT_SIZE=89;
inline Event decode(const Bytes& b){
 require(b.size()==EVENT_SIZE,"event size");Reader r{b};require(r.get(4)==0x314a4354&&r.get(2)==1,"event version");Event e{};e.tree_id=r.get(4);e.seq=r.get(4);e.tick=r.get(4);e.op=Op(r.get(1));e.branch=r.get(2);e.slot=r.get(2);e.value=r.get(2);e.parent=r.hash();e.hash=r.hash();r.tail();require(digest(event_core(e))==e.hash,"event checksum");return e;
}
inline Event author(const State&s,uint32_t tick,Op op,uint16_t branch=0,uint16_t slot=0,uint16_t value=0){
 require(s.seq!=std::numeric_limits<uint32_t>::max(),"sequence overflow");Event e{s.tree_id,s.seq+1,tick,op,branch,slot,value,s.head,{}};e.hash=digest(event_core(e));return e;
}
inline bool apply(State& s,const Event&e){
 require(e.tree_id==s.tree_id,"wrong tree");require(digest(event_core(e))==e.hash,"event checksum");
 if(e.seq==s.seq&&e.hash==s.head)return false; // exact immediate duplicate no-op
 require(s.seq!=std::numeric_limits<uint32_t>::max()&&e.seq==s.seq+1,"stale / gap / reorder");
 require(e.parent==s.head,"parent mismatch");require(e.tick>=s.tick,"decreasing tick");
 // Validate all fields before mutation. Apply to copy; refusal leaves original bytes untouched.
 State n=s;advance(n,e.tick);
 switch(e.op){
 case Op::Advance: require(!e.branch&&!e.slot&&!e.value,"advance payload");break;
 case Op::Health: require(!e.branch&&!e.slot,"health payload");n.health=e.value;break;
 case Op::Water: require(!e.branch&&!e.slot,"water payload");n.water=e.value;break;
 case Op::Prune:{require(valid_branch(n.species,e.branch)&&!e.slot&&!e.value,"prune payload");auto p=std::lower_bound(n.cuts.begin(),n.cuts.end(),e.branch);require(p==n.cuts.end()||*p!=e.branch,"already pruned");n.cuts.insert(p,e.branch);break;}
 case Op::Restore:{require(valid_branch(n.species,e.branch)&&!e.slot&&!e.value,"restore payload");auto p=std::lower_bound(n.cuts.begin(),n.cuts.end(),e.branch);require(p!=n.cuts.end()&&*p==e.branch,"not pruned");n.cuts.erase(p);break;}
 case Op::LeafLoss:{require(!e.value&&valid_branch(n.species,e.branch)&&depth_of(e.branch)==4&&e.slot&&e.slot<=preset(n.species).leaves_per_twig&&!cut(n,e.branch),"leaf loss payload");Loss l{e.branch,e.slot,cohort(n.tick)};auto p=std::lower_bound(n.losses.begin(),n.losses.end(),l);require(p==n.losses.end()||!(*p==l),"already shed");n.losses.insert(p,l);break;}
 default:throw std::runtime_error("unknown op");
 }
 n.seq=e.seq;n.head=e.hash;validate_state(n);s=std::move(n);return true;
}
inline void append(State& s,Bytes& journal,const Event& e){
 State next=s;bool changed=apply(next,e);if(!changed)return;
 auto b=encode(e);journal.insert(journal.end(),b.begin(),b.end());s=std::move(next);
}
inline State replay(const State& base,const Bytes& journal){
 require(journal.size()%EVENT_SIZE==0,"truncated journal");State s=base;
 for(size_t i=0;i<journal.size();i+=EVENT_SIZE){Bytes b(journal.begin()+i,journal.begin()+i+EVENT_SIZE);require(apply(s,decode(b)),"duplicated canonical event");}return s;
}
inline bool replay_idempotent(State& active,const State& trusted_base,const Bytes& full_journal){
 State candidate=replay(trusted_base,full_journal);
 if(snapshot(active)==snapshot(candidate))return false;
 // Compare active state to exact prefix from trusted base, not a guessed checkpoint.
 require(active.tree_id==candidate.tree_id&&active.seq>=trusted_base.seq&&active.seq<=candidate.seq,"active not in journal range");
 State prefix=trusted_base;for(size_t i=0;i<full_journal.size()&&prefix.seq<active.seq;i+=EVENT_SIZE){
  Bytes b(full_journal.begin()+i,full_journal.begin()+i+EVENT_SIZE);apply(prefix,decode(b));}
 require(snapshot(prefix)==snapshot(active),"active not on journal chain");active=std::move(candidate);return true;
}
// Deterministic quantized branch graph. IDs reserve slot 0 for branches. All local coordinates millimetres, Y up.
// Topology fixed by species/seed-independent radix-5 path, not traversal order or visibility. Growth scales same skeleton.
struct Vec3 {int32_t x,y,z;};
inline Vec3 plus(Vec3 a,Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Vec3 minus(Vec3 a,Vec3 b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline Vec3 scale(Vec3 a,int32_t n,int32_t d){return {mul_div(a.x,n,d),mul_div(a.y,n,d),mul_div(a.z,n,d)};}
inline constexpr int16_t COS[32]={32767,32137,30273,27245,23170,18204,12539,6393,0,-6393,-12539,-18204,-23170,-27245,-30273,-32137,-32767,-32137,-30273,-27245,-23170,-18204,-12539,-6393,0,6393,12539,18204,23170,27245,30273,32137};
struct Branch {
 uint64_t id=0,parent_id=0,growth_stamp=0;uint16_t branch_index=0,leaf_slots=0;
 Vec3 start{},end{};uint16_t radius_mm=0,tip_radius_mm=0;uint8_t depth=0;bool active=false;
};
inline uint32_t maturity(const State&s){uint64_t denom=uint64_t(preset(s.species).mature_years)*HOURS_PER_YEAR;return uint32_t(std::min<uint64_t>(Q,s.growth_hours_q/denom));}
inline std::vector<Branch> branches(const State&s){
 validate_state(s);const auto&p=preset(s.species);uint32_t m=maturity(s);uint32_t grow=3800+uint64_t(Q-3800)*m/Q;std::vector<Branch> b;b.reserve(MAX_BRANCH);
 std::array<int,MAX_BRANCH+1> ix{};ix.fill(-1);
 for(uint16_t i=1;i<=MAX_BRANCH;i++){
  if(!valid_branch(s.species,i)){continue;} unsigned dep=depth_of(i);Branch a;a.id=stable_id(s.tree_id,i);a.growth_stamp=s.growth_hours_q;a.branch_index=i;a.depth=dep;a.leaf_slots=dep==4?p.leaves_per_twig:0;a.parent_id=dep?stable_id(s.tree_id,parent_index(i)):0;
  uint64_t rng=mix(s.seed^uint64_t(i)*0xa24baed4963ee407ULL);a.active=!cut(s,i)&&(dep==0||m>=dep*4300);
  if(!dep){a.start={0,0,0};int32_t h=mul_div(p.height_mm,grow,Q);a.end={mul_div(h,int32_t(rng%119)-59,1000),h,mul_div(h,int32_t((rng>>8)%101)-50,1000)};a.radius_mm=uint16_t(std::max(4,mul_div(p.trunk_radius_mm,grow,Q)));a.tip_radius_mm=std::max<uint16_t>(1,a.radius_mm/3);}
  else{
   const Branch& par=b.at(ix[parent_index(i)]);Vec3 pv=minus(par.end,par.start);
   unsigned child=(i-2)%5;uint16_t fraction=uint16_t((dep==1?450:350)+child*(dep==1?95:115)+((rng>>22)&31));fraction=std::min<uint16_t>(fraction,950);
   a.start=plus(par.start,scale(pv,fraction,1000));
   // Stem length shrinks geometrically from mature height; directional variation depends only on seed/path.
   int32_t len=mul_div(p.height_mm,grow,Q);for(unsigned k=0;k<dep;k++)len=mul_div(len,p.len_permille[k],1000);
   len=std::max(10,mul_div(len,850+((rng>>42)%301),1000));
   uint32_t yaw=(uint32_t(rng)+child*(32/p.children[dep-1]))&31;
   int32_t h=mul_div(len,p.spread_permille[dep-1],1000);
   int32_t y=mul_div(len,dep<=2?560:400,1000);
   Vec3 off{mul_div(h,COS[yaw],32767),y,mul_div(h,COS[(yaw+24)&31],32767)};
   // Bias descendants along parent axis, giving a recognisable outward crown rather than detached twigs.
   if(dep>1)off=plus(off,scale(pv,230,1000));
   a.end=plus(a.start,off);a.radius_mm=uint16_t(std::max(2,mul_div(par.radius_mm,dep==1?460:445,1000)));a.tip_radius_mm=std::max<uint16_t>(1,a.radius_mm/2);
  }
  ix[i]=int(b.size());b.push_back(a);
 }
 return b;
}
struct LeafSample {uint64_t id=0;Vec3 position{};uint16_t yaw=0,pitch=0,blade_mm=0,phase=0;uint32_t cohort=0;bool living=false;};
inline uint16_t leaf_density(const State&s){
 auto&p=preset(s.species);uint32_t day=(s.tick%HOURS_PER_YEAR)/24;uint32_t seasonal=0;
 if(day>=p.bud_day&&day<p.fall_day){seasonal=Q;uint32_t since=day-p.bud_day,until=p.fall_day-day;if(since<30)seasonal=std::min(seasonal,since*Q/30);if(until<35)seasonal=std::min(seasonal,until*Q/35);}
 return uint16_t(uint64_t(seasonal)*std::min(s.health,s.water)/Q);
}
inline bool leaf_active(const State& s,const Branch& b,uint16_t slot){
 require(b.leaf_slots&&slot&&slot<=b.leaf_slots&&b.id==stable_id(s.tree_id,b.branch_index),"leaf slot");
 if(maturity(s)<depth_of(b.branch_index)*4300||cut(s,b.branch_index))return false;
 uint64_t rng=mix(s.seed^stable_id(s.tree_id,b.branch_index,slot));if((rng&65535)>=leaf_density(s))return false;
 return !std::binary_search(s.losses.begin(),s.losses.end(),Loss{b.branch_index,slot,cohort(s.tick)});
}
inline LeafSample leaf(const State&s,const Branch&b,uint16_t slot){
 require(b.leaf_slots&&slot&&slot<=b.leaf_slots&&b.id==stable_id(s.tree_id,b.branch_index),"leaf slot");
 require(b.growth_stamp==s.growth_hours_q,"stale branch geometry");
 LeafSample a;a.id=stable_id(s.tree_id,b.branch_index,slot);uint64_t rng=mix(s.seed^a.id);Vec3 v=minus(b.end,b.start);
 int32_t t=180+((rng>>16)%821),radius=40+((rng>>29)%180);uint32_t yaw=(rng>>12)&31;
 a.position=plus(plus(b.start,scale(v,t,1000)),Vec3{mul_div(radius,COS[yaw],32767),int32_t((rng>>41)%121)-60,mul_div(radius,COS[(yaw+24)&31],32767)});
 a.yaw=uint16_t(rng>>32);a.pitch=uint16_t(rng>>48);a.phase=uint16_t(rng>>16);a.blade_mm=uint16_t(std::max(12,mul_div(preset(s.species).blade_mm,750+((rng>>43)%501),1000)));a.cohort=cohort(s.tick);a.living=leaf_active(s,b,slot);return a;
}
} // namespace rugid::tree

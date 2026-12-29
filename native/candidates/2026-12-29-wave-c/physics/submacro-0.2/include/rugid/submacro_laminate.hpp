#pragma once
#include "submacro.hpp"
#include <type_traits>
namespace rugid_submacro {
// Sealed, homogeneous, dry sensible-heat scalar column. Opt-in reference
// coupler for a single macro cell, NOT wet/frost, molecule or atom dynamics.
// Cell-centred finite volumes; insulating end faces. Each substep represents
// r=D*dt/dx², specified as Q16 (0<=r<=1/2). No fitted material D is supplied.
template<unsigned N>class DryColumn {
 static_assert(N>=2&&N<=64,"column supports 2..64 layers");
 Key pos_;U tick_;Profile p_;I a_;std::array<I,N> e_{};
 static U fingerprint(const std::vector<unsigned char>& b,std::size_t n){
   U h=14695981039346656037ull;for(std::size_t i=0;i<n;++i){h^=b[i];h*=1099511628211ull;}return h;
 }
 I cp()const{return p_.dryCp/N;}
 void check(const std::array<I,N>&v)const{
   for(I e:v)if(e<cp()*(Tmin/1000)||e>cp()*(Tmax/1000))throw std::domain_error("sublayer energy outside dry bounds");
 }
 static I sum(const std::array<I,N>& v){I t=0;for(I x:v)t=checkedAdd(t,x);return t;}
 void validateOwner(const World& w)const{
   if(w.tick()!=tick_||!(w.material(pos_)==p_)||w.state(pos_)!=State{0,sum(e_)})throw std::logic_error("column and macro checkpoint do not match");
 }
 public:
 DryColumn(const World& w,Key pos,I fourierQ):pos_(pos),tick_(w.tick()),p_(w.material(pos)),a_(fourierQ){
   auto s=w.state(pos);
   if(p_.heatQ||p_.waterQ||s.water||p_.dryCp%N||a_<0||a_>Q/2)throw std::invalid_argument("requires sealed dry homogeneous divisible heat capacity and stable Fourier number");
   I rest=s.E%I(N);e_.fill(s.E/I(N));for(unsigned j=0;j<unsigned(rest<0?-rest:rest);++j)e_[j]+=(rest>0?1:-1);check(e_);
 }
 Key position()const{return pos_;}void checkBinding(const World&w)const{validateOwner(w);}
 const std::array<I,N>& layers()const{return e_;}
 I temperatureMK(unsigned j)const{if(j>=N)throw std::out_of_range("sublayer");return e_[j]*1000/cp();}
 I energy()const{return sum(e_);}U tick()const{return tick_;}
 // Initialize an exceptional fine profile without manufacturing macro heat.
 void redistribute(const std::array<I,N>& v){check(v);if(sum(v)!=energy())throw std::invalid_argument("regrid changes inventory");e_=v;}
 // Reference two-way macro commit. The copy is deliberate: failure at either
 // scale (including external conflicting changes) cannot advance the other.
 // Caller serializes World mutation, persists BOTH checkpoints at this barrier.
 StepReport advance(World&w,Pool&pool,unsigned steps,unsigned face,I heat=0,U id=0,Limits lim={}){
   validateOwner(w);
   if(!steps||steps>4096||face>1||(heat!=0)!=(id!=0)||w.tick()==std::numeric_limits<U>::max())throw std::invalid_argument("column dispatch");
   auto out=e_;auto j=face?N-1:0;out[j]=checkedAdd(out[j],heat);check(out);
   for(unsigned k=0;k<steps;++k){
     std::array<I,N-1> F{};for(unsigned i=0;i+1<N;++i)F[i]=(out[i]-out[i+1])*a_/Q;
     for(unsigned i=0;i+1<N;++i){out[i]-=F[i];out[i+1]+=F[i];}
   }
   check(out);I total=checkedAdd(energy(),heat);if(sum(out)!=total)throw std::logic_error("column heat balance");
   auto next=w;if(heat&&next.submit({tick_+1,id,pos_,Kind::Energy,heat,0})!=Admission::Queued)throw std::invalid_argument("column external energy conflict");
   auto rep=next.step(pool,lim);
   if(next.state(pos_)!=State{0,total})throw std::logic_error("external mutation of column-owned cell");
   static_assert(std::is_nothrow_move_assignable<World>::value,"coupled commit must not throw");
   w=std::move(next);e_=out;tick_=rep.tick;return rep;
 }
 // Tiny sidecar snapshot (little-endian words + non-security checksum).
 // Valid only beside a world checkpoint with a matching addressed aggregate.
 std::vector<unsigned char> checkpoint()const{
   std::vector<unsigned char>b;b.reserve((N+11)*8);
   auto put=[&](U v){for(unsigned j=0;j<8;++j)b.push_back(static_cast<unsigned char>(v>>(j*8)));};
   put(0x314c4f4355475253ull);put(N);put(tick_);put(U(I(pos_.x)));put(U(I(pos_.y)));put(U(I(pos_.z)));put(U(p_.capacity));put(U(p_.dryCp));put(U(a_));put(U(energy()));for(I e:e_)put(U(e));put(fingerprint(b,b.size()));return b;
 }
 static DryColumn restore(const World&w,Key expected,const std::vector<unsigned char>&b){
   if(b.size()!=(N+11)*8)throw std::invalid_argument("column checkpoint length");
   std::size_t at=0;auto get=[&](){U v=0;for(unsigned k=0;k<8;++k)v|=U(b[at++])<<(k*8);return v;};
   auto si=[&](){U v=get();return v<=U(std::numeric_limits<I>::max())?I(v):I(-1-I(~v));};
   if(get()!=0x314c4f4355475253ull||get()!=N||get()!=w.tick()||si()!=expected.x||si()!=expected.y||si()!=expected.z)throw std::invalid_argument("column owner/version");
   auto p=w.material(expected);if(si()!=p.capacity||si()!=p.dryCp)throw std::invalid_argument("column material");
   I a=si(),E=si();DryColumn c(w,expected,a);if(c.energy()!=E)throw std::invalid_argument("column aggregate");
   std::array<I,N> v;for(auto& x:v)x=si();if(get()!=fingerprint(b,b.size()-8))throw std::invalid_argument("column checksum");c.redistribute(v);return c;
 }
};
}

#include "rugid/submacro_laminate.hpp"
#include <cassert>
#include <cmath>
#include <iomanip>
#include <iostream>
using namespace rugid_submacro;
const Key k{-1,7,0};
static World setup(){World w;assert(w.addTile({-1,0,0},{200000,16000000,0,0}));return w;}
// Independent exact PDE solution for insulating boundaries with cos(pi*x/L).
// Keep the domain-scale elapsed Fo=D*t/L²=1/8 as dx is halved and dt quartered.
template<unsigned N>double experiment(){
 World w=setup();Pool pool(2);DryColumn<N> c(w,k,Q/8);auto init=c.layers();const double pi=std::acos(-1.),amp=10000.;I cp=16000000/N;
 for(unsigned i=0;i<N/2;i++){I e=std::llround(amp*cp/1000.*std::cos(pi*(i+.5)/N));init[i]+=e;init[N-1-i]-=e;}
 c.redistribute(init);const I e0=c.energy();c.advance(w,pool,N*N,0);double s=0;
 for(unsigned i=0;i<N;++i){double numeric=c.layers()[i]*1000./cp;double target=Ambient+amp*std::cos(pi*(i+.5)/N)*std::exp(-pi*pi/8.);double d=(numeric-target)/amp;s+=d*d;}
 assert(c.energy()==e0&&w.state(k).E==e0&&w.externalEnergy()==0);
 return std::sqrt(s/N);
}
int main(){
 double a=experiment<8>(),b=experiment<16>(),c=experiment<32>();std::cout<<std::setprecision(10)<<"analytic relative_RMS_N8="<<a<<" N16="<<b<<" N32="<<c<<" order8to16="<<std::log2(a/b)<<" order16to32="<<std::log2(b/c)<<"\n";
 assert(a/b>3.5&&a/b<4.5&&b/c>3.5&&b/c<4.5&&c<.0002);
 World w=setup();Pool p(4);DryColumn<16> q(w,k,Q/8);auto init=w.state(k);q.advance(w,p,1,0,8000000,1);assert(w.state(k).E==init.E+8000000&&q.energy()==w.state(k).E);
 assert(q.temperatureMK(0)>q.temperatureMK(1)&&q.temperatureMK(1)>q.temperatureMK(2)&&q.temperatureMK(15)==Ambient);
 auto wc=w.checkpoint(),qc=q.checkpoint();auto r=World::restore(wc);auto t=DryColumn<16>::restore(r,k,qc);assert(t.checkpoint()==qc);
 auto prior0=q.temperatureMK(0);for(unsigned j=0;j<40;++j){I heat=j==20?-1000000:0;U id=heat?44:0;q.advance(w,p,4,1,heat,id);t.advance(r,p,4,1,heat,id);assert(w.checkpoint()==r.checkpoint()&&q.checkpoint()==t.checkpoint());}
 assert(q.temperatureMK(0)<prior0&&q.temperatureMK(15)!=Ambient&&q.energy()==init.E+7000000&&w.externalEnergy()==7000000);
 qc=q.checkpoint();wc=w.checkpoint();bool bad=false;try{q.advance(w,p,1,1,10000000000LL,99);}catch(std::domain_error&){bad=true;}assert(bad&&wc==w.checkpoint()&&qc==q.checkpoint());
 // A second writer to this same cell is detected before the staged world is committed.
 assert(w.submit({w.tick()+1,55,k,Kind::Energy,1000,0})==Admission::Queued);wc=w.checkpoint();bad=false;try{q.advance(w,p,4,1);}catch(std::logic_error&){bad=true;}assert(bad&&wc==w.checkpoint()&&qc==q.checkpoint());w.cancel(55);
 auto corrupt=qc;corrupt[81]^=42;bad=false;try{DryColumn<16>::restore(w,k,corrupt);}catch(std::exception&){bad=true;}assert(bad);
 w.step(p);bad=false;try{DryColumn<16>::restore(w,k,qc);}catch(std::exception&){bad=true;}assert(bad);
 std::cout<<"PASS sealed_dry_column=16 near_face_after_first_mK="<<prior0<<" opposite_face_after_first_mK="<<Ambient<<" final_near_mK="<<q.temperatureMK(0)<<" final_far_mK="<<q.temperatureMK(15)<<" net_external_uJ=7000000 heat_residual_uJ=0 dual_checkpoint_exact_ticks=40 atomic_rollback=1 independent_writer_rejected=1\n";
}

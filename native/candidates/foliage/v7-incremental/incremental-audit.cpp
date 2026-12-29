#include "park.hpp"
#include <iostream>
#include <cassert>
#include <random>
#include "optical-field.hpp"
#include "incremental-field.hpp"
struct OpticalSpec {V p;float area,ext;bool active;};
int main(){
 OpticalField a,b;IncrementalField inc;V sun={-45,85,110},lo={-20,0,-20},hi={20,22,20};
 b.init(sun,lo,hi);constexpr unsigned N=20000,W=2000;inc.reset(b,N,W);
 std::mt19937 rng(88567);std::uniform_real_distribution<float> u(-1,1);
 std::vector<OpticalSpec> specs(N+W);
 for(unsigned i=0;i<specs.size();i++) specs[i]={{u(rng)*18,2+std::abs(u(rng))*19,u(rng)*18},.005f+.15f*std::abs(u(rng)),i<W?5.f:.83f,true};
 // Concentrated saturation cluster, moving transparent and opaque contributions.
 for(unsigned i=0;i<700;i++)specs[i]={{0,8,0},1.5f,5.f,true};
 uint64_t checks=0,rawSaturation=0,freed=0,changed=0;
 for(unsigned step=0;step<26;step++){
  if(step){for(auto&i:specs){i.p.x+=u(rng)*.15f;i.p.z+=u(rng)*.15f;}}
  if(step==24)for(auto&i:specs)i.active=false; // full arena release
  if(step==25)for(unsigned i=0;i<700;i++)specs[i].active=true; // reallocate, saturation restore
  a.init(sun,lo,hi);inc.begin(b);
  for(unsigned i=0;i<specs.size();i++){const auto&s=specs[i];auto& old=i<W?inc.wood[i]:inc.leaf[i-W];IncrementalField::Q q;if(s.active){a.splat(s.p,s.area,s.ext,i>=W);q=inc.quant(b,s.p,s.area,s.ext,i>=W);}inc.update(b,old,q);}
  a.finish();inc.finish(b);assert(a.hash()==b.hash()&&a.nLeaf==b.nLeaf&&a.nWood==b.nWood&&a.depositQ==b.depositQ&&a.storedQ==b.storedQ&&a.saturations==b.saturations&&a.overflows==b.overflows&&a.occupied==b.occupied&&a.projectedArea==b.projectedArea&&a.opticalArea==b.opticalArea);
  for(size_t t=0;t<a.cells.size();t++){assert(bool(a.cells[t])==bool(b.cells[t]));if(a.cells[t]){size_t count=256*a.D;assert(std::equal(a.cells[t].get(),a.cells[t].get()+count,b.cells[t].get()));checks+=count;}}
  rawSaturation+=inc.depositSaturation;freed+=inc.freed;changed+=inc.changed;
 }
 assert(rawSaturation>0&&freed>0&&changed>0);std::cout<<"steps=26 exact_prefix_cell_checks="<<checks<<" exact_saturation_events="<<rawSaturation<<" freed_tiles="<<freed<<" changed_splats="<<changed<<" hash="<<b.hash()<<"\n";
}

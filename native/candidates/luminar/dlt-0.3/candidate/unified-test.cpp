#include "luminar-unified.hpp"
#include "luminar-direction.hpp"
#include <cassert>
#include <random>
#include <iostream>
using namespace luminar_unified;
static uint64_t checks=0;
void test(bool b){++checks;assert(b);}
double diff(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
RGB sum(const Field&f,unsigned panel,unsigned grid,unsigned branch,uint64_t g){RGB q{};for(unsigned x=0;x<=grid;x++)for(unsigned y=0;y<=grid;y++)q=q+f.flux(panel,x,y,branch,g);return q;}
void conserved(const Field&f,uint64_t g,bool combined){for(auto& r:f.responses(g)){auto& l=r.ledger;test(diff(l.escaped+l.absorbed+l.diffuse+l.truncated,{1,1,1})<1e-9);if(combined)test(l.diffuse.peak()==0);}}
int main(){
 // Exact two-plane diffuse interception. All finite sample rays must land on actual recipient, not a graph shortcut.
 Material lambert{{.6,.3,.8},{},{},1,1.5},black{{},{},{},.5,1.5};
 std::vector<Panel> panels={{{-10,-10,0},{20,0,0},{0,20,0},lambert,0,12},{{-1000,-1000,2},{2000,0,0},{0,2000,0},black,0,12}};
 std::vector<Beam> beams={{{-.5,-.5,1},{1,0,0},{0,1,0},{0,0,-1},{1,1,1},12}};
 Config cfg;cfg.depth=2;cfg.diffuseSamples=4;Field f;test(f.bake(panels,beams,cfg,1));conserved(f,1,true);test(diff(sum(f,1,12,4,1),{.6,.3,.8})<1e-12);test(diff(sum(f,1,12,0,1),{})==0);test(diff(f.responses(1)[0].ledger.absorbed,{1,1,1})<1e-12);test(f.responses(1)[0].ledger.escaped.peak()==0);
 // Disable diffuse: original library is separately compiled and output must agree channel-for-channel, including a glass plate and medium handling.
 luminar_direction::Field old;luminar_direction::Config oldCfg;oldCfg.depth=2;
 std::vector<luminar_direction::Panel> op;std::vector<luminar_direction::Beam> ob;
 auto legacy=[&](){op.clear();ob.clear();for(auto& p:panels)op.push_back({p.p,p.u,p.v,p.m,p.medium,p.grid});for(auto& b:beams)ob.push_back({b.p,b.u,b.v,b.d,b.flux,b.samples});};
 legacy();test(old.bake(op,ob,oldCfg,1));Config disabled=cfg;disabled.diffuseSamples=0;Field off;test(off.bake(panels,beams,disabled,1));
 for(unsigned p=0;p<panels.size();p++)for(unsigned x=0;x<=panels[p].grid;x++)for(unsigned y=0;y<=panels[p].grid;y++)for(unsigned b=0;b<8;b++){RGB q=off.flux(p,x,y,b,1);test(diff(q,b<4?old.flux(p,x,y,b,1):RGB{})==0);}
 test(off.responses(1)[0].ledger.diffuse.r==old.responses(1)[0].ledger.diffuse.r);
 // Closed perfectly diffuse box: no energy lost/escaped, every path terminates solely by finite-depth limit.
 Material white{{1,1,1},{},{},1,1.5};
 panels={{{-3,-3,-3},{6,0,0},{0,6,0},white,0,8},{{-3,-3,3},{6,0,0},{0,6,0},white,0,8},{{-3,-3,-3},{0,0,6},{0,6,0},white,0,8},{{3,-3,-3},{0,0,6},{0,6,0},white,0,8},{{-3,-3,-3},{6,0,0},{0,0,6},white,0,8},{{-3,3,-3},{6,0,0},{0,0,6},white,0,8}};
 beams={{{-.25,-.25,0},{.5,0,0},{0,.5,0},{0,0,1},{1,1,1},8}};
 Config box=cfg;box.depth=3;Field closed;test(closed.bake(panels,beams,box,1));conserved(closed,1,true);auto& l=closed.responses(1)[0].ledger;test(l.escaped.peak()==0);test(l.absorbed.peak()==0);test(diff(l.truncated,{1,1,1})<1e-12);for(unsigned i=0;i<=box.depth;i++)test(diff(l.incidents[i],{1,1,1})<1e-12);test(l.rays==64*(1+4+16+64));
 // Actual medium slab: disabled mode exact to original directional engine, combined mode preserves same pure branch coefficients.
 Material glass{{.02,.01,.02},{.04,.04,.04},{.7,.8,.72},0,1.52};
 panels={{{-2,-2,0},{4,0,0},{0,4,0},glass,1,8},{{-2,-2,.2},{4,0,0},{0,4,0},glass,1,8},{{-2,-2,0},{0,0,.2},{0,4,0},glass,1,8},{{2,-2,0},{0,0,.2},{0,4,0},glass,1,8},{{-2,-2,0},{4,0,0},{0,0,.2},glass,1,8},{{-2,2,0},{4,0,0},{0,0,.2},glass,1,8},{{-5,-5,2},{10,0,0},{0,10,0},lambert,0,8}};
 beams={{{-.25,-.25,-1},{.5,0,0},{0,.5,0},{0,0,1},{2,3,4},12}};
 legacy();luminar_direction::Field oldGlass;test(oldGlass.bake(op,ob,oldCfg,2));Field offGlass,onGlass;test(offGlass.bake(panels,beams,disabled,2));test(onGlass.bake(panels,beams,cfg,2));conserved(offGlass,2,false);conserved(onGlass,2,true);
 for(unsigned p=0;p<panels.size();p++)for(unsigned x=0;x<=panels[p].grid;x++)for(unsigned y=0;y<=panels[p].grid;y++)for(unsigned b=0;b<4;b++){
  test(diff(offGlass.flux(p,x,y,b,2),oldGlass.flux(p,x,y,b,2))==0);
  test(diff(offGlass.flux(p,x,y,b,2),onGlass.flux(p,x,y,b,2))==0);
 }
 // Random actual moved opaque panel, full-ray escaped cone dependencies, source-local conservative reuse.
 panels={{{-4,0,0},{8,0,0},{0,4,0},lambert,0,8},{{-10,0,-1},{0,0,2},{0,4,0},black,0,8}};
 beams={{{-3,0,-5},{1,0,0},{0,1,0},{0,0,1},{1,2,3},12},{{2,2,-5},{1,0,0},{0,1,0},{0,0,1},{3,2,1},12},{{7,0,-5},{1,0,0},{0,1,0},{0,0,1},{1,1,1},12}};
 Field moving;test(moving.bake(panels,beams,cfg,1));std::mt19937 rng(172);std::uniform_real_distribution<double> D(-10,10);unsigned subset=0;
 for(unsigned i=2;i<=51;i++){Dir p{D(rng),D(rng)*.15,-4+D(rng)*.6};panels[1].p=p;test(moving.movePanel(1,p,i));Field fresh;test(fresh.bake(panels,beams,cfg,i));conserved(moving,i,true);test(!moving.isReady(i-1));for(unsigned j=0;j<moving.output(i).size();j++)test(diff(moving.output(i)[j],fresh.output(i)[j])==0);if(moving.lastMoveSources<3)++subset;}
 test(subset>0);
 Field bad;auto cap=cfg;cap.maxRays=1;test(!bad.bake(panels,beams,cap,1)&&!bad.isReady(1));cap=cfg;cap.maxRecords=1;test(!bad.bake(panels,beams,cap,1)&&!bad.isReady(1));cap=cfg;cap.diffuseSamples=17;test(!bad.bake(panels,beams,cap,1));
 test(!moving.movePanel(1,{NAN,0,0},52)&&moving.isReady(51));test(!moving.editOpaqueMaterial(1,{{1,1,1},{1,1,1},{},0,1.5},52));
 // An opaque surface going from absorption to diffuse propagation can exceed the allocated ray budget.
 std::vector<Panel> failp={{{-1,-1,0},{2,0,0},{0,2,0},black,0,8}};
 std::vector<Beam> fails={{{-.25,-.25,-1},{.5,0,0},{0,.5,0},{0,0,1},{1,1,1},12}};
 Config bounded=cfg;bounded.maxRays=144;Field tx;test(tx.bake(failp,fails,bounded,1));test(!tx.editOpaqueMaterial(0,white,2));test(!tx.isReady(1)&&!tx.isReady(2));test(!tx.cue(0,{1,1,1},2));try{tx.output(2);test(false);}catch(const std::logic_error&){test(true);}
 failp[0].m=white;test(tx.bake(failp,fails,cfg,2));conserved(tx,2,true);
 std::cout<<"two_plane_exact 0.6/0.3/0.8 closed_depth_energy 1 all pure RT exact prior 0.2, 50 mixed geometry moves subset "<<subset<<" assertions "<<checks<<"\n";
}

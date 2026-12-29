#include "luminar-direction.hpp"
#include <cassert>
#include <iostream>
#include <random>
using namespace luminar_direction;
static uint64_t checks=0;
void test(bool x){++checks;assert(x);}
double difference(RGB a,RGB b){return std::max({std::abs(a.r-b.r),std::abs(a.g-b.g),std::abs(a.b-b.b)});}
int main(){
 std::mt19937 rng(345);std::uniform_real_distribution<double> U(-10.,10.),W(0,1),D(0,100);
 // Every constructed box includes a point on at least one actual escaped ray.
 // The cone test must never reject, even where interval directions straddle zero.
 for(int k=0;k<10000;k++){EscapeCone c;Dir o{},d{};for(int j=0;j<8;j++){Dir a{U(rng),U(rng),U(rng)},b{U(rng),U(rng),U(rng)},n;test(unit(b,n));c.include(a,n);if(j==3){o=a;d=n;}}
  Dir hit=o+d*D(rng);Bounds box;box.include(hit-Dir{W(rng),W(rng),W(rng)});box.include(hit+Dir{W(rng),W(rng),W(rng)});test(c.overlaps(box));
 }
 Material mirror{{0,0,0},{.9,.9,.9},{},0,1.5}, stop{{.5,.5,.5},{},{},.8,1.5};
 std::vector<Panel> p={{{-4,0,0},{8,0,0},{0,4,0},stop,0,12},{{-4,0,-2},{0,0,2},{0,4,0},mirror,0,8},{{-10,0,-1},{0,0,2},{0,4,0},stop,0,8}};
 std::vector<Beam> s={{{-3,0,-5},{1,0,0},{0,1,0},{0,0,1},{1,2,3},24},{{2,2,-5},{1,0,0},{0,1,0},{0,0,1},{3,2,1},24},{{7,0,-5},{1,0,0},{0,1,0},{0,0,1},{1,1,1},24}};
 Field f;Config cfg;test(f.bake(p,s,cfg,1));
 unsigned skipped=0;
 for(unsigned i=2;i<=102;i++){
  // Change blocker orientation not allowed by translation API, but its actual position
  // sweeps both the finite source paths and the formerly empty escaping directions.
  Dir pos{U(rng),U(rng)*.15,-4+U(rng)*.6};p[2].p=pos;
  test(f.movePanel(2,pos,i));Field g;test(g.bake(p,s,cfg,i));
  test(!f.isReady(i-1));test(f.output(i).size()==g.output(i).size());
  for(unsigned q=0;q<f.output(i).size();q++)test(difference(f.output(i)[q],g.output(i)[q])==0);
  if(f.lastMoveSources<3)++skipped;
 }
 test(skipped>50);std::cout<<"101 moved geometry generations, subset reuse="<<skipped<<"\n";
 Field g;Config cap=cfg;cap.maxRecords=1;test(!g.bake(p,s,cap,1));test(!g.isReady(1));test(!g.cue(0,{1,1,1},1));
 Config budget=cfg;budget.maxRays=1;test(!g.bake(p,s,budget,1));test(!g.isReady(1));
 test(!f.movePanel(2,{NAN,0,0},103));test(f.isReady(102));test(!f.editOpaqueMaterial(2,{{1,1,1},{1,1,1},{},0,1.5},103));
 // Total internal reflection and conservation at a real plane hit, using the same collision primitive.
 Material glass{{0,0,0},{.04,.04,.04},{.94,.94,.94},0,1.52};Collision c;
 test(collide(glass,{1,.5,.2},{.9,0,.4358898943540673},{0,0,1},true,c));test(c.totalInternal);test(c.transmitted.peak()==0);test(difference(c.specular+c.absorbed,{1,.5,.2})<1e-12);
 // Stale generation and collapsed/invalid panel fail closed.
 test(f.invalidate(103));test(!f.isReady(102));p[0].u={0,0,0};test(!f.bake(p,s,cfg,103));test(!f.isReady(103));
 std::cout<<"assertions="<<checks<<"\n";
}

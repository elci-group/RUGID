#include "rugid-fabric.hpp"
#include <cassert>
#include <iostream>
#include <iomanip>
#include <cstring>
#include <fstream>
using namespace rugid_fabric;
static void near(double x,double y,double e){if(std::abs(x-y)>e){std::cerr<<x<<" != "<<y<<" tolerance "<<e<<"\n";std::abort();}}
static World setup(Weave w,bool feedback=true,bool layer=false){
 World a;a.feedback=feedback;a.addPanel(21,21,1.2,1.2,{-.6,.0,-.6},preset(w),true);if(layer)a.addPanel(21,21,1.2,1.2,{-.6,-.01,-.6},preset(Weave::Plain),true);
 a.ball={{0,.38,0},{0,-.4,0},.20,.15,true};return a;
}
static double triangleDistance(Vec p,Vec a,Vec b,Vec c){
 Vec ab=b-a,ac=c-a,n=cross(ab,ac);double n2=n.dot(n),best=std::min({(p-a).norm(),(p-b).norm(),(p-c).norm()});
 for(auto e:{std::array<Vec,2>{a,b},std::array<Vec,2>{b,c},std::array<Vec,2>{c,a}}){Vec x=e[1]-e[0];double d=x.dot(x);if(d>1e-20){double t=std::clamp((p-e[0]).dot(x)/d,0.,1.);best=std::min(best,(p-(e[0]+x*t)).norm());}}
 if(n2>1e-20){Vec q=p-n*((p-a).dot(n)/n2);double u=cross(b-a,q-a).dot(n),v=cross(c-b,q-b).dot(n),w=cross(a-c,q-c).dot(n);if(u>=0&&v>=0&&w>=0)best=std::min(best,(p-q).norm());}return best;
}
int main(){
 std::cout<<std::setprecision(12);
 auto g=setup(Weave::Twill,true,true);
 auto pairs=g.layerPairs();auto q=std::vector<Vec>{};for(auto&v:g.verts)q.push_back(v.p+Vec{.001*(v.u-.6),.002*std::sin(v.u*7)*std::cos(v.vv*9),.0006*v.vv});q.push_back({.02,.147,.02});auto pred=q;
 auto E=g.eval(q,pred,.008,pairs);double worst=0;unsigned tests=0;
 for(unsigned i=10;i<q.size();i+=17){if(i<g.verts.size()&&g.verts[i].invMass==0)continue;for(int j=0;j<3;++j){
  auto a=q,b=q;double eps=1e-7;double*ap=j==0?&a[i].x:j==1?&a[i].y:&a[i].z;double*bp=j==0?&b[i].x:j==1?&b[i].y:&b[i].z;*ap+=eps;*bp-=eps;
  auto deriv=(g.eval(a,pred,.008,pairs).E-g.eval(b,pred,.008,pairs).E)/(2*eps);double analytic=j==0?E.g[i].x:j==1?E.g[i].y:E.g[i].z;
  double err=std::abs(deriv-analytic);worst=std::max(worst,err);assert(err<.0003);++tests;}}
 std::cout<<"gradient_checks="<<tests<<" max_abs="<<worst<<" contact_reaction_residual_N="<<(E.reaction+E.bodyReaction).norm()<<"\n";near((E.reaction+E.bodyReaction).norm(),0,1e-12);
 auto A=setup(Weave::Twill),B=A;B.feedback=false;
 auto R=A;double maxPen=0,contact=0,minBall=10,minOne=10,maxGrad=0,maxFacePen=0;int checks=0;std::ofstream tr("proof/ball.csv");tr<<"tick,coupled_ball_y,one_way_ball_y,cloth_centre_y,penetration_m,force_y\n";
 for(int t=0;t<180;++t){auto sa=A.step(1./240.,{0,-9.81,0},{},{},48);auto sb=B.step(1./240.,{0,-9.81,0},{},{},48);R.step(1./240.,{0,-9.81,0},{},{},48);assert(sa.endE<=sa.startE+1e-12);assert(sb.endE<=sb.startE+1e-12);near((sa.clothContact+sa.bodyContact).norm(),0,1e-9);assert(A.ball.p.x==R.ball.p.x&&A.ball.p.y==R.ball.p.y&&A.ball.p.z==R.ball.p.z);for(unsigned i=0;i<A.verts.size();i++){assert(A.verts[i].p.x==R.verts[i].p.x&&A.verts[i].p.y==R.verts[i].p.y&&A.verts[i].p.z==R.verts[i].p.z);if(A.verts[i].pin==1)near((A.verts[i].p-A.verts[i].anchor).norm(),0,0);++checks;}
  for(auto&f:A.faces)maxFacePen=std::max(maxFacePen,A.ball.radius-triangleDistance(A.ball.p,A.verts[f.a].p,A.verts[f.b].p,A.verts[f.c].p));
  minBall=std::min(minBall,A.ball.p.y);minOne=std::min(minOne,B.ball.p.y);maxPen=std::max(maxPen,sa.penetration);contact=std::max(contact,sa.bodyContact.norm());maxGrad=std::max(maxGrad,sa.gradientNorm);tr<<t<<','<<A.ball.p.y<<','<<B.ball.p.y<<','<<A.verts[220].p.y<<','<<sa.penetration<<','<<sa.bodyContact.y<<'\n';
 }
 assert(contact>0);assert(minBall>minOne+.1);assert(maxPen<.025);
 std::cout<<"coupled_min_y="<<minBall<<" one_way_min_y="<<minOne<<" peak_contact_N="<<contact<<" max_vertex_penetration_m="<<maxPen<<" max_final_gradient_norm_N="<<maxGrad<<" sampled_face_penetration_m="<<maxFacePen<<" exact_replay_vertex_steps="<<checks<<"\n";
 // Material-direction experiment: same load on 5x5 suspended flat strip,
 // prescribe one side displacement to measure elastic spring force.
 auto strain=[](Weave w,bool warp){World s;s.addPanel(9,9,.4,.4,{0,0,0},preset(w),false);s.ball.p={10,10,10};s.ball.dynamic=false;std::vector<Vec>p;for(auto&v:s.verts){Vec x=v.p;if(warp)x.x*=1.08;else x.z*=1.08;p.push_back(x);}p.push_back(s.ball.p);auto a=s.eval(p,p,.008,{});return a.E;};
 for(auto w:{Weave::Plain,Weave::Twill,Weave::Knit,Weave::Canvas}){double U=strain(w,true),V=strain(w,false);assert(U>V);std::cout<<"material="<<int(w)<<" warp_energy_8pct_J="<<U<<" weft_energy_8pct_J="<<V<<"\n";}
 assert(strain(Weave::Canvas,true)>strain(Weave::Knit,true)*5);
 // Bad neural proposal must be rejected to exact fallback; safe proposal
 // may be accepted only through native energy descent test.
 auto p=setup(Weave::Plain),c=p;Proposal bad=[](auto&g,auto&,auto&,auto&,auto&d){d=g;return true;};auto a=p.step(.004),b=c.step(.004,{0,-9.81,0},{},{},16,bad);assert(b.backendRejected>0);assert(a.endE==b.endE);for(unsigned i=0;i<p.verts.size();++i)assert(p.verts[i].p.y==c.verts[i].p.y);
 Proposal small=[](auto&g,auto&,auto&,auto&,auto&d){d=g;for(auto&v:d)v=v*(-1e-6);return true;};auto z=c.step(.004,{0,-9.81,0},{},{},16,small);assert(z.backendAccepted>0&&z.endE<=z.startE);std::cout<<"rejected_bad_proposals="<<b.backendRejected<<" accepted_descent_proposals="<<z.backendAccepted<<"\n";
 bool reject=false;try{c.step(std::numeric_limits<double>::quiet_NaN());}catch(std::invalid_argument&){reject=true;}assert(reject);
 auto weighted=setup(Weave::Twill);weighted.ball.p={8,8,8};weighted.ball.dynamic=false;weighted.verts[220].pin=.75;weighted.verts[220].anchor.y=.10;auto unweighted=weighted;unweighted.verts[220].pin=0;
 for(unsigned i=0;i<30;++i){weighted.step(.004,{}, {}, {},32);unweighted.step(.004,{}, {}, {},32);}assert(weighted.verts[220].p.y>unweighted.verts[220].p.y+.02);
 std::cout<<"soft_weight_anchor_y="<<weighted.verts[220].p.y<<" unweighted_y="<<unweighted.verts[220].p.y<<"\n";
 auto l=setup(Weave::Twill,true,true);double lm=0;for(int t=0;t<120;++t){auto st=l.step(1./240, {0,-9.81,0},{},{},32);assert(st.endE<=st.startE+1e-12);lm=std::max(lm,st.penetration);}std::cout<<"two_layer_paired_vertices="<<l.verts.size()<<" spatial_pairs="<<l.layerPairs().size()<<" max_ball_vertex_penetration="<<lm<<"\n";
}

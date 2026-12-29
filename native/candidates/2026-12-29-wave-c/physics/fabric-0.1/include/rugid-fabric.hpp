#pragma once
// RUGID Fabric: independent CPU implicit-incremental cloth solver, SI units.
// Material-space shell surrogate; no upstream NeDO weights, GPU or plugin code.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <vector>
namespace rugid_fabric {
struct Vec { double x=0,y=0,z=0;
 Vec operator+(Vec b)const{return{x+b.x,y+b.y,z+b.z};}
 Vec operator-(Vec b)const{return{x-b.x,y-b.y,z-b.z};}
 Vec operator*(double a)const{return{x*a,y*a,z*a};}
 Vec operator/(double a)const{return *this*(1/a);}
 Vec& operator+=(Vec b){return *this=*this+b;}
 Vec& operator-=(Vec b){return *this=*this-b;}
 double dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
 double norm()const{return std::sqrt(dot(*this));}
 bool finite()const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}
};
inline Vec cross(Vec a,Vec b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
enum class Weave:uint8_t { Plain,Twill,Knit,Canvas };
struct Material {
 Weave weave; double areal,warp,weft,shear,bend,thickness,pitchU,pitchV,drag;
 bool valid()const{ if(unsigned(weave)>unsigned(Weave::Canvas))return false;for(double v:{areal,warp,weft,shear,bend,thickness,pitchU,pitchV,drag})if(!std::isfinite(v)||v<=0)return false;return areal<=5&&thickness<=.04&&pitchU<=.05&&pitchV<=.05; }
};
// Illustrative engineering presets, not laboratory calibrated material constants.
inline Material preset(Weave w){switch(w){
 case Weave::Plain:return{w,.16,180,145,35,2.0,.00065,.0018,.0018,.045};
 case Weave::Twill:return{w,.32,360,240,65,5.5,.0010,.0025,.0018,.05};
 case Weave::Knit:return{w,.19,44,20,12,.65,.0016,.0030,.0040,.08};
 case Weave::Canvas:return{w,.48,520,430,100,10,.0018,.0024,.0024,.035};
 }throw std::invalid_argument("weave");}
struct Vertex {Vec p,v,rest,anchor;double invMass=0,pin=0,u=0,vv=0;unsigned panel=0;};
struct Edge {unsigned a,b;double L,k;uint8_t kind;};
struct Face {unsigned a,b,c,panel;};
struct Panel {Material material;unsigned first,nx,ny;};
struct Ball {Vec p,v;double mass=.5,radius=.18;bool dynamic=true;};
struct Stats { unsigned iterations=0,rejections=0,backendAccepted=0,backendRejected=0,contacts=0;double startE=0,endE=0,gradientNorm=0,penetration=0;Vec clothContact{},bodyContact{};};
using Proposal=std::function<bool(const std::vector<Vec>&gradient,const std::vector<Vec>&previousGradient,const std::vector<Vec>&previousUpdate,const std::vector<Edge>&graph,std::vector<Vec>&direction)>;
struct World {
 std::vector<Vertex> verts;std::vector<Edge> edges;std::vector<Face> faces;std::vector<Panel> panels;
 Ball ball;bool feedback=true;double contactK=8500,margin=.004,layerK=1600;
 static constexpr unsigned maxNodes=8192;
 unsigned addPanel(unsigned nx,unsigned ny,double w,double h,Vec origin,Material mat,bool pins){
  if(nx<3||ny<3||nx>128||ny>128||verts.size()+size_t(nx)*ny>maxNodes||!mat.valid()||!origin.finite()||!std::isfinite(w)||!std::isfinite(h)||w<=0||h<=0||w>10||h>10)throw std::invalid_argument("panel");
  unsigned s=verts.size(),p=panels.size();panels.push_back({mat,s,nx,ny});double dx=w/(nx-1),dz=h/(ny-1);
  auto id=[&](unsigned i,unsigned j){return s+j*nx+i;};
  for(unsigned j=0;j<ny;++j)for(unsigned i=0;i<nx;++i){
   Vec q=origin+Vec{double(i)*dx,0,double(j)*dz};double area=dx*dz*((i==0||i+1==nx)?.5:1)*((j==0||j+1==ny)?.5:1);
   double pin=pins&&(i==0||i+1==nx)?1:0;
   verts.push_back({q,{},q,q,pin==1?0:1/(mat.areal*area),pin,i*dx,j*dz,p});
  }
  auto edge=[&](unsigned a,unsigned b,double k,unsigned cls){edges.push_back({a,b,(verts[a].rest-verts[b].rest).norm(),k,uint8_t(cls)});};
  for(unsigned j=0;j<ny;++j)for(unsigned i=0;i<nx;++i){
   auto a=id(i,j);
   if(i+1<nx)edge(a,id(i+1,j),mat.warp*dz/dx,0);
   if(j+1<ny)edge(a,id(i,j+1),mat.weft*dx/dz,1);
   if(i+1<nx&&j+1<ny){edge(a,id(i+1,j+1),mat.shear,2);edge(id(i+1,j),id(i,j+1),mat.shear,2);faces.push_back({a,id(i+1,j),id(i+1,j+1),p});faces.push_back({a,id(i+1,j+1),id(i,j+1),p});}
   if(i+2<nx)edge(a,id(i+2,j),mat.bend,3);
   if(j+2<ny)edge(a,id(i,j+2),mat.bend,3);
  }return p;
 }
 void validate(double dt)const{
  if(verts.empty()||verts.size()>maxNodes||panels.empty()||!std::isfinite(dt)||dt<1e-5||dt>.05||!ball.p.finite()||!ball.v.finite()||!std::isfinite(ball.mass)||ball.mass<=0||!std::isfinite(ball.radius)||ball.radius<=0||ball.radius>5||!std::isfinite(contactK)||contactK<=0||!std::isfinite(margin)||margin<0||!std::isfinite(layerK)||layerK<=0)throw std::invalid_argument("world");
  for(auto&p:panels)if(!p.material.valid()||p.nx<3||p.ny<3||size_t(p.first)+size_t(p.nx)*p.ny>verts.size())throw std::invalid_argument("panel state");
  for(auto&e:edges)if(e.a>=verts.size()||e.b>=verts.size()||e.a==e.b||!std::isfinite(e.L)||e.L<=0||!std::isfinite(e.k)||e.k<=0||e.kind>3)throw std::invalid_argument("edge state");
  for(auto&t:faces)if(t.a>=verts.size()||t.b>=verts.size()||t.c>=verts.size()||t.panel>=panels.size())throw std::invalid_argument("face state");
  for(auto&v:verts)if(v.panel>=panels.size()||!v.p.finite()||!v.v.finite()||!v.anchor.finite()||!std::isfinite(v.pin)||v.pin<0||v.pin>1||!std::isfinite(v.invMass)||v.invMass<0)throw std::invalid_argument("vertex");
 }
 // Sparse candidates: local index neighbours across co-registered panel charts.
 // Not a general-purpose swept vertex/face or edge/edge CCD system.
 std::vector<std::array<unsigned,2>> layerPairs()const{
  std::vector<std::array<unsigned,2>> r;
  for(unsigned a=0;a<panels.size();++a)for(unsigned b=a+1;b<panels.size();++b){
   auto A=panels[a],B=panels[b];if(A.nx!=B.nx||A.ny!=B.ny)continue;
   for(unsigned j=0;j<A.ny;++j)for(unsigned i=0;i<A.nx;++i)
    for(int dj=-1;dj<=1;++dj)for(int di=-1;di<=1;++di){int x=int(i)+di,y=int(j)+dj;if(x>=0&&y>=0&&x<int(B.nx)&&y<int(B.ny))r.push_back({A.first+j*A.nx+i,B.first+unsigned(y)*B.nx+unsigned(x)});}
  }return r;
 }
 struct Eval{double E=0;std::vector<Vec>g;std::vector<double>d;unsigned count=0;double pen=0;Vec reaction{},bodyReaction{};};
 Eval eval(const std::vector<Vec>&q,const std::vector<Vec>&pred,double h,const std::vector<std::array<unsigned,2>>&pairs)const{
  unsigned n=verts.size();Eval r;r.g.resize(n+1);r.d.assign(n+1,1e-10);
  auto term=[&](unsigned i,unsigned j,double target,double k,bool unilateral,bool react,bool body){
   Vec diff=q[i]-q[j];double d=diff.norm();if(d<1e-12)diff={0,1e-12,0},d=1e-12;
   double gap=d-target;if(unilateral&&gap>=0)return;
   Vec g=diff*(k*gap/d);r.E+=.5*k*gap*gap;
   r.g[i]+=g;r.d[i]+=k;
   if(!body||react){r.g[j]-=g;r.d[j]+=k;}
   if(body){++r.count;r.pen=std::max(r.pen,double(std::max(0.,ball.radius+panels[verts[i].panel].material.thickness*.5-d)));r.reaction-=g;if(react)r.bodyReaction+=g;}
  };
  for(unsigned i=0;i<n;++i){auto&v=verts[i];if(v.invMass>0&&v.pin<1){
    double k=1/(v.invMass*h*h);Vec d=q[i]-pred[i];r.E+=.5*k*d.dot(d);r.g[i]+=d*k;r.d[i]+=k;
    if(v.pin>0){double a=3000*v.pin/(1-v.pin);Vec x=q[i]-v.anchor;r.E+=.5*a*x.dot(x);r.g[i]+=x*a;r.d[i]+=a;}
  }}
  if(ball.dynamic&&feedback){double k=ball.mass/(h*h);Vec d=q[n]-pred[n];r.E+=.5*k*d.dot(d);r.g[n]+=d*k;r.d[n]+=k;}
  for(auto&e:edges)term(e.a,e.b,e.L,e.k,false,true,false);
  for(unsigned i=0;i<n;++i)term(i,n,ball.radius+panels[verts[i].panel].material.thickness*.5+margin,contactK,true,feedback&&ball.dynamic,true);
  for(auto p:pairs){double t=(panels[verts[p[0]].panel].material.thickness+panels[verts[p[1]].panel].material.thickness)*.5+margin;term(p[0],p[1],t,layerK,true,true,false);}
  for(unsigned i=0;i<n;++i)if(verts[i].pin==1||verts[i].invMass==0)r.g[i]={};
  if(!ball.dynamic||!feedback)r.g[n]={};
  return r;
 }
 Stats step(double h,Vec gravity={0,-9.81,0},Vec air={},Vec ballForce={},unsigned iters=16,const Proposal&propose={}){
  validate(h);if(!gravity.finite()||!air.finite()||!ballForce.finite()||iters<1||iters>256)throw std::invalid_argument("step");
  unsigned n=verts.size();std::vector<Vec>pred(n+1),q(n+1),old(n+1),lastG(n+1),lastU(n+1);
  for(unsigned i=0;i<n;++i){auto&v=verts[i];old[i]=v.p;
   if(v.pin==1||v.invMass==0){q[i]=pred[i]=v.anchor;continue;}
   double drag=panels[v.panel].material.drag;
   pred[i]=v.p+v.v*h+(gravity+(air-v.v)*drag)*h*h;q[i]=pred[i];}
  old[n]=ball.p;pred[n]=ball.dynamic?ball.p+ball.v*h+(gravity+ballForce/ball.mass)*h*h:ball.p;q[n]=pred[n];
  auto pairs=layerPairs();Stats out;auto e=eval(q,pred,h,pairs);out.startE=e.E;
  for(unsigned iter=0;iter<iters;++iter){
   double norm=0;for(auto g:e.g)norm+=g.dot(g);out.gradientNorm=std::sqrt(norm);if(out.gradientNorm<1e-6)break;
   std::vector<Vec>dir;bool external=false;if(propose){try{external=propose(e.g,lastG,lastU,edges,dir)&&dir.size()==n+1;}catch(...){external=false;}}
   auto descent=[&](){if(dir.size()!=n+1)return false;double d=0;for(unsigned i=0;i<=n;++i){if(i<n&&(verts[i].pin==1||verts[i].invMass==0))dir[i]={};if(i==n&&(!feedback||!ball.dynamic))dir[i]={};if(!dir[i].finite()||dir[i].norm()>1)return false;d+=e.g[i].dot(dir[i]);}return std::isfinite(d)&&d<0;};
   auto fallback=[&](){dir.resize(n+1);for(unsigned i=0;i<=n;++i)dir[i]=e.g[i]*(-1/e.d[i]);};
   if(!external||!descent()){if(propose)++out.backendRejected;external=false;fallback();}
   auto search=[&](){double dot=0;for(unsigned i=0;i<=n;++i)dot+=e.g[i].dot(dir[i]);double a=1;
    for(unsigned ls=0;ls<20;++ls){auto candidate=q;for(unsigned i=0;i<=n;++i)candidate[i]+=dir[i]*a;auto next=eval(candidate,pred,h,pairs);
     if(std::isfinite(next.E)&&next.E<=e.E+1e-4*a*dot){lastG=e.g;for(unsigned i=0;i<=n;++i)lastU[i]=dir[i]*a;q.swap(candidate);e=std::move(next);return true;}a*=.5;++out.rejections;}
    return false;};
   if(!search()){if(!external)break;++out.backendRejected;external=false;fallback();if(!search())break;}
   if(external)++out.backendAccepted;
   ++out.iterations;
  }
  out.endE=e.E;out.contacts=e.count;out.penetration=e.pen;out.clothContact=e.reaction;out.bodyContact=e.bodyReaction;
  if(!std::isfinite(e.E))throw std::runtime_error("nonfinite solve");
  for(unsigned i=0;i<n;++i){verts[i].p=q[i];verts[i].v=(q[i]-old[i])/h;}
  ball.p=q[n];ball.v=ball.dynamic?(q[n]-old[n])/h:Vec{};
  return out;
 }
};
}

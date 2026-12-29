#pragma once
// CPU inference port of pinned NeDO LearnedOptimizer (Apache-2.0 architecture).
// Original synthetic RUGID-only training, uncalibrated. No upstream checkpoint.
// Each proposal restarts scale at a controlled 1e-4 m; native accepted
// gradient/update history passed at subsequent solver iterations.
#include "rugid-fabric.hpp"
#include "generated-weights.hpp"
namespace rugid_fabric_nedo {
using namespace rugid_fabric;
using namespace rugid_fabric_nedo_weights;
template<size_t O,size_t I> std::array<double,O> linear(const std::array<double,I>&x,const float(&w)[O*I],const float(&b)[O]){
 std::array<double,O>r{};for(size_t j=0;j<O;++j){double s=b[j];for(size_t i=0;i<I;++i)s+=x[i]*w[j*I+i];r[j]=s;}return r;
}
template<size_t N> std::array<double,N> norm(const std::array<double,N>&x,const float(&w)[N],const float(&b)[N]){
 double m=0,v=0;for(double a:x)m+=a;m/=N;for(double a:x)v+=(a-m)*(a-m);double d=1/std::sqrt(v/N+1e-5);
 std::array<double,N>r{};for(size_t i=0;i<N;++i)r[i]=(x[i]-m)*d*w[i]+b[i];return r;
}
template<size_t N> std::array<double,N> silu(std::array<double,N>x){for(auto&a:x)a=a/(1+std::exp(-a));return x;}
template<size_t N> std::array<double,N> gelu(std::array<double,N>x){for(auto&a:x)a=a*.5*(1+std::erf(a*.7071067811865475244));return x;}
using Hidden=std::array<double,16>;
inline bool infer(const std::vector<Vec>&g,const std::vector<Vec>&pg,const std::vector<Vec>&pu,const std::vector<Edge>&edges,const std::vector<uint8_t>&pin,std::vector<Vec>&out){
 const size_t n=g.size();if(!n||n!=pg.size()||n!=pu.size()||n!=pin.size()||n>World::maxNodes+1)return false;
 double ss=0;size_t count=0;for(size_t i=0;i<n;++i){if(!g[i].finite()||!pg[i].finite()||!pu[i].finite())return false;if(!pin[i])ss+=g[i].dot(g[i]),++count;}
 double rms=std::sqrt(ss/std::max<size_t>(1,count*3));if(!std::isfinite(rms)||rms<1e-30)return false;
 auto sc=[](double x){return 10*std::tanh(x/10);};
 std::vector<Hidden>h(n),v(n),a(n),hs(n);std::vector<unsigned>deg(n);
 for(size_t i=0;i<n;++i){
  Vec G=pin[i]?Vec{}:g[i],P=pin[i]?Vec{}:pg[i],U=pin[i]?Vec{}:pu[i];
  std::array<double,9>x={sc(G.x/rms),sc(G.y/rms),sc(G.z/rms),sc(P.x/rms),sc(P.y/rms),sc(P.z/rms),sc(U.x/1e-4),sc(U.y/1e-4),sc(U.z/1e-4)};
  h[i]=linear<16,16>(silu(linear<16,9>(x,input_encoder_0_weight,input_encoder_0_bias)),input_encoder_2_weight,input_encoder_2_bias);
  v[i]=norm(h[i],blocks_0_norm1_weight,blocks_0_norm1_bias);
 }
 for(auto&e:edges){if(e.a>=n||e.b>=n||e.a==e.b)return false;++deg[e.a];++deg[e.b];for(size_t j=0;j<16;++j){a[e.a][j]+=v[e.b][j];a[e.b][j]+=v[e.a][j];}}
 Hidden pooled{};
 for(size_t i=0;i<n;++i){for(auto&x:a[i])x/=std::max(1u,deg[i]);auto projected=linear<16,16>(a[i],blocks_0_projection_weight,blocks_0_projection_bias);
  for(size_t j=0;j<16;++j)h[i][j]+=projected[j];auto next=linear<16,64>(gelu(linear<64,16>(norm(h[i],blocks_0_norm2_weight,blocks_0_norm2_bias),blocks_0_mlp_0_weight,blocks_0_mlp_0_bias)),blocks_0_mlp_2_weight,blocks_0_mlp_2_bias);
  for(size_t j=0;j<16;++j)h[i][j]+=next[j];hs[i]=norm(h[i],output_norm_weight,output_norm_bias);for(size_t j=0;j<16;++j)pooled[j]+=hs[i][j]/n;
 }
 auto scale=linear<3,16>(silu(linear<16,16>(pooled,scale_head_0_weight,scale_head_0_bias)),scale_head_2_weight,scale_head_2_bias);
 for(auto&s:scale)s=std::exp(std::max(-20.,std::log(1e-4)+2*std::tanh(s/2)-1));
 out.resize(n);
 for(size_t i=0;i<n;++i){auto d=linear<3,16>(silu(linear<16,16>(hs[i],direction_head_0_weight,direction_head_0_bias)),direction_head_2_weight,direction_head_2_bias);
  out[i]={std::tanh(d[0])*scale[0],std::tanh(d[1])*scale[1],std::tanh(d[2])*scale[2]};if(!out[i].finite())return false;}
 return true;
}
inline Proposal bind(const World&w){
 std::vector<uint8_t>pin;pin.reserve(w.verts.size()+1);for(auto&v:w.verts)pin.push_back(v.pin==1||v.invMass==0);pin.push_back(!w.ball.dynamic||!w.feedback);
 return [pin=std::move(pin)](auto&g,auto&pg,auto&pu,auto&edges,auto&out){return infer(g,pg,pu,edges,pin,out);};
}
}

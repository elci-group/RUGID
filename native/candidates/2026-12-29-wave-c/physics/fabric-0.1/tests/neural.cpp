#include "fabric-nedo.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <chrono>
using namespace rugid_fabric;
template<class T>T read(std::ifstream&f){T a;f.read((char*)&a,sizeof a);assert(f);return a;}
int main(){
 std::ifstream f("neural/synthetic.bin",std::ios::binary);auto samples=read<uint32_t>(f),n=read<uint32_t>(f),en=read<uint32_t>(f);std::vector<Edge>edges;for(unsigned i=0;i<en;++i)edges.push_back({read<uint32_t>(f),read<uint32_t>(f),0,0,0});std::vector<uint8_t>pin;for(unsigned i=0;i<n;++i)pin.push_back(read<uint32_t>(f));
 std::vector<Vec>g(n),p(n),u(n),out;for(unsigned k=0;k<samples;++k)for(unsigned i=0;i<n;++i){g[i]={read<float>(f),read<float>(f),read<float>(f)};p[i]={read<float>(f),read<float>(f),read<float>(f)};u[i]={read<float>(f),read<float>(f),read<float>(f)};}
 assert(rugid_fabric_nedo::infer(g,p,u,edges,pin,out));std::ifstream ref("neural/reference.txt");double worst=0;for(unsigned i=0;i<n;++i){Vec r;ref>>r.x>>r.y>>r.z;assert(ref);worst=std::max(worst,(out[i]-r).norm());}assert(worst<2e-8);
 std::cout<<std::setprecision(12)<<"native_neural_torch_parity_vertices="<<n<<" max_L2_m="<<worst<<"\n";
 World w;w.addPanel(9,9,.6,.6,{-.3,0,-.3},preset(Weave::Knit),true);w.ball={{0,.19,0},{0,-.15,0},.10,.09,true};
 auto base=w;auto proposal=rugid_fabric_nedo::bind(w);unsigned accept=0,reject=0;double maxpen=0,maxforce=0;auto t=std::chrono::steady_clock::now();
 for(int k=0;k<70;++k){auto s=w.step(1./240.,{0,-9.81,0},{},{},12,proposal);assert(s.endE<=s.startE+1e-12);accept+=s.backendAccepted;reject+=s.backendRejected;maxpen=std::max(maxpen,s.penetration);maxforce=std::max(maxforce,s.bodyContact.norm());assert((s.bodyContact+s.clothContact).norm()<1e-9);}
 double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();
 assert(accept>0&&maxforce>0);assert(maxpen<.025);std::cout<<"neural_live_steps=70 accepted="<<accept<<" rejected="<<reject<<" max_penetration_m="<<maxpen<<" peak_contact_N="<<maxforce<<" host_seconds="<<sec<<"\n";
 for(int k=0;k<70;++k)base.step(1./240.,{0,-9.81,0},{},{},12);
 std::cout<<"final_body_y_neural="<<w.ball.p.y<<" CPU_fallback="<<base.ball.p.y<<" delta_m="<<std::abs(w.ball.p.y-base.ball.p.y)<<"\n";
}

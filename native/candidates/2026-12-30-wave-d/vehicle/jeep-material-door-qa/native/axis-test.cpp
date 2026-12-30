#include <cassert>
#include <fstream>
#include <iostream>
#include <iomanip>
#include "render-piccadilly.hpp"
#include "adapters/crowd.hpp"
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "fleetdraw.hpp"
void observeAxis(size_t,int,V*);
#include "multifleet.hpp"
#include "fleet-data.hpp"
void Frame::lensBand(int,int){}
struct Ref {uint32_t w;float v[3][3];};static_assert(sizeof(Ref)==40);std::vector<Ref> ref;
V tr;double yaw0,dist0,maxerr;size_t checks,wtags[5];V center[5]={{},{1.2912f,.409387f,-.794474f},{-1.01666f,.409387f,-.794474f},{1.2912f,.409387f,.790586f},{-1.01666f,.409387f,.790586f}};
void observeAxis(size_t i,int w,V* v){assert(ref.at(i).w==unsigned(w));wtags[w]++;
 for(int j=0;j<3;++j){auto r=ref[i].v[j];double x=r[0],y=r[1],z=r[2];
 if(w){double t=-dist0/.4162,c=cos(t),s=sin(t),dx=x-center[w].x,dy=y-center[w].y;x=center[w].x+dx*c-dy*s;y=center[w].y+dy*c+dx*s;}
 double X=tr.x+x*cos(yaw0)-z*sin(yaw0),Y=tr.y+y,Z=tr.z+x*sin(yaw0)+z*cos(yaw0);
 double err=sqrt(pow(X-v[j].x,2)+pow(Y-v[j].y,2)+pow(Z-v[j].z,2));maxerr=std::max(err,maxerr);++checks;}
}
int main(){std::ifstream in("axis-qa/witness.bin",std::ios::binary);ref.resize(19453);assert(in.read((char*)ref.data(),sizeof(Ref)*ref.size())&&in.peek()==EOF);
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);f->eye={4,2,-4};f->forward=(V{0,1,0}-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();assert(f->jpSourceAxes);teef_lamps::Input ctl{};teef_lamps::State st{};
 std::array<FleetMesh::Pivot,4> pv{};for(int i=0;i<4;i++)pv[i]={{center[i+1].x,center[i+1].y,-center[i+1].z},.4162f,1};FleetMesh car;assert(FleetMesh::load(car,"JeepWrangler",{3.86622f,1.87794f,1.90520f},pv,false));
 for(int i=0;i<5;i++){static double d[]={0,.1,1.75,-2.25,4.6};static double y[]={0,0,.15,-.72,1.23};dist0=d[i];yaw0=y[i];tr=i?V{.23f,.07f,-.44f}:V{};f->tris.clear();for(auto&b:f->bins)b.clear();car.draw(*f,tr,yaw0,dist0,ctl,st,120);}
 assert(checks==5ul*19453*3&&maxerr<3e-6&&wtags[1]==9590&&wtags[2]==9590&&wtags[3]==9590&&wtags[4]==9590);std::cout<<std::setprecision(12)<<"PASS actual source/pivot coordinates through corrected FleetMesh::draw; 5 ordinary poses; "<<checks<<" actual source corners, maximum vector discrepancy "<<maxerr<<" m; four independently source-assigned rolling owners and parked spare/corner roles matched."<<std::endl;
}

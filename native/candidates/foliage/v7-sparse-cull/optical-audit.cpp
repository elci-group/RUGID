#include "park.hpp"
#include "optical-field.hpp"
#include <iostream>
#include <cassert>
#include <iomanip>
V world(const OpticalField&f,float x,float y,float z){return f.sun+f.forward*z+f.right*(x*z/f.ref)+f.up*(y*z/f.ref);}
float unitArea(const OpticalField&f,V p){auto c=f.project(p);double factor=double(f.ref)/c.z;return f.q*f.q/(factor*factor*(p-f.sun).length()/c.z);}
int main(){
 OpticalField f;f.init({-45,85,110},{-20,0,-20},{20,22,20});float x=f.x0+f.q*20.5f,y=f.y0+f.q*25.5f,z=f.z0+f.dz*10.5f;V a=world(f,x,y,z),b=world(f,x,y,z+f.dz*3.f);
 f.splat(a,unitArea(f,a),1,true);f.splat(b,unitArea(f,b),1,true);
 assert(f.nLeaf==2&&f.overflows==0&&f.depositQ==8192&&f.storedQ==8192);
 f.finish();
 float before=f.query(world(f,x,y,z-f.dz)),own=f.query(a),between=f.query(world(f,x,y,z+f.dz*2)),behind=f.query(world(f,x,y,z+f.dz*5));
 assert(before==1&&own==1&&std::abs(between-std::exp(-1.f))<.0005f&&std::abs(behind-std::exp(-2.f))<.0005f);
 assert(f.query(world(f,x+f.q*20,y+f.q*20,z+f.dz*6))==1);
 auto h=f.hash();auto bytes=f.bytes();f.init({-45,85,110},{-20,0,-20},{20,22,20});f.splat(a,unitArea(f,a),1,true);f.splat(b,unitArea(f,b),1,true);f.finish();assert(f.hash()==h&&f.bytes()==bytes);
 OpticalField q;q.init({-45,85,110},{-20,0,-20},{20,22,20});V p=world(q,x+.3f*q.q,y+.7f*q.q,z);q.splat(p,unitArea(q,p),1,true);assert(q.depositQ==4096&&q.storedQ==4096&&q.saturations==0&&q.overflows==0);
 uint64_t exact=0;for(unsigned i=0;i<q.W;i++)for(unsigned j=0;j<q.H;j++)for(unsigned k=0;k<q.D;k++)exact+=q.get(i,j,k);assert(exact==4096);
 OpticalField huge;huge.init({-2000,4000,5000},{-1000,0,-1000},{1000,200,1000});auto worst=uint64_t(huge.TW)*huge.TH*huge.tileBytes()+huge.cells.capacity()*sizeof(huge.cells[0])+huge.lut.capacity()*sizeof(float);assert(worst<=OpticalField::maxBytes&&huge.q>.35f);
 std::cout<<std::setprecision(10)<<"tau1="<<between<<" tau2="<<behind<<" sun_side="<<before<<" own_layer="<<own<<" fractional_deposit_q="<<exact<<" allocated_bytes="<<bytes<<" deterministic_hash="<<h<<" large_cap_bytes="<<worst<<" large_cell_m="<<huge.q<<"\n";
}

#pragma once
#include <fstream>
#include <vector>
#include <array>
#include <zlib.h>
#include "lamps.hpp"
// Transient decoded donor reused by all view instances. Coordinates metres: X forward, Y up, Z left.
struct FleetDraw {
 struct T {V p[3],base;float uv[3][2];unsigned char tag,role;bool window=false;};std::vector<T> triangles;
 V head[2]{};
 static bool raw(const char*p,std::vector<unsigned char>&b){std::ifstream f(p,std::ios::ate|std::ios::binary);auto n=f.tellg();if(n<=0||n>(8<<20))return false;b.resize(size_t(n));f.seekg(0);return(bool)f.read((char*)b.data(),n);}
 static unsigned u(const unsigned char*p){unsigned n;memcpy(&n,p,4);return n;}static float fl(const unsigned char*p){float f;memcpy(&f,p,4);return f;}
 static bool inflateBlob(const std::vector<unsigned char>&b,size_t h,unsigned len,unsigned crc,std::vector<unsigned char>&r){if(b.size()<h||!len||len>16*1024*1024)return false;r.resize(len);uLongf out=len;uLong in=b.size()-h;return uncompress2(r.data(),&out,b.data()+h,&in)==Z_OK&&out==len&&in==b.size()-h&&crc32(0,r.data(),out)==crc;}
 bool load(const char*mp,const char*ap,const char*maskp){triangles.clear();head[0]=head[1]={};std::vector<unsigned char>a,b,blob,atlas,mask;if(!raw(mp,a)||!raw(ap,b)||!raw(maskp,mask)||a.size()<20||b.size()<24||memcmp(a.data(),"HATCHZ2",8)||memcmp(b.data(),"MINIAT1",8))return false;
 if(u(a.data()+8)!=26804||mask.size()!=26804||u(a.data()+12)!=26804*92||u(b.data()+8)!=1024||u(b.data()+12)!=4||u(b.data()+16)!=12582912)return false;
 if(!inflateBlob(a,20,u(a.data()+12),u(a.data()+16),blob)||!inflateBlob(b,24,u(b.data()+16),u(b.data()+20),atlas))return false;float weights[2]{};
 for(size_t i=0;i<mask.size();i++){auto p=blob.data()+i*92;T t{};t.tag=mask[i];t.role=p[0];if(t.tag>9)return false;unsigned tex=p[5]>>2;if(tex>4)return false;
 for(int j=0;j<3;j++){auto v=p+8+j*28;t.p[j]={fl(v),fl(v+4),fl(v+8)};t.uv[j][0]=fl(v+12);t.uv[j][1]=fl(v+16);if(!std::isfinite(t.p[j].x)||!std::isfinite(t.p[j].y)||!std::isfinite(t.p[j].z))return false;}
 if(t.tag/2==teef_lamps::Head){float weight=cross(t.p[1]-t.p[0],t.p[2]-t.p[0]).length();weights[t.tag%2]+=weight;head[t.tag%2]=head[t.tag%2]+(t.p[0]+t.p[1]+t.p[2])*(weight/3);}
 if(tex){float U=0,W=0;for(int j=0;j<3;j++){U+=fl(p+20+j*28)/3;W+=fl(p+24+j*28)/3;}unsigned x=(unsigned)int(floorf(1024*(U-floorf(U))))&1023,y=(unsigned)int(floorf(1024*(1-W+floorf(W))))&1023;auto q=atlas.data()+(((tex-1)*1024+y)*1024+x)*3;t.base={float(q[0]),float(q[1]),float(q[2])};}else t.base={float(p[1]),float(p[2]),float(p[3])};
 // Opaque, blue-grey distant glazing is deliberately restricted to this traffic LOD.
 if((p[5]&3)==1){if(p[0]!=74||t.tag!=0)return false;if(p[6]==31)continue;if(p[6]!=38)return false;t.window=true;t.base={58,76,91};}triangles.push_back(t);}
 for(int i=0;i<2;i++){if(weights[i]<=0)return false;head[i]=head[i]/weights[i];}return true;}
 static V world(V p,V ground,float yaw){float c=cosf(yaw),s=sinf(yaw);return ground+V{p.x*c-p.z*s,p.y,p.x*s+p.z*c};}
 void draw(Frame&f,V ground,float yaw,teef_lamps::Input in,teef_lamps::State state,uint64_t tick)const{float c=cosf(yaw),s=sinf(yaw);for(auto&t:triangles){V p[3];for(unsigned j=0;j<3;j++){V a=t.p[j];p[j]=ground+V{a.x*c-a.z*s,a.y,a.x*s+a.z*c};}V n=cross(p[1]-p[0],p[2]-p[0]).normal(),col=t.base*(.31f+.51f*clamp(n.y)+.13f*clamp(n.x));if(t.tag){float e=teef_lamps::output(teef_lamps::Lens(t.tag/2),t.tag%2,in,state,tick);V radiance=t.tag/2==teef_lamps::Amber?V{255,156,15}:t.tag/2==teef_lamps::Red?V{255,15,10}:V{248,251,255}; col=t.base*.06f+radiance*(1.78f*e);}
 int tex=Frame::CAR_FIRST+t.role-73;if(t.window&&f.vehicleGlassEnabled){V mid=(t.p[0]+t.p[1]+t.p[2])*(1.f/3);float nx=n.x*c+n.z*s;tex=Frame::vehicleGlassTex(vehicle_texmat::classify(mid.x,nx,1.95,false,false));} if(t.tag&&teef_lamps::output(teef_lamps::Lens(t.tag/2),t.tag%2,in,state,tick)>.15f)tex=Frame::CAR_LAMP;f.tri({f.camera(p[0]),t.uv[0][0],t.uv[0][1],col},{f.camera(p[1]),t.uv[1][0],t.uv[1][1],col},{f.camera(p[2]),t.uv[2][0],t.uv[2][1],col},tex,.03f);}}
};

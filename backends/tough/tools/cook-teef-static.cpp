// Offline title adapter; compile against the exact checked TEEF source edition.
#include "park.hpp"
#include <map>
#include <array>
#include <tuple>
#include <limits>
#include <fstream>
#include <cerrno>
#include <cstdint>

constexpr int origin_x=1394,origin_z=2038, side=32, n=12, radius=side*n/2;
using Tint=std::array<uint8_t,4>;
using Key=std::tuple<int,int,Tint>;
constexpr Tint tints[]={
 {90,95,99,255}, {145,145,149,255}, {71,114,82,255}, {126,142,92,255},
 {102,112,126,255}, {154,149,134,255}, {49,98,129,255}, {174,141,113,255},
 {117,130,147,255}, {100,104,110,255}, {159,97,79,255}, {147,149,132,255}
};
static std::array<uint32_t,3> key_of(V p){
   std::array<uint32_t,3> r{};
   const float f[]={p.x==0?0:p.x,p.y==0?0:p.y,p.z==0?0:p.z};
   std::memcpy(r.data(),f,sizeof(f));return r;
}
struct Batch{
 std::map<std::array<uint32_t,3>,uint16_t> used;
 std::vector<std::array<uint32_t,3>> points;
 std::vector<uint16_t> indices;
 void tri(V a,V b,V c){
   if(cross(b-a,c-a).length()<.00002f)return;
   if(points.size()>65532||indices.size()>196602)throw std::runtime_error("cell exceeded ES2 baseline; split offline");
   for(V p:{a,b,c}){
     if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))throw std::runtime_error("nonfinite source");
     p.x-=origin_x;p.z-=origin_z;
     const auto k=key_of(p);
     const auto r=used.emplace(k,uint16_t(points.size()));
     if(r.second)points.push_back(k);
     indices.push_back(r.first->second);
   }
 }
 void quad(V a,V b,V c,V d){tri(a,b,c);tri(a,c,d);}
};
static void u32(std::ostream&o,uint32_t n){for(int j=0;j<4;j++)o.put(char((n>>(j*8))&255));}
static void u16(std::ostream&o,uint16_t n){o.put(char(n&255));o.put(char(n>>8));}
int main(int argc,char**argv){
 if(argc!=2&&argc!=3){std::fprintf(stderr,"run from TEEF's root: cook-teef-static plaza.rts [plaza-packed.rts]\n");return 2;}
 try{
   Park w;w.load();std::map<Key,Batch> batches;
   size_t building_count=0,roof_count=0;
   for(int cz=0;cz<n;cz++)for(int cx=0;cx<n;cx++){
     const int x0=origin_x-radius+cx*side,z0=origin_z-radius+cz*side;
     for(int z=z0;z<z0+side;z+=2)for(int x=x0;x<x0+side;x+=2){
       const int m=w.mat(x+1,z+1);
       const auto col=tints[m<12?m:0];
       auto point=[&](int xx,int zz){return V{float(xx),w.base(xx,zz),float(zz)};};
       batches[{cz,cx,col}].quad(point(x,z),point(x,z+2),point(x+2,z+2),point(x+2,z));
     }
   }
   for(const auto& b:w.buildings){
     const auto dx=b.mid.x-origin_x,dz=b.mid.z-origin_z;
     if(dx<-radius||dx>=radius||dz<-radius||dz>=radius||b.edge.size()<4)continue;
     // Plain footprints are the source's ordinary extrusions. Landmark-specific
     // procedural models are not approximated by drawing their collision shell.
     if(b.type>=1&&b.type<=4)continue;
     const int cx=int((dx+radius)/side),cz=int((dz+radius)/side);
     const uint8_t v=uint8_t(97+b.id%62);
     auto& walls=batches[{cz,cx,{v,uint8_t(v+6),uint8_t(v+13),255}}];
     auto& roof=batches[{cz,cx,{uint8_t(v-15),uint8_t(v-11),uint8_t(v-5),255}}];
     const V lift{0,b.tall,0},floor{0,b.floor,0};
     std::vector<V> polygon;
     for(auto a:b.edge)if(polygon.empty()||(a-polygon.back()).span()>.001f)polygon.push_back(a);
     if(polygon.size()>1&&(polygon.back()-polygon.front()).span()<.001f)polygon.pop_back();
     if(polygon.size()<3)continue;
     for(size_t j=0;j<polygon.size();j++){
        V a=polygon[j]+floor,c=polygon[(j+1)%polygon.size()]+floor;
        walls.quad(a,c,c+lift,a+lift);
     }
     ++building_count;
     // Only convex footprints receive a fan cap. Concave outlines retain
     // their walls and are counted as uncapped instead of filling wrong space.
     bool pos=false,neg=false;
     for(size_t j=0;j<polygon.size();j++){
       const float k=cross(polygon[(j+1)%polygon.size()]-polygon[j],
          polygon[(j+2)%polygon.size()]-polygon[(j+1)%polygon.size()]).y;
       pos|=k>.0001f;neg|=k<-.0001f;
     }
     if(pos!=neg){
        const V y=floor+lift;
        for(size_t j=1;j+1<polygon.size();j++)
          roof.tri(polygon[0]+y,polygon[j]+y,polygon[j+1]+y);
        ++roof_count;
     }
   }
   size_t count=0,vcount=0,icount=0;
   for(const auto& q:batches)if(!q.second.indices.empty()){++count;vcount+=q.second.points.size();icount+=q.second.indices.size();}
   if(!count||count>4096||8+count*12+vcount*20+icount*2>12*1024*1024)throw std::runtime_error("scene exceeds probe limits");
   std::ofstream out(argv[1],std::ios::binary|std::ios::trunc);if(!out)throw std::runtime_error("could not open output");
   out.write("RTS1",4);u32(out,uint32_t(count));
   for(const auto& q:batches){
     const auto& b=q.second;if(b.indices.empty())continue;
     const auto tint=std::get<2>(q.first);
     out.write(reinterpret_cast<const char*>(tint.data()),4);
     u32(out,uint32_t(b.points.size()));u32(out,uint32_t(b.indices.size()));
     for(auto pt:b.points){
       for(auto x:pt)u32(out,x);
       uint32_t uv=0;const float f=.0625f;std::memcpy(&uv,&f,sizeof(f));u32(out,uv);u32(out,uv);
     }
     for(uint16_t i:b.indices)u16(out,i);
   }
   out.close();if(!out)throw std::runtime_error("short output");
   if(argc==3){
      std::map<Tint,uint16_t> palette;
      std::array<Tint,256> texture;
      texture.fill(Tint{255,255,255,255});
      struct Slot{uint16_t colour;const Batch* batch;};
      std::map<std::pair<int,int>,std::vector<Slot>> grouped;
      for(const auto& q:batches)if(!q.second.indices.empty()){
         const auto c=std::get<2>(q.first);
         auto pos=palette.find(c);
         if(pos==palette.end()){
            if(palette.size()==256)throw std::runtime_error("palette is full");
            const auto k=uint16_t(palette.size());texture[k]=c;
            pos=palette.emplace(c,k).first;
         }
         grouped[{std::get<0>(q.first),std::get<1>(q.first)}].push_back({pos->second,&q.second});
      }
      std::ofstream packed(argv[2],std::ios::binary|std::ios::trunc);
      if(!packed)throw std::runtime_error("could not open packed output");
      packed.write("RTS2",4);u32(packed,uint32_t(grouped.size()));
      for(const auto& c:texture)packed.write(reinterpret_cast<const char*>(c.data()),4);
      for(const auto& group:grouped){
        size_t vc=0,ic=0;
        for(auto slot:group.second){vc+=slot.batch->points.size();ic+=slot.batch->indices.size();}
        if(vc>65535||ic>196605)throw std::runtime_error("packed cell exceeds ES2 baseline");
        const Tint white{255,255,255,255};
        packed.write(reinterpret_cast<const char*>(white.data()),4);
        u32(packed,uint32_t(vc));u32(packed,uint32_t(ic));
        for(auto slot:group.second){
          const float uv[]={((slot.colour%16)+.5f)/16,((slot.colour/16)+.5f)/16};
          uint32_t bits[2]{};std::memcpy(bits,uv,sizeof(bits));
          for(auto xyz:slot.batch->points){for(auto x:xyz)u32(packed,x);for(auto x:bits)u32(packed,x);}
        }
        size_t base=0;
        for(auto slot:group.second){
          for(auto k:slot.batch->indices)u16(packed,uint16_t(base+k));
          base+=slot.batch->points.size();
        }
      }
      packed.close();if(!packed)throw std::runtime_error("short packed output");
      std::printf("packed_batch_count=%zu palette_colours=%zu texture_bytes=1024 same_vertices=%zu same_triangles=%zu\n",
                  grouped.size(),palette.size(),vcount,icount/3);
   }
   std::printf("centre=%d,%d size=%dm grid=%dm cells=%d buildings=%zu convex_roofs=%zu batches=%zu vertices=%zu triangles=%zu\n",
               origin_x,origin_z,n*side,2,n*n,building_count,roof_count,count,vcount,icount/3);
   return 0;
 }catch(const std::exception&e){std::fprintf(stderr,"cook rejected: %s\n",e.what());return 1;}
}

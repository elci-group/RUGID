#pragma once
#include "building_detail.hpp"
namespace teef_east {
struct Structures{
 struct Building{
   std::vector<V> edge;std::vector<std::array<unsigned,3>> roof;
   V p{};float ht=0,radius=0;uint32_t id=0;bool brickSouthEvidence=false,eastPloughEvidence=false;
 };
 std::vector<Building> geometry;
 std::vector<std::pair<std::string,V>> pockets;
 void loadPockets(const char* path){
   FILE* f=fopen(path,"rb");if(!f)return;
   char code[12];int e,n;
   while(pockets.size()<10&&fscanf(f,"%11s%d%d",code,&e,&n)==3){
      if(e>=530000&&e<563000&&n>=169000&&n<197000)pockets.push_back({code,{e-Easting,0,Northing-n}});
   }
   fclose(f);
 }
 V preferred(const Shape& s,V fallback)const{
   for(auto& [key,p]:pockets)if(key==s.key&&s.contains(p))return p;
   return fallback;
 }
 static double turn(V a,V b,V c){
    return (double(b.x)-a.x)*(double(c.z)-a.z)-(double(b.z)-a.z)*(double(c.x)-a.x);
 }
 static bool tess(Building& b){
    const auto&p=b.edge;
    std::vector<unsigned> ring;
    double area=0;
    for(unsigned i=0;i<p.size();i++){ring.push_back(i);area+=turn(p[0],p[i],p[(i+1)%p.size()]);}
    if(fabs(area)<1)return false;
    if(area<0)std::reverse(ring.begin(),ring.end());
    while(ring.size()>3){
       bool cut=false;
       for(unsigned i=0;i<ring.size();i++){
          unsigned x=ring[i?i-1:ring.size()-1],y=ring[i],z=ring[(i+1)%ring.size()];
          const double chirality=turn(p[x],p[y],p[z]);
          if(fabs(chirality)<.0001){ring.erase(ring.begin()+i);cut=true;break;}
          if(chirality<0)continue;
          bool outside=true;
          for(unsigned q:ring){
             if(q==x||q==y||q==z)continue;
             if(turn(p[x],p[y],p[q])>=0&&turn(p[y],p[z],p[q])>=0&&turn(p[z],p[x],p[q])>=0){outside=false;break;}
          }
          if(!outside)continue;
          b.roof.push_back({x,y,z});ring.erase(ring.begin()+i);cut=true;break;
       }
       if(!cut)return false;
    }
    if(ring.size()!=3||fabs(turn(p[ring[0]],p[ring[1]],p[ring[2]]))<.0001)return false;
    b.roof.push_back({ring[0],ring[1],ring[2]});
    return true;
 }
 bool load(const char* path){
#ifdef TEEF_MAP_IO
   FILE* fp=fopen(path,"rb");if(!fp)return false;
   unsigned char h[16];
   if(fread(h,1,16,fp)!=16||memcmp(h,"TEEFEB1\0",8)){fclose(fp);return false;}
   auto count=TerrainLayer::get32(h+8),bytes=TerrainLayer::get32(h+12);
   if(!count||count>16000||!bytes||bytes>12u*1024*1024||fseek(fp,0,SEEK_END)){fclose(fp);return false;}
   long n=ftell(fp);
   if(n<=16||n>6*1024*1024||fseek(fp,16,SEEK_SET)){fclose(fp);return false;}
   std::vector<unsigned char> src(size_t(n-16)),v(bytes);
   const bool read=fread(src.data(),1,src.size(),fp)==src.size();fclose(fp);
   if(!read||!teef_map_io::block(v.data(),v.size(),src.data(),src.size()))return false;
   std::vector<Building> received;size_t off=0;received.reserve(count);
   for(uint32_t i=0;i<count;i++){
      const size_t recordStart=off;
      if(off+4>v.size())return false;
      const auto height=TerrainLayer::get16(v.data()+off),vertices=TerrainLayer::get16(v.data()+off+2);
      off+=4;
      if(height<22||height>1600||vertices<3||vertices>90||off+size_t(vertices)*8>v.size())return false;
      Building b;b.ht=height*.1f;b.id=0x80000000u+i;
      for(int j=0;j<vertices;j++){
         int x=int32_t(TerrainLayer::get32(v.data()+off)),z=int32_t(TerrainLayer::get32(v.data()+off+4));off+=8;
         if(x<-250000||x>250000||z<-250000||z>250000)return false;
         V p={x*.25f,0,z*.25f};b.edge.push_back(p);b.p=b.p+p;
      }
      static constexpr unsigned char expected[]="\xba\x00\x10\x00\xa8\xe8\xff\xff\xb5\x0e\x00\x00\xc6\xe8\xff\xff\xc8\x0e\x00\x00\xe4\xe8\xff\xff\x17\x0f\x00\x00\xcb\xe8\xff\xff\x21\x0f\x00\x00\xdc\xe8\xff\xff\x4e\x0f\x00\x00\x85\xe8\xff\xff\x6d\x0f\x00\x00\x7b\xe8\xff\xff\x62\x0f\x00\x00\x84\xe8\xff\xff\x55\x0f\x00\x00\x7c\xe8\xff\xff\x3e\x0f\x00\x00\x6e\xe8\xff\xff\x43\x0f\x00\x00\x3e\xe8\xff\xff\xc3\x0e\x00\x00\x63\xe8\xff\xff\xb5\x0e\x00\x00\x63\xe8\xff\xff\xa4\x0e\x00\x00\x6f\xe8\xff\xff\x9a\x0e\x00\x00\x76\xe8\xff\xff\xae\x0e\x00\x00\xa0\xe8\xff\xff\x9e\x0e\x00\x00"; b.brickSouthEvidence=(b.id==0x800003c4u&&vertices==16&&height==186&&off-recordStart==sizeof(expected)-1&&memcmp(v.data()+recordStart,expected,sizeof(expected)-1)==0);
      b.eastPloughEvidence=teef_plough::exactRecord(b.id,v.data()+recordStart,off-recordStart);
      b.p=b.p/float(vertices);
      for(V p:b.edge)b.radius=max(b.radius,(p-b.p).span());
      if(tess(b))received.push_back(std::move(b));
   }
   if(off!=v.size())return false;
   geometry=std::move(received);return true;
#else
   (void)path;return false;
#endif
 }
 static const Structures& shared(){
   static const Structures x=[](){Structures z;if(z.load(TEEF_MAP_FILE("east-buildings.tlb")))z.loadPockets(TEEF_MAP_FILE("east-detail-sites.txt"));return z;}();return x;
 }
 void draw(Frame&f,const TerrainLayer&t,V eye)const{
   int shown=0;
   for(const auto& b:geometry){
     if((b.p-eye).span()>178+b.radius||shown>=160)continue;
     const auto h=t.sample(b.p);if(!h.valid)continue;
     V p=b.p+Y*(h.h+b.ht*.5f);
     if(!f.visible(p,b.radius+b.ht*.51f,178))continue;
     std::array<V,90> ground,roof;
     float peak=h.h;bool ok=true;
     for(size_t i=0;i<b.edge.size();i++){
       const auto z=t.sample(b.edge[i]);if(!z.valid){ok=false;break;}
       ground[i]=b.edge[i]+Y*(z.h-.08f);peak=max(peak,z.h);
     }
     if(!ok)continue;
#ifdef TEEF_MAP_IO
     if(f.useBlenderSurveys&&(b.p-eye).span()<=172.f){
       const auto* a=teef_blend::Bundle::regional().find(b.id);
       if(a&&(V{a->anchor.x,0,a->anchor.z}-b.p).span()<=b.radius+5.f){
          const V anchor={a->anchor.x,peak+a->anchor.y,a->anchor.z};
          for(const auto& tri:a->f){
             const V A=a->v[tri.a]+anchor,B=a->v[tri.b]+anchor,C=a->v[tri.c]+anchor;
             const V n=cross(B-A,C-A).normal();
             const V tint=tri.paint*clamp(.82f+n.dot(V{-.23f,.32f,-.14f})*.44f,.55f,1.0f);
             f.tri({f.camera(A),0,0,tint},{f.camera(B),0,0,tint},{f.camera(C),0,0,tint});
          }
          ++shown;++f.blenderSurveyMeshes;continue;
       }
     }
#endif
     for(size_t i=0;i<b.edge.size();i++)roof[i]=b.edge[i]+Y*(peak+b.ht);
     for(size_t i=0;i<b.edge.size();i++){
       const size_t j=(i+1)%b.edge.size();
       const V n=(roof[j]-roof[i]).normal().side();
       float light=.75f+n.dot(V{.31f,0,.32f})*.28f;
       V tone{132+b.ht*.32f,112+b.ht*.45f,94+b.ht*.37f};
       if(b.brickSouthEvidence&&i==4)f.eastBrickFace(ground[i],ground[j],roof[j],roof[i],tone*light);
       else if(b.eastPloughEvidence&&i==teef_plough::Edge)f.eastPloughFace(ground[i],ground[j],roof[j],roof[i],tone*light);
       else f.face(ground[i],ground[j],roof[j],roof[i],tone*light);
     }
     for(auto s:b.roof){
       const V clr{113,108,102};
       f.tri({f.camera(roof[s[0]]),0,0,clr},{f.camera(roof[s[1]]),0,0,clr},{f.camera(roof[s[2]]),0,0,clr});
     }
     ++shown;
   }
 }
};
}

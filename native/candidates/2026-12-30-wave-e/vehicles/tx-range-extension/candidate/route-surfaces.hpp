#pragma once
#include <unordered_map>
struct RouteSurfaces{
 struct Surf{int role;V p[3];};
 struct Edge{V a,b;};
 struct Railing{unsigned long id;float height,spacing;std::vector<V> points;};
 std::vector<Surf> faces;std::vector<Edge> curbs,lower;std::vector<Railing> railings;
 std::unordered_map<long long,std::vector<int>> bins;
 static long long key(int x,int z){return (static_cast<unsigned long long>(uint32_t(x))<<32)|uint32_t(z);}
 static float cross2(V a,V b,V c){return (b.x-a.x)*(c.z-a.z)-(b.z-a.z)*(c.x-a.x);}
 static float dist(V p,V a,V b){p.y=a.y=b.y=0;V d=b-a;float t=clamp((p-a).dot(d)/max(.000001f,d.dot(d)));return (p-a-d*t).span();}
 float pavementOffset(V p)const{float d=2.75f;for(auto&e:lower)if(fabsf(e.a.x-p.x)<5&&fabsf(e.a.z-p.z)<5)d=min(d,dist(p,e.a,e.b));float a=clamp(d/1.6f);return .032f+.106f*a*a*(3.f-2.f*a);}
 float level(V p,int role,const teef_east::TerrainLayer&t)const{auto q=t.sample(p);assert(q.valid);return q.h+(role==33?pavementOffset(p):role==38?.018f:.032f);}
 int roleAt(V p)const{
  int x=int(floorf((p.x+3372.f)/8.f)),z=int(floorf((p.z-796.f)/8.f));auto it=bins.find(key(x,z));if(it==bins.end())return -1;
  for(int n:it->second){auto&f=faces[n];float a=cross2(f.p[0],f.p[1],p),b=cross2(f.p[1],f.p[2],p),c=cross2(f.p[2],f.p[0],p);
   if((a>=-.0005f&&b>=-.0005f&&c>=-.0005f)||(a<=.0005f&&b<=.0005f&&c<=.0005f))return f.role;}return -1;
 }
 bool load(const char*root,const teef_east::TerrainLayer&t){
  std::string path=root;FILE*f=fopen((path+"/lowered.txt").c_str(),"r");if(!f)return false;unsigned long id;float a,b,c,d;
  while(fscanf(f,"%lu %f %f %f %f",&id,&a,&b,&c,&d)==5)lower.push_back({{a,0,b},{c,0,d}});fclose(f);
  f=fopen((path+"/surfaces.txt").c_str(),"r");if(!f)return false;int role,x,z,facet;float e,g;
  while(fscanf(f,"%d %d %d %d %f %f %f %f %f %f",&role,&x,&z,&facet,&a,&b,&c,&d,&e,&g)==10){
   Surf q{role,{{a,0,b},{c,0,d},{e,0,g}}};if(role!=26&&role!=31&&role!=33&&role!=38)return false;
   for(auto&p:q.p)p.y=level(p,role,t);bins[key(x,z)].push_back(faces.size());faces.push_back(q);
  }fclose(f);
  f=fopen((path+"/kerbs.txt").c_str(),"r");if(!f)return false;while(fscanf(f,"%f %f %f %f",&a,&b,&c,&d)==4){V p{a,0,b},q{c,0,d};p.y=level(p,31,t);q.y=level(q,31,t);curbs.push_back({p,q});}fclose(f);
  f=fopen((path+"/railings.txt").c_str(),"r");if(!f)return false;unsigned n;float h,s;
  while(fscanf(f,"%lu %f %f %u",&id,&h,&s,&n)==4){Railing r{id,h,s,{}};for(unsigned i=0;i<n;i++){if(fscanf(f,"%f %f",&a,&b)!=2)return false;V p{a,0,b};auto q=t.sample(p);if(!q.valid)return false;p.y=q.h+.04f;r.points.push_back(p);}railings.push_back(r);}fclose(f);
  return faces.size()>1000&&!railings.empty();
 }
 static V paint(int role){return role==38?V{230,230,230}:V{255,255,255};}
 static std::pair<float,float> repeat(int role){return role==26?std::pair<float,float>{1.8f,1.2f}:role==33?std::pair<float,float>{1.8f,1.8f}:role==38?std::pair<float,float>{.85f,.85f}:std::pair<float,float>{1.f,1.f};}
 unsigned draw(Frame&f,V eye)const{
  unsigned count=0;
  for(auto &q:faces){V mid=(q.p[0]+q.p[1]+q.p[2])/3.f;if(fabsf(mid.x-eye.x)>195||fabsf(mid.z-eye.z)>195||!f.visible(mid,10.f,200.f))continue;
   auto r=repeat(q.role);if(q.role==31&&f.hackneySize[5]==512)r={2.5f,2.5f};auto uv=[&](V pos){return Point{f.camera(pos),pos.x/r.first,pos.z/r.second,paint(q.role)};};
   f.tri(uv(q.p[0]),uv(q.p[1]),uv(q.p[2]),Frame::HACKNEY_FIRST+q.role-26,.03f);count++;
  }
  for(auto&e:curbs){V mid=(e.a+e.b)*.5f;if(!f.visible(mid,2.f,140.f))continue;
   const float a=max(0.f,pavementOffset(e.a)-.032f),b=max(0.f,pavementOffset(e.b)-.032f),length=(e.b-e.a).span();if(max(a,b)<.004f)continue;
   V colour{238,238,238};f.face(e.a,e.b,e.b+Y*b,e.a+Y*a,colour,Frame::HACKNEY_FIRST,length/1.8f,max(a,b)/1.2f);}
  return count;
 }
 unsigned drawRails(Frame&f,const teef_east::TerrainLayer&t,V eye)const{
  unsigned posts=0;
  auto beam=[&](V a,V b,float thick,V colour){V d=b-a;if(d.span()<.015f)return;V dir=d.normal(),side=dir.side();if(side.span()<.1f)side={1,0,0};V other=cross(dir,side).normal();f.box((a+b)*.5f,d*.5f,side*thick,other*thick,colour);};
  for(auto&r:railings){V col=r.height>1.2f?V{39,43,47}:V{60,68,76};
   for(size_t i=1;i<r.points.size();i++){V a=r.points[i-1],b=r.points[i],mid=(a+b)*.5f;float L=(V{b.x-a.x,0,b.z-a.z}).span();if(L<.15f)continue;
    int n=max(1,int(ceilf(L/2.f)));
    for(int k=0;k<n;k++){auto p=lerp(a,b,float(k)/n),q=lerp(a,b,float(k+1)/n);V m=(p+q)*.5f;if(!f.visible(m,3.f,125.f))continue;
     auto ground=[&](V a){auto h=t.sample(a);a.y=h.valid?h.h:a.y-.04f;int role=roleAt(a);return a+Y*(role==33?pavementOffset(a):.04f);};
     p=ground(p);q=ground(q);beam(p+Y*(r.height-.035f),q+Y*(r.height-.035f),.021f,col);beam(p+Y*.19f,q+Y*.19f,.018f,col);
     auto post=[&](V p){f.box(p+Y*(r.height*.48f),{.035f,0,0},Y*(r.height*.52f),{0,0,.035f},col);posts++;};
     post(p);if(k==n-1)post(q);
     float length=(q-p).span();int bars=max(1,int(lroundf(length/r.spacing)));
     if((m-eye).span()<90)for(int j=1;j<bars;j++){V z=ground(lerp(p,q,float(j)/bars));f.box(z+Y*((r.height+.19f)*.5f),{.011f,0,0},Y*((r.height-.19f)*.5f),{0,0,.011f},col);}
    }
   }
  }return posts;
 }
};

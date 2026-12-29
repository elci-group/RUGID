#pragma once
#include "snapshot.hpp"
#include "park.hpp"  // genuine TEEF native V, dt, dir and cross; no renderer duplication
namespace teef_door {
inline Vec fromRugid(V v){return {double(v.x),double(v.y),double(v.z)};}
inline V toRugid(Vec v){return {float(v.x),float(v.y),float(v.z)};}
struct ChassisFrame {
 V origin{}, forward{1,0,0}, up{0,1,0}, side{0,0,1};
 bool valid()const{return unit(fromRugid(forward))&&unit(fromRugid(up))&&unit(fromRugid(side))&&std::abs(forward.dot(up))<1e-6&&std::abs(forward.dot(side))<1e-6&&std::abs(up.dot(side))<1e-6&&cross(forward,up).dot(side)>.999999f;}
 V world(Vec p)const{return origin+forward*float(p.x)+up*float(p.y)+side*float(p.z);}
 Vec localDirection(V p)const{return {double(p.dot(forward)),double(p.dot(up)),double(p.dot(side))};}
 Vec local(V p)const{return localDirection(p-origin);}
};
inline V nativeDoorVertex(const Spec&s,const State&st,const ChassisFrame&f,V p,bool damageable=false){
 Vec a=fromRugid(p);if(damageable)a=dentVertex(st,a);return f.world(pose(s,st.q,a));
}
inline Box localBox(const ChassisFrame&f,const Box&worldBox){
 Box b=worldBox;b.c=f.local(toRugid(b.c));for(auto&v:b.axis){v=f.localDirection(toRugid(v));v=v/v.norm();}return b;
}
inline bool nativeTick(const Spec&s,State&st,const ChassisFrame&f,double command,bool handle,V worldAccel,V worldGravity,const std::vector<Obstacle>&worldObstacles,const std::vector<Impact>&localImpacts,Output&out){
 if(!f.valid()||!fromRugid(f.origin).valid())return false;
 Input i;i.open=command;i.handle=handle;i.effectiveAcceleration=f.localDirection(worldGravity-worldAccel);i.impacts=localImpacts;
 std::vector<Obstacle> local;for(auto o:worldObstacles){o.box=localBox(f,o.box);local.push_back(o);}
 return tick(s,st,i,local,out);
}
}

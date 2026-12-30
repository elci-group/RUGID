// Included inside teef_human, after source bank load and shoe face indexing.
// Rolling without slip: for angle t, y'=y cos(t)-z sin(t); the instantaneous
// contact vertex has minimum y'. Translation of ankle satisfies dz/dt=-y'.
// Integrate exactly between lower convex-hull edge angles (no circular-foot assumption).
struct ShoeSupport {
 struct P2 {double z,y,at;unsigned vi;};
 std::vector<P2> hull; double zeroZ=0;
 void build(const Lod&m,const std::vector<unsigned>&ids,V ankle){
  std::vector<P2> p;for(auto i:ids){auto v=m.v[i].p-ankle;p.push_back({v.z,v.y,0,i});}
  std::sort(p.begin(),p.end(),[](P2 a,P2 b){if(a.z!=b.z)return a.z<b.z;if(a.y!=b.y)return a.y<b.y;return a.vi<b.vi;});
  for(auto v:p){if(!hull.empty()&&v.z==hull.back().z)continue;
    while(hull.size()>=2){auto b=hull.back(),a=hull[hull.size()-2];if((b.z-a.z)*(v.y-b.y)>(b.y-a.y)*(v.z-b.z))break;hull.pop_back();}
    v.at=hull.empty()?-1.5707963268:atan2(v.y-hull.back().y,v.z-hull.back().z);hull.push_back(v);}
 }
 struct Sol {float height,advance;unsigned vertex;};
 Sol eval(double t)const{
  if(hull.empty())throw std::runtime_error("missing shoe material");
  const auto foot=*(std::upper_bound(hull.begin(),hull.end(),t,[](double a,const P2&b){return a<b.at;})-1);
  double lo=std::min(0.,t),hi=std::max(0.,t),out=0;
  for(size_t i=0;i<hull.size();i++){auto v=hull[i];double a=std::max(lo,v.at),b=std::min(hi,i+1<hull.size()?hull[i+1].at:1.5707963268);if(a<b)out-=v.y*(sin(b)-sin(a))+v.z*(cos(b)-cos(a));}
  return {float(-foot.y*cos(t)+foot.z*sin(t)),float(t<0?-out:out),foot.vi};
 }
};
struct ShoeCache{
 std::array<std::array<ShoeSupport,2>,10> sol;std::array<std::array<std::array<ShoeSupport,2>,2>,10> far;
 std::array<std::array<std::vector<unsigned char>,3>,10> tag;
 ShoeCache(){auditBuildShoe();for(int i=0;i<10;i++){auto&p=population[i];for(int l=0;l<3;l++){
   tag[i][l].assign(p.lod[l].v.size(),0);
   for(int si=0;si<2;si++){int j=1+si*21,k=p.seg[j].a.x<0?0:1;
   for(auto v:auditShoe[i][l][k])tag[i][l][v]=j+5;
   (l?far[i][l-1][k]:sol[i][k]).build(p.lod[l],auditShoe[i][l][k],p.seg[j+5].a);}
 }}}
};
inline const ShoeCache& shoeCache(){static const ShoeCache cache;return cache;}
// The physical intent and canonical ankle target stay independent of camera LOD.
// Decimated shoe hulls differ: correct the displayed ankle and rebuild its own
// exact-length chain. The rest of the body follows only a common downward reach
// correction, never an individual stretch or per-vertex push through the floor.
inline void fitShoeLod(teef_char::BodyPose&pose,unsigned who,int lod){
 auto&c=shoeCache();auto&S=population[who].seg;float dy=0;
 for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;
  auto a=c.sol[who][k].eval(pose.footPitch[k]),b=c.far[who][lod-1][k].eval(pose.footPitch[k]);
  auto&foot=pose.legs[k][2];foot=foot+pose.shoeUp[k]*(b.height-a.height)+pose.shoeForward[k]*(b.advance-a.advance);
  float r=(S[j+4].a-S[j+3].a).length()+(S[j+5].a-S[j+4].a).length()-.00151f;
  auto d=pose.legs[k][0]-foot;dy=std::min(dy,sqrtf(max(.000001f,r*r-d.x*d.x-d.z*d.z))-d.y);}
 V d=Y*dy;pose.pelvis=pose.pelvis+d;pose.chest=pose.chest+d;pose.neck=pose.neck+d;
 for(int k=0;k<2;k++){for(int a=0;a<3;a++)pose.arms[k][a]=pose.arms[k][a]+d;for(int a=0;a<2;a++)pose.legs[k][a]=pose.legs[k][a]+d;}
}

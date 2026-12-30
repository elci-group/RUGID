// Ordinary footwear surface support. No tissue, biological loads or medical claims.
struct SoleCell{V rest;float area=0,u=0,v=0;};
struct TreadGrid{
 std::vector<SoleCell> cells;
 TreadGrid()=default;
 TreadGrid(const Lod&m,const std::vector<unsigned>&ids){
  if(ids.empty())return;
  std::vector<unsigned char> tag(m.v.size(),0);
  float xl=1e6f,xh=-1e6f,zl=1e6f,zh=-1e6f;for(auto i:ids){tag[i]=1;V p=m.v[i].p;xl=std::min(xl,p.x);xh=std::max(xh,p.x);zl=std::min(zl,p.z);zh=std::max(zh,p.z);}
  constexpr unsigned nx=8,nz=19;float dx=(xh-xl)/nx,dz=(zh-zl)/nz;
  std::array<float,nx*nz> y{};y.fill(1e6f);
  // Lower envelope sampled only inside native shoe triangle projected boundaries.
  // These are area cells of the display mesh, not instrumented anatomical regions.
  for(auto&f:m.f){if(!tag[f.i[0]]||!tag[f.i[1]]||!tag[f.i[2]])continue;V a=m.v[f.i[0]].p,b=m.v[f.i[1]].p-a,c=m.v[f.i[2]].p-a;
   double det=b.x*c.z-b.z*c.x;if(fabs(det)<1e-12)continue;
   for(unsigned j=0;j<nz;j++)for(unsigned i=0;i<nx;i++){float x=xl+(i+.5f)*dx,z=zl+(j+.5f)*dz;
    double u=((x-a.x)*c.z-(z-a.z)*c.x)/det,v=(b.x*(z-a.z)-b.z*(x-a.x))/det;if(u<0||v<0||u+v>1)continue;y[j*nx+i]=std::min(y[j*nx+i],float(a.y+b.y*u+c.y*v));}
  }
  for(unsigned j=0;j<nz;j++)for(unsigned i=0;i<nx;i++)if(y[j*nx+i]<100.f)
   cells.push_back({{xl+(i+.5f)*dx,y[j*nx+i],zl+(j+.5f)*dz},dx*dz,(i+.5f)/nx,(j+.5f)/nz});
 }
};
struct Treads {
 std::array<std::array<std::array<TreadGrid,2>,3>,10> grid;
 Treads(){auditBuildShoe();for(unsigned i=0;i<10;i++)for(int l=0;l<3;l++)for(int k=0;k<2;k++)grid[i][l][k]=TreadGrid(population[i].lod[l],auditShoe[i][l][k]);}
};
inline const Treads&treads(){static const Treads t;return t;}
struct SoleForce {V world;float u,v,area,gap;double vertical;};
struct GroundReport {
 bool valid=false;std::array<std::vector<SoleForce>,2> cells;std::array<double,2> vertical{},cop{},minGap{},heightAdjustment{},area{};
 V centre{};double total=0,dy=0,unbalanced=0;unsigned invalid=0;
};
inline Quat shoeWorld(const teef_char::BodyPose&p,int k){
 V n=p.shoeUp[k],z=p.shoeForward[k];auto a=Quat::arc(Y,n);V wz=a.apply({0,0,1});float twist=atan2f(n.dot(cross(wz,z)),wz.dot(z));
 return Quat::spin({1,0,0},p.footPitch[k]).then(a).then(Quat::spin(n,twist));
}
inline void shiftRootForReach(teef_char::BodyPose&p,V d){
 p.pelvis=p.pelvis+d;p.chest=p.chest+d;p.neck=p.neck+d;
 for(int k=0;k<2;k++){for(auto &a:p.arms[k])a=a+d;for(int j=0;j<2;j++)p.legs[k][j]=p.legs[k][j]+d;}
}
inline bool resolveGround(teef_char::BodyPose&p,unsigned who,int lod,GroundReport&out){
 // The local floor is sampled at exact original shoe vertices plus lower
 // envelope cells. Solve one rigid vertical correction, not a vertex warp.
 const auto&person=population[who];auto&m=person.lod[lod];auto&S=person.seg;
 double downward=0;const double total=p.bodyWeight;
 if(!(total>0&&total<2500&&std::isfinite(total))||!p.floorQuery){out.invalid=1;return false;}
 for(int si=0;si<2;si++){
  int j=1+21*si,k=S[j].a.x<0?0:1;V ankle=S[j+5].a;
  auto q=shoeWorld(p,k);V foot=p.legs[k][2];auto&cells=treads().grid[who][lod][k].cells;auto&ids=auditShoe[who][lod][k];
  if(cells.empty()||ids.empty()){out.invalid=2;return false;}
  auto transform=[&](V rest){return foot+q.apply(rest-ankle);};
  auto clearance=[&](V v){return v.y-(*p.floorQuery)(v);};
  float mn=1e6f;for(unsigned vi:ids){float h=clearance(transform(m.v[vi].p));if(!std::isfinite(h)){out.invalid=3;return false;}mn=std::min(mn,h);}
  for(auto&c:cells){float h=clearance(transform(c.rest));if(!std::isfinite(h)){out.invalid=3;return false;}mn=std::min(mn,h);}
  // Contact floor remains a hard geometry constraint, while the virtual
  // shoe/ground interface below is only a distributed load allocation.
  float desired=p.soleLift[k],delta=desired-mn;if(std::abs(delta)>.065f){out.invalid=4;return false;}
  p.legs[k][2].y+=delta;foot.y+=delta;out.heightAdjustment[k]=delta;out.minGap[k]=mn+delta;
  auto&world=out.cells[k];double lo=1e6;for(auto c:cells){V v=transform(c.rest);float h=clearance(v);lo=std::min(lo,double(h));world.push_back({v,c.u,c.v,c.area,h,0});}
  double requested=total*p.supportShare[k];if(!(requested>=0&&requested<=total+1e-6)){out.invalid=5;return false;}
  if(requested>1e-10){
   // 8 mm nominal compliant contact envelope, extended only to reach the
   // nearest sampled cell (and reported). No penetration, calibrated pressure,
   // force history or tissue behavior implied. Vertical components sum to BW.
   double band=.008,sum=0;for(auto&c:world){double close=std::max(0.,1.-(c.gap-lo)/band);
    double dz=(c.v-p.copTarget[k])/.22;
    c.vertical=c.area*close*close*std::exp(-.5*dz*dz);sum+=c.vertical;}
   if(sum<=1e-16){out.invalid=6;return false;}
   double z=0;for(auto&c:world){c.vertical*=requested/sum;if(c.vertical>1e-8){out.area[k]+=c.area;out.vertical[k]+=c.vertical;out.centre=out.centre+c.world*float(c.vertical/total);z+=c.vertical*c.v;}}
   out.cop[k]=z/requested;out.total+=out.vertical[k];
  }else out.cop[k]=0;
  V d=p.legs[k][0]-foot;float a=(S[j+4].a-S[j+3].a).length(),b=(S[j+5].a-S[j+4].a).length();
  double r=double(a)+b-.00151,disc=r*r-d.x*d.x-d.z*d.z;if(disc<=0){out.invalid=7;return false;}
  downward=std::min(downward,std::sqrt(disc)-d.y);
 }
 if(downward<-.065||std::abs(out.total-total)>1e-5){out.invalid=8;return false;}
 shiftRootForReach(p,Y*float(downward));out.dy=downward;out.valid=true;return true;
}

// Neutral walking hinge candidate. Limits are visual engine design parameters,
// not patient-specific anatomy, ligament stiffness, injury or medical limits.
struct WalkHinge{
 static constexpr double lowFlex=6.*3.14159265358979323846/180.,highFlex=120.*3.14159265358979323846/180.;
 static constexpr float sideSine=.20791169f; // 12-degree cone about projected forward
 static std::pair<double,double> range(double a,double b){
  return {sqrt(a*a+b*b+2*a*b*cos(highFlex)),sqrt(a*a+b*b+2*a*b*cos(lowFlex))};
 }
 static bool direction(V axis,V ahead,V&f,V&side){
  f=ahead-axis*ahead.dot(axis);if(f.length()<.18f)return false;f=f.normal();side=cross(axis,f).normal();return side.length()>.9f;
 }
 static V solve(V a,V end,V hint,float upper,float lower){
  // Endpoint is already admitted by the common pelvis constraint. Never clamp
  // to an unrelated endpoint (which would move the planted shoe) or scale links.
  V delta=end-a;const double d=delta.length();V ax=delta/float(d),fw,side;
  if(!direction(ax,{0,0,1},fw,side))throw std::invalid_argument("ordinary knee hinge direction");
  const V h=hint-a-ax*(hint-a).dot(ax);
  // Retain bounded lateral preference, including through the old mirrored
  // hint sign crossing. Forward is always positive and never selected by
  // the sign of the unconstrained reference thigh projection.
  float s=h.length()>.001f?sideSine*clamp(h.normal().dot(side),-1.f,1.f):0.f;
  V bend=(fw*sqrtf(1-s*s)+side*s).normal();
  const double along=(double(upper)*upper+d*d-double(lower)*lower)/(2*d);
  const float out=float(sqrt(std::max(0.,double(upper)*upper-along*along)));
  return a+ax*float(along)+bend*out;
 }
 static bool fit(teef_char::BodyPose&p,unsigned who){
  const auto&S=population[who].seg;double lo=-.035,hi=.035;const float h=.5f*(S[4].a.y+S[25].a.y);
  const V origin=p.pelvis-p.up*h;
  auto sourceHip=[&](V v){return origin+p.right*v.x+p.up*v.y+p.forward*v.z;};
  for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1,b=j+3;V a=sourceHip(S[b].a),e=p.legs[k][2];
   const double u=(S[b+1].a-S[b].a).length(),l=(S[b+2].a-S[b+1].a).length();auto rr=range(u,l);
   // Positive hip-above-foot interval only. Small margins absorb float error.
   V d=a-e;const double h2=double(d.x)*d.x+double(d.z)*d.z;double maxR=rr.second-.00008,minR=rr.first+.00008;
   if(h2>=maxR*maxR)return false;
   lo=std::max(lo,std::max(.21,sqrt(std::max(0.,minR*minR-h2)))-d.y);
   hi=std::min(hi,sqrt(maxR*maxR-h2)-d.y);
  }
  if(lo>hi)return false;float dy=float(std::clamp(0.,lo,hi));shiftRootForReach(p,Y*dy);
  for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1,b=j+3;
   V d=p.legs[k][2]-sourceHip(S[b].a)-Y*dy;double dist=d.length();auto rr=range((S[b+1].a-S[b].a).length(),(S[b+2].a-S[b+1].a).length());V fw,side;
   if(dist<rr.first-1e-6||dist>rr.second+1e-6||!direction(d.normal(),p.forward,fw,side))return false;
  }return true;
 }
};

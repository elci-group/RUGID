#pragma once
// Exact centre convention of the admitted bike-only.dat groups 1/2. Their
// material-0 tyre vertices reach .353m from this axle (not the old .345m
// axle height). Render only: preserve the original collider/anchor pose.
constexpr float bikeWheelRadius=.353f;
struct BikeWheelFrame{
 V centre,axle,up,forward;
};
inline BikeWheelFrame bikeWheelFrame(const Bike&b,int part){
 const V axis=b.facing(),side=axis.side();
 const float roll=b.roll*.82f,cs=cosf(roll),sn=sinf(roll);
 const V r=side*cs-Y*sn,u=Y*cs+side*sn;
 const float slope=b.grounded?b.tilt:clamp(b.v.y*.036f,-.28f,.28f);
 const float norm=1.f/sqrtf(1.f+slope*slope);
 const V fwd=(axis+u*slope)*norm,up=(u-axis*slope)*norm;
 const float wturn=part==1?b.steer*.45f*clamp(1-b.v.span()*.042f,.17f,1):0.f;
 const float c=cosf(wturn),s=sinf(wturn);
 const float z=(part==1?.5f:-.5f)*b.tune.wheel();
 // Keep the axle attachment point exactly at the existing unspun pose. Use
 // an orthonormal rotation for its offsets rather than its linearized slope.
 const float cz=part==1?.447f+(z-.447f)*c:z;
 const float cx=part==1?(z-.447f)*s:0.f;
 const V centre=b.p+r*cx+u*(.345f+cz*slope)+axis*(cz-.345f*slope);
 return {centre,r*c-fwd*s,up,r*s+fwd*c};
}
// Orient the previously measured up axis into the new axle plane by a
// minimal rotation. A change in chassis pitch is not a free wheel revolution.
inline V transportWheelUp(const BikeWheelFrame&a,const BikeWheelFrame&b){
 const V k=cross(a.axle,b.axle);
 const float d=clamp(a.axle.dot(b.axle),-1.f,1.f);
 if(d<-.999f)return b.up; // only possible across a discontinuous reset
 return (a.up+cross(k,a.up)+cross(k,cross(k,a.up))/(1.f+d)).normal();
}
inline void Bike::updateWheelRoll(const Bike&prior){
 for(int part=1;part<=2;part++){
   const int i=part-1;
   const BikeWheelFrame a=bikeWheelFrame(prior,part),b=bikeWheelFrame(*this,part);
   const V tangent=(a.forward+b.forward).normal();
   // Actual resolved wheel-centre path, projected onto its own rolling plane.
   // Lateral sliding is not forward roll. This is a no-slip rolling visual
   // approximation; the existing solver does not expose longitudinal spin.
   const float d=(b.centre-a.centre).dot(tangent);
   const V oldUp=transportWheelUp(a,b);
   const float basis=atan2f(oldUp.dot(b.forward),oldUp.dot(b.up));
   const float increment=grounded?d/bikeWheelRadius:prior.wheelOmega[i]*dt;
   wheelOmega[i]=grounded?increment/dt:prior.wheelOmega[i];
   wheelPhase[i]=wrap(prior.wheelPhase[i]+increment+basis);
 }
}
inline V bikeWheelVertex(const Bike&b,V q,int part){
 const BikeWheelFrame f=bikeWheelFrame(b,part);
 const float y=q.y-.345f,z=q.z-(part==1?.676f:-.676f);
 const float c=cosf(b.wheelPhase[part-1]),s=sinf(b.wheelPhase[part-1]);
 const float width=part==1?b.tune.v[WIDTH_F]/100.f:b.tune.v[WIDTH_R]/110.f;
 return f.centre+f.axle*(q.x*width)+f.up*(y*c-z*s)+f.forward*(y*s+z*c);
}
// Static collision rings and non-wheel anchors deliberately keep old pose.

inline V posed(const Bike&b,V q,int part,float t,bool /*cop*/,bool spin){
  if(spin&&(part==1||part==2))return bikeWheelVertex(b,q,part);
  V axis=b.facing(),side=axis.side();float a=b.roll*.82f,slip=b.slip;
  V r=side*cosf(a)-Y*sinf(a),u=Y*cosf(a)+side*sinf(a);
  float grab=clamp((.62f-b.reach)*6.f)*clamp(b.reach*3.9f);
  float lean=b.crouch*.129f,impact=b.brace*.068f,stand=clamp(b.air*3.7f)*.115f;
  float slope=b.grounded?b.tilt:clamp(b.v.y*.036f,-.28f,.28f);
  float vertical=-mix(b.shock,b.fork,clamp(.5f+q.z/b.tune.wheel()));
  float wheelturn=b.steer*.45f*clamp(1-b.v.span()*.042f,.17f,1);
  {
    float x=q.x,y=q.y,z=q.z;
    if(part==1||part==2){
     x*=part==1?b.tune.v[WIDTH_F]/100.f:b.tune.v[WIDTH_R]/110.f;
     float axle=part==1?.676f:-.676f;
     float l=y-.345f,m=z-axle;
     if(spin){y=.345f+l*cosf(b.spin)-m*sinf(b.spin);z=axle+l*sinf(b.spin)+m*cosf(b.spin);}
     z+=(part==1?1:-1)*(.5f*b.tune.wheel()-.676f);
    }
    if(part>=4){
      float core=clamp((y-.8f)/.5f);
      z+=(b.tune.v[DISTRIB]-47)*.011f*core*(part==6?clamp((.4f-z)*4):1);
      if(part==5){
        float angle=b.look+slip*.125f*sinf(13*t);
        float d=z-.12f;z=.12f+d*cosf(angle)-x*sinf(angle);x=x*cosf(angle)+d*sinf(angle);
      }
      float motion=part==6?clamp((.394f-z)/.26f):1;
      float load=part==7?clamp((y-.3f)/.5f):part==8?0:1;
      x+=(b.shift+.20f*b.corner.lean)*core*motion-b.roll*.064f*core*(1-slip);
      z+=(lean+impact+b.acc*.003f)*core*motion;
      y+=(stand-impact*.96f-lean*.45f*core+.008f*sinf(t*3.4f))*motion*load;
      if(part==7||part==8){
        float dab=clamp(1-(y-.27f)/.45f)*b.balance;
        if(x<0){y-=.198f*dab;x-=.154f*dab;z+=.136f*dab;}
      }
      x+=grab*b.hand*.074f*core*motion;
      if(part==6&&x*b.hand>0){
        float out=grab*clamp((1.45f-y)*1.76f+.46f*(z-.04f));
        x+=out*b.hand*.424f;y+=out*.077f;z-=out*.22f;
      }
      if(part==6){y+=.024f*b.brace*sinf(29*t);z+=b.steer*x*(-.29f)*clamp((z-.16f)*4);}
    }
    if(part==1||part==3){
      float l=z-.447f;z=.447f+l*cosf(wheelturn)-x*sinf(wheelturn);x=x*cosf(wheelturn)+l*sinf(wheelturn);
    }
    if(part!=1&&part!=2){
      float fixed=part==3?clamp((y-.345f)/.52f):part==0?clamp((y-.34f)/.28f):1.f;
      y+=(vertical+b.tune.lift())*fixed;
      if(part<=3)z+=clamp(z/.676f,-1,1)*(.5f*b.tune.wheel()-.676f)*(1-fixed);
    }
    y+=.026f*slip*sinf(34*t)*clamp(y-.78f);
    return b.p+r*x+u*(y+z*slope)+axis*(z-y*slope);
  };

}

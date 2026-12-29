#pragma once
#include "render.hpp"
#include "luminar_moving.hpp"
#include "building_detail.hpp"
void Frame::terrain(const Game&g){
 traces=0;traceSum=0;
 const bool movingActive=useLuminar&&useLuminarMoving;
 teef_luminar::MovingField moving;
 if(movingActive){
   // Identical posed coordinates to Frame::avatar, including suspension, pitch
   // and lean. The player's legacy headlight did not have an emissive sprite.
   auto beam=teef_luminar::MovingEmitter::headlamp(g.r.p,g.r.facing());
   beam.source=posed(g.r,{0,.95f,.66f},0,t,false,false);
   moving.add(beam);
   if(g.mode==HOT)for(const auto& o:g.police){
     const float roll=o.roll*.82f,pulse=sinf(17*t);
     const V lateral=o.facing().side()*cosf(roll)-Y*sinf(roll);
     const V lightbar=posed(o,{0,1.08f,.397f},3,t,true,false);
     for(int side:{-1,1}){
       auto blue=teef_luminar::MovingEmitter::siren(o.p,t);
       blue.source=lightbar+lateral*(side*.29f);
       blue.strength=.12f+.80f*clamp(side*pulse*3.f);
       moving.add(blue);
     }
   }
 }
 const bool transportActive=useLuminar&&useLuminarTransport&&transport.prepare(w,rider);
 if(transportActive){
   teef_transport_scene::Blockers blockers;
   auto add=[&](V p,float radius,float height){
     if((p-rider).span()<29.f)blockers.add({p,radius,height});
   };
   // Live geometry is never baked into the transport graph. These occluding
   // volumes track the game actors; no shadow sprites or screen-space depth.
   if(g.fight.active){
     add(g.fight.p,.42f,1.75f);
     for(const auto& foe:g.fight.foes)add(foe.p,.38f,1.72f);
     add(g.r.p,.55f,1.1f);
   }else if(g.inBikeTransition()){
     add(rider,.42f,1.75f);add(g.r.p,.55f,1.1f);
   }else add(g.r.p,.65f,1.85f);
   if(g.mode==HOT)for(const auto& o:g.police)add(o.p,.65f,1.85f);
   for(const auto& m:g.marks)
     if((m.home-rider).span()<25.f)add(m.position(w,t),.35f,1.72f);
   for(size_t i=0;i<g.ambient.size;++i){
     const auto& a=g.ambient.data[i];
     if(a.person()&&(a.home-rider).span()<25.f)add(a.position(w,t,g.r.p),.34f,1.65f);
   }
   transport.evaluate(blockers);
 }
 int ex=int(eye.x/8)*8,ez=int(eye.z/8)*8;
 // Nested grids. Edge vertices interpolate the coarse neighbour's heights.
 auto point=[&](int x,int z,int step,int radius){
    float y=w.base(x,z);
    if(step<8&&(abs(x-ex)==radius||abs(z-ez)==radius)){
       int l=step*2,xx=x-x%l,zz=z-z%l;
       if(x!=xx)y=.5f*(w.base(xx,z)+w.base(xx+l,z));
       if(z!=zz)y=.5f*(w.base(x,zz)+w.base(x,zz+l));
    }
    V p={float(x),y,float(z)};int k=cell(x,z);float d=(eye-p).span();
    float ao=w.light[2*k]/255.f,lit=w.light[2*k+1]/255.f;
    // LUMINAR is a separate opt-in surface projection: static direct
    // light and its occlusion are recomposed without changing asset textures.
    // The old baked layer fades in at the sampled near-field boundary.
    V bounced{};
    if(useLuminar&&d<teef_luminar::StaticCache::nearRadius){
      teef_luminar::Light sample;
      if(luminar.query(w,float(x),float(z),sample)){
        const float overlap=clamp((teef_luminar::StaticCache::nearRadius-d)/10.f);
        lit=mix(lit,clamp(sample.direct()*(185.f/255.f)),overlap);
        const int m=w.mat(x,z);
        if(m==6||m==0||m==4||m==5){
          // Only the material response depends on the surface category. Incident light
          // and shadow stay the same on either side of a receiver material change.
          const V n=V{w.base(x-1.f,z)-w.base(x+1.f,z),2.f,w.base(x,z-1.f)-w.base(x,z+1.f)}.normal();
          const float gloss=teef_luminar::StaticCache::highlight(sample,(eye-p).normal(),n,m==6?.22f:.48f);
          bounced=V{.51f,.35f,.19f}*(clamp(gloss)*overlap*(m==6?.26f:.096f));
        }
      }
    }
    V base=V{.094,.139,.195}+V{.119,.151,.187}*ao;
    const V legacy=V{.73,.51,.286}*lit+bounced;
    V light=base+legacy;
    if(transportActive){
      const auto hit=transport.ground(float(x),float(z));
      if(hit.coverage>0){
        const V driven=hit.direct*.64f+hit.bounced*.64f;
        // Replace the old local direct/shine term, rather than adding a
        // second unoccluded copy of the lamp beneath the new transport.
        light=base+(legacy+(driven-legacy)*hit.coverage);
      }
    }
    V delta=p-rider;float f=delta.dot(facing),s=delta.dot(facing.side());
    if(d<57){
      if(movingActive)light=light+moving.evaluate(w,p,eye,w.mat(x,z))*clamp((57-d)/8.f);
      float head=clamp((f-.1f)*.63f)*clamp(1-f/34)*clamp(1.26f-fabsf(s)/(1.15f+max(0.f,f)*.385f));
      if(!movingActive)light=light+V{.87f,1.11f,1.23f}*(head*head*1.41f);
      light=light+V{.99f,.025f,.017f}*(clamp(1-fabsf(f+1.8f)*.36f)*clamp(1-fabsf(s)*.72f));
      light=light*(1-.77f*clamp(1-.23f*sq(f)-.73f*sq(s)));
      if(!movingActive&&g.mode==HOT)for(auto&o:g.police){
        float u=clamp(1-(p-o.p).span()*.078f);
        light=light+V{.04,.44,1.8}*(u*u*(.63f+.36f*sinf(18*t)));
      }
    }
    // Actual sparse reflected rays. Hit-test the live view's reflected
    // direction against the extruded world and sample the struck facade.
    int m=w.mat(x,z);
    if(d<66&&m!=2&&d>1&&d<56){
       V v=(p-eye).normal();v.y=fabsf(v.y)+.019f;V hit=p+Y*.24f;
       V refl{.016,.029,.044};
       for(int j=0;j<34;j++){
         hit=hit+v*(.86f+.07f*j);
         int h=cell(hit);float h0=w.height[h]*.01f;if(h0>hit.y)break;
         if(w.high[h]&&w.solid[h]==1&&h0+w.high[h]>hit.y){
           U px=texel(9,(hit.x+hit.z)*.066f,(hit.y-h0)*.08f,4);
           refl=pix(px)*.00175f;break;
         }
       }
       traces++;traceSum+=refl.x;
       light=light+refl*(m==6?2.f:1.f);
    }
    return Point{camera(p),float(x),float(z),light};
 };
 for(int step:{1,2,4,8}){
    int outer=step==1?24:step==2?56:step==4?128:352,inner=step==1?0:step==2?24:step==4?56:128;
    Point prev[100],line[100];bool valid[100]{},active[100]{};
    for(int z=ez-outer;z<=ez+outer;z+=step){
      int n=0;
      for(int x=ex-outer;x<=ex+outer;x+=step,n++){
        active[n]=false;
        if(x<0||z<0||x>=MW||z>=MH||max(abs(x-ex),abs(z-ez))<inner)continue;
        float along=(x-eye.x)*forward.x+(z-eye.z)*forward.z;
        if(along<-.12f-2*step||fabsf((x-eye.x)*right.x+(z-eye.z)*right.z)>along*.91f+3*step+2)continue;
        active[n]=true;line[n]=point(x,z,step,outer);
        if(n&&active[n-1]&&valid[n-1]&&valid[n]){
          tri(prev[n-1],line[n],line[n-1],GROUND,.219f);tri(prev[n-1],prev[n],line[n],GROUND,.219f);
        }
      }
      for(int j=0;j<n;j++){valid[j]=active[j];if(active[j])prev[j]=line[j];}
    }
 }
 luminarMovingStats=moving.stats;
}
void Frame::buildings(){
 for(auto&b:w.buildings){
   V mid=b.mid+Y*b.floor;float d=(mid-eye).span();
   if(d>b.radius+(b.type?720:370)||!visible(mid+Y*b.tall*.5f,b.radius+b.tall*.64f,740))continue;
#ifndef POLLO_PS4
   if(teef_blend::render(*this,b))continue;
#endif
   if(b.type==1){
    auto ring=[&](float a,float r,float y){return mid+V{cosf(a)*r,y,sinf(a)*r*1.136f};};
    for(int k=0;k<120;k++){
      float a=k*pi/60,c=(k+1)*pi/60;
      V s=ring(a,127,20);if(!visible(s,44,355))continue;
      auto panel=[&](float r,float y,float rr,float yy,V m,int id=13){
       face(ring(a,r,y),ring(c,r,y),ring(c,rr,yy),ring(a,rr,yy),m,id,.55f,1.f);
      };
      panel(117,19,116,-4,{.28f,.42f,.57f},8);
      panel(127,26,117,16,{.3f,.36f,.43f},4);
      panel(131,36,126,25,k%5?V{.67,.82,1}:V{.36,.46,.66},4);
      panel(131.5,37,131,35.8,{24,36,52});
      panel(133,39,131.4,37,{180,204,222});
      panel(134,41,91,37,{.6,.74,.88},4);
      panel(117.9,15.4,117.9,14.48,k%5?V{248,122,43}:V{124,39,41});
      pole(ring(a,132,37),ring(c,124,22),.29,{38,55,73});
      pole(ring(a,127,25),ring(c,132,37),.165,{43,56,78});
      pole(ring(a,125,22),ring(a,117,-2),.48,{63,76,84});
      if(k%5==0){
         V peak=ring(a+.13,128,54);
         pole(peak,ring(a,132,38),.57,{125,152,179});pole(peak,ring(a+.2618,132,38),.59,{89,99,115});
         pole(peak,ring(a+.13,93,37),.37,{117,130,159});
         V led=ring(a+.13f,128,50);
         pole(led,led+Y*3,1.34,{255,251,224});glow.push_back({led,16,{225,226,242}});
      }
    }
    continue;
   }
   if(b.type==4){
    auto coord=[&](float u){return mid+V{16*sinf(2*u)+4*cosf(3*u),59+53*cosf(u),15*cosf(u*3)};};
    pole(mid,mid+Y*85,2.31,{41,45,56});
    for(int i=0;i<154;i++){
      float v=i*2*pi/154,dv=2*pi/154;
      V a=coord(v),c=coord(v+dv),a1=a+dir(5*v)*4.6f,c1=c+dir(5*(v+dv))*4.6f;
      pole(a,c,1.08,{209,31,30});pole(a1,c1,.67,{160,15,12});pole(a,c1,.28,{255,68,38});pole(a1,c,.22,{152,37,25});
      pole(mid+dir(v*9)*8+Y*(12*v),mid+dir((v+dv)*9)*8+Y*(12*(v+dv)),.48,{88,99,108});
      if(i%10==0)glow.push_back({a,8,{96,8,5}});
    }
    for(int k=0;k<3;k++)box(mid+Y*(77+3*k),{10,0,0},Y*1.33,{0,0,8},k==1?V{62,62,77}:V{212,98,46});
    continue;
   }
   if(b.type==2||b.type==3){
     V base=b.type==2?V{1135,b.floor,746}:V{1489,b.floor,1875};
     float angle=b.type==2?.35f:-.71f;
     auto v=[&](float u,float rad,float h){return base+dir(angle)*(rad*cosf(u)*(b.type==2?75:51))+dir(angle).side()*(rad*sinf(u)*(b.type==2?66:76))+Y*(h+rad*rad*6.7f*cosf(u*2));};
     for(int k=0;k<64;k++){
       float a=k*pi/32,l=a+pi/32;
       face(v(a,1,17),v(l,1,17),v(l,.98f,-8),v(a,.98f,-8),{.38,.54,.67},8,.43,1.6);
       face(v(a,1.1,23),v(l,1.1,23),v(l,1,16),v(a,1,16),b.type==2?V{122,73,42}:V{115,149,175});
       pole(v(a,1,17),v(a,1,-3),.35,{42,53,66});pole(v(a,1.077,21),v(l,1.077,21),.16,{242,172,98});
       for(int j=0;j<7;j++){
        float r=1.1*j/7,r2=r+1.1/7;
        face(v(a,r,23),v(l,r,23),v(l,r2,23),v(a,r2,23),{65,86,111},authored(15));
       }
     }
     continue;
   }
   V lift=Y*b.tall,roof=mid+lift;float h=b.tall;int id=8+(b.type==5?2:int(b.id%3));
   for(int j=1;j<int(b.edge.size());j++){
     V a=b.edge[j-1]+Y*b.floor,l=b.edge[j]+Y*b.floor;
     float len=(l-a).span();if(len<.12f||!visible((a+l+lift)*.5f,h*.65f+len*.61f+5,300))continue;
     V along=(l-a)/len,n=along.side();if(n.dot(eye-a)<0)n=n*(-1);
     float illum=.215+.14*fabsf(n.x)+rng(b.id)*.08;
     V col=V{.67,.82,1.04}*illum;
     if(useLuminar&&useLuminarTransport){
       const auto hit=transport.facade((a+l)*.5f+Y*min(2.f,h*.5f),n);
       col=col+(hit.direct+hit.bounced)*(.26f*hit.coverage);
     }
     wallFace(a+lift,l+lift,l-Y*4,a-Y*4,col,id,len/14.f,(h+4)/13,.082);
     face(a+lift,l+lift,roof,roof,{23,29,34},authored(15),len*.19f,1.8f);
     if(d>b.radius+114)continue;
     pole(a+lift,l+lift,.26,{36,41,52});
     V out=n*.28f;
     for(int k=0;k<h/3.36f&&k<23;k++){
       V shift=lift-Y*(k*3.36f)+out;pole(a+shift,l+shift,.074,{37,46,55});
       if(k%3==0&&id==10&&len>4)face(a+shift,l+shift,l+shift+out*3,a+shift+out*3,{59,70,83},authored(34));
     }
     if(len<2||d>b.radius+68)continue;
     for(float s=0;s<len;s+=4.2f){
        V p=a+along*s+out;
        box(p+Y*(h*.5f),along*.13f,Y*(h*.55f+1),out*.56f,{64,72,88},authored(16));
     }
     if(len>6){
       V a0=a+out+Y*4,b0=l+out+Y*4;face(a0,b0,b0+out*5,a0+out*5,{43,50,63},authored(35));
       if(b.id%3!=1)pole(a0+out*5,b0+out*5,.066f,b.id%2?V{255,152,64}:V{102,185,248});
     }
   }
 }
}
void Frame::props(){
  int x1=max(0,int(eye.x/32)-8),x2=min(MW/32-1,int(eye.x/32)+8),z1=max(0,int(eye.z/32)-8),z2=min(MH/32-1,int(eye.z/32)+8);
  for(int iz=z1;iz<=z2;iz++)for(int ix=x1;ix<=x2;ix++)for(int j:w.bins[iz*(MW/32)+ix]){
    Prop o=w.props[j];V p=w.ground(o.pos());float d=(p-eye).span();if(!visible(p+Y*(o.h*.47f),o.h+1,o.k==0?210:175))continue;
    V f=dir(o.angle),r=f.side(),hi=p+Y*o.h;
    if(o.k==0){
       float width=o.h*(.34f+.17f*rng(j));
       V a=right*width;
       face(hi-a,hi+a,p+a,p-a,{.32,.405,.53},11,.999,.999,.13f);
       if(d<45){
         a=f*width;face(hi-a,hi+a,p+a,p-a,{.27,.32,.45},11,.998,.998,.13f);
         pole(p,p+Y*o.h*.43,.14,useExtra?V{.21f,.23f,.25f}:V{26,27,30},authored(7));
       }
    }else if(o.k==1){
       V q=hi+f*.7f;
       furniturePole(1,teef_furniture::Role::LampMast,p,hi,.071,{23,30,37},authored(16));furniturePole(1,teef_furniture::Role::LampArm,hi,q,.08,{93,99,106},authored(21));
       if(d<55){furniturePole(1,teef_furniture::Role::LampBase,p,p+Y*1.25f,.147,{31,35,43});furniturePole(1,teef_furniture::Role::LampHousing,hi,q,.126,{41,49,62});furniturePole(1,teef_furniture::Role::LampDiffuser,hi-Y*.11f,q-Y*.11f,.055,{255,244,208},authored(33));}
       glow.push_back({q-Y*.12f,4.3,{255,178,95}});
    }else if(o.k==2&&d<83){
       furnitureBox(2,teef_furniture::Role::BenchWood,p+Y*.54,f*.93,Y*.07,r*.32,{133,89,57},authored(17));
       for(int k:{-1,1})furnitureBox(2,teef_furniture::Role::BenchLeg,p+Y*.28f+f*(.69*k),f*.05,Y*.3,r*.20,{48,57,68});
       furnitureBox(2,teef_furniture::Role::BenchWood,p+Y*.81+r*.282f,f*.94,Y*.175,r*.044,{121,75,50},authored(17));
    }else if(o.k==3||o.k==6){
       furniturePole(o.k,o.k==3?teef_furniture::Role::PostBody:teef_furniture::Role::ConeBody,p,hi,o.k==3?.111f:.148f,o.k==3?V{42,51,62}:V{232,76,20},authored(o.k==3?16:30));
       furniturePole(o.k,o.k==3?teef_furniture::Role::PostBand:teef_furniture::Role::ConeBand,hi-Y*.24f,hi-Y*.11f,.128,{230,193,130});
    }else if(o.k==4){
       V a=p-f*1.69f,b=p+f*1.69f;
       for(int k=1;k<4;k++)furniturePole(4,teef_furniture::Role::RailTube,a+Y*(k*.37f),b+Y*(k*.37f),.047,{86,111,134},authored(37));
       furniturePole(4,teef_furniture::Role::RailUpright,a,a+Y*1.16f,.061,{48,58,67});
    }else if(o.k==5){
       auto pt=[&](float a,float s){V q=p+f*a+r*s;return w.ground(q)+Y*(.042+o.h*sq((a+3.25)/6.5));};
       for(int k=0;k<12;k++){
         float a=-3.25f+6.5f*k/12,b=a+6.5f/12;
         V x=pt(a,-2.35f),y=pt(a,2.35f),xx=pt(b,-2.35f),yy=pt(b,2.35f);
         furnitureFace(5,teef_furniture::Role::RampDeck,x,y,yy,xx,useExtra?V{121,111,101}:V{.65f,.6f,.55f},authored(28,4),1,.17f);
         furniturePole(5,teef_furniture::Role::RampEdge,x,xx,.076,{251,136,44});furniturePole(5,teef_furniture::Role::RampEdge,y,yy,.076,{251,136,44});
         if(k%3==1)for(int sign:{-1,1})furniturePole(5,teef_furniture::Role::RampBrace,pt(a,sign*1.34f)+Y*.037f,pt(b,0)+Y*.037f,.084,{238,204,140});
       }
       V a=pt(3.25,-2.35),b=pt(3.25,2.35);furnitureFace(5,teef_furniture::Role::RampEnd,a,b,w.ground(b),w.ground(a),{70,74,75},authored(18));
    }
  }
}
void Frame::garages(){
 for(auto s:bays){
   V p=w.ground(s.centre()),f=dir(s.yaw),r=f.side();
   if(!visible(p+Y*1.6f,5,200))continue;
   V swatch[]={{27,33,48},{52,53,69},{163,110,255},{111,74,203},{187,230,255}};
   workshop(p,s.yaw,[&](V q,V x,V y,V z,int kind){
     const int surface[]={18,38,30,16,33};
     box(q,x,y,z,swatch[kind]*(kind==2||kind==4?1.62f:1.f),authored(surface[kind]));
   });
   for(float i:{-1.f,1.f}){
      for(int j=0;j<8;j++){
        V a=p+r*(i*2.42f)+Y*(.08f+j*.14f)-f*.24f;
        box(a,r*.306f,Y*.009f,f*.014f,{15,18,24});
        box(a+Y*.035f,r*.112f,Y*.012f,f*.035f,{144,158,176});
      }
      for(float z:{-1.2f,.3f,1.4f}){
         V a=p+f*z+r*(i*2.74f);
         pole(a,a+Y*2.87f,.037f,{137,101,212});
      }
      V a=p+f*2.16f+r*(i*2.8f);
      glow.push_back({a+Y*2.91f,2.4f,{121,55,244}});
      glow.push_back({a+Y*.34f,2.32f,{79,52,202}});
      V v=p+r*(i*1.89f)+Y*1.5f-f*1.63f;
      for(int k=0;k<20;k++){
        float a=k*pi/10,c=a+pi/10;
        pole(v+(Y*cosf(a)+r*sinf(a))*.405f,v+(Y*cosf(c)+r*sinf(c))*.405f,.087f,{8,10,14});
      }
   }
   // Angled violet stripes and workbench.
   for(int i=-2;i<=2;i++){
     V a=p+Y*3.09f+f*2.09f+r*(i*.31f);
     pole(a,a+Y*.37f+r*.21f,.069f,{200,172,255});
   }
   for(int i=0;i<9;i++){
     V x=p-f*1.47f+Y*(1.5f+.079f*sinf(i))+r*((i-4)*.208f);
     pole(x,x+Y*(.28f+.19f*rng(i)),.028f,{133,151,176});
   }
   for(int n:{-1,1}){
     V a=w.ground(p+r*(n*2.14f)+f*2.21f)+Y*.04f;
     for(int j=1;j<=10;j++){
       V b=w.ground(p+r*(n*2.14f)+f*(2.21f+j*.45f))+Y*.04f;
       pole(a,b,.053f,{161,114,254});a=b;
     }
   }
 }
}

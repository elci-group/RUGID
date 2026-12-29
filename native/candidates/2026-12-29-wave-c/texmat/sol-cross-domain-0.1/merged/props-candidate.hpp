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

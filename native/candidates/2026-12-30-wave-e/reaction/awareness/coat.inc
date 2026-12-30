 void cloth(const Pose&p){
 const int fabric=Frame::DIESEL_FIRST+2; V rt=p.right,fw=p.forward,mid=(teef_human::jacketArm[0][0]+teef_human::jacketArm[1][0])*.5f;V soot{50,57,56},gold{150,116,75},yellow{222,218,83},silver{213,219,200};
 // Ringed bell sleeves follow the same resolved shoulder/elbow/wrist chain used by the hand witnesses.
 auto tube=[&](V a,V b,float r0,float r1,bool sleeve,int n){
 V axis=(b-a).normal(),u=cross(axis,fw);if(u.length()<.01f)u=cross(axis,rt);u=u.normal();V v=cross(axis,u);float L=(a-b).length();
 float y[]={0,.09f,.17f,.37f,.46f,.50f,.58f,.62f,.70f,.77f,.89f,1};
 auto point=[&](int k,int j){float h=y[k],ang=2*pi*j/n,r=(r0+(r1-r0)*h)*(1+.040f*cosf(3*ang+h*7)+.025f*cosf(5*ang-.45f))*(k==2?.94f:k==9?1.04f:1.f);return a+(b-a)*h+(u*cosf(ang)+v*sinf(ang)*.92f)*r;};
 for(int k=0;k<11;k++)for(int j=0;j<n;j++){V colour=(k==4||k==6)?yellow:k==5?silver:k>=10?soot:sleeve?gold:soot;float shade=.75f+.20f*cosf(2*pi*j/n-.6f);f->face(point(k,j),point(k,j+1),point(k+1,j+1),point(k+1,j),colour*shade,fabric);}
 };
 for(int k=0;k<2;k++){auto A=teef_human::jacketArm[k];V e=(A[2]-A[1]).normal();tube(A[0]+(A[0]-A[1])*.09f,A[1],.083f,.069f,true,18);tube(A[1]-(A[2]-A[1])*.03f,A[2]+e*.012f,.071f,.058f,true,18);auto leg=teef_human::kneeActual[k];tube(leg.m+(leg.e-leg.m)*.15f,leg.e-Y*.013f,.083f,.074f,false,18);}
 V low=p.pelvis-Y*.17f;low.x=(p.pelvis.x+mid.x)*.5f;low.z=(p.pelvis.z+mid.z)*.5f;
 struct Row{float h,x,z;V c;};Row q[]={{0,.208f,.145f,soot},{.035f,.211f,.150f,gold},{.14f,.210f,.151f,yellow},{.155f,.211f,.151f,silver},{.193f,.210f,.151f,yellow},{.205f,.210f,.150f,gold},{.40f,.195f,.146f,gold},{.64f,.211f,.150f,yellow},{.651f,.212f,.151f,silver},{.69f,.212f,.151f,yellow},{.705f,.209f,.15f,gold},{.84f,.215f,.143f,gold},{.98f,.195f,.106f,gold},{1.018f,.115f,.094f,soot},{1.085f,.108f,.088f,soot}};
 auto surf=[&](int k,float a){auto &r=q[k];V c=low+(mid-low)*r.h;float fold=1+.019f*cosf(9*a+.7f*r.h)+.014f*cosf(5*a+3*r.h);return c+rt*(r.x*cosf(a)*fold)+fw*(r.z*sinf(a)*fold);};
 for(int i=0;i<14;i++)for(int j=0;j<32;j++){float aa=j*2*pi/32,ab=(j+1)*2*pi/32;f->face(surf(i,aa),surf(i,ab),surf(i+1,ab),surf(i+1,aa),q[i].c*(.81f+.16f*cosf(aa-.4f)),fabric);}
 for(int j=0;j<2;j++){float sign=j?1.f:-1.f;V loc=low+(mid-low)*.38f+rt*(sign*.107f)+fw*.135f;f->box(loc,rt*.055f,Y*.061f,fw*.010f,gold*.82f,fabric);f->box(loc+Y*.048f+fw*.008f,rt*.057f,Y*.013f,fw*.010f,soot*.90f,fabric);}
 V zipA=low+fw*.153f+Y*.025f,zipB=mid+fw*.112f;rod(zipA,zipB,.007f,soot,fabric,7);
 }

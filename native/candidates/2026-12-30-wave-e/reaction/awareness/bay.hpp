#pragma once
struct Screen{
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});uint64_t rays=0,samples=0,human=0;using Pose=teef_char::BodyPose;int solid=Frame::SOLID,steel=Frame::DIESEL_FIRST+1,floorTex=Frame::DIESEL_FIRST;
 Screen(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void block(V c,V h,V col,int tex=-1){f->box(c,{h.x,0,0},{0,h.y,0},{0,0,h.z},col,tex<0?steel:tex);}
 void rod(V a,V b,float r,V col,int tex=-1,int n=10){V ax=(b-a).normal(),u=cross(ax,fabsf(ax.y)<.85f?Y:V{1,0,0}).normal(),v=cross(ax,u);for(int j=0;j<n;j++){float t=2*pi*j/n,g=2*pi*(j+1)/n;V l=(u*cosf(t)+v*sinf(t))*r,h=(u*cosf(g)+v*sinf(g))*r;f->face(a+l,b+l,b+h,a+h,col*(.72f+.23f*(.5f+.5f*cosf(t-.75f))),tex<0?steel:tex);}}
#include "coat.inc"
 void helmet(const Pose&p,V head){V rt=p.right,fw=p.forward;V c=head-fw*.070f+Y*.026f;
 struct R{float y,x,z,offset;V col;};std::array<R,10> ring={{{-.004f,.170f,.177f,-.018f,{98,73,29}},{.001f,.174f,.185f,-.018f,{231,173,46}},{.015f,.166f,.179f,-.013f,{250,194,54}},{.027f,.136f,.152f,-.006f,{183,120,23}},{.043f,.140f,.149f,-.009f,{243,190,62}},{.060f,.138f,.141f,-.010f,{239,188,64}},{.093f,.122f,.131f,-.010f,{236,174,48}},{.125f,.095f,.105f,-.011f,{241,188,66}},{.148f,.056f,.060f,-.012f,{249,203,86}},{.156f,.001f,.001f,-.010f,{244,196,77}}}};
 for(int i=0;i<9;i++)for(int j=0;j<24;j++){auto q=[&](int l,int n){float a=n*2*pi/24;auto k=ring[l];return c+rt*(k.x*cosf(a))+Y*(k.y-.015f*std::max(0.f,-sinf(a))*(i<3))+fw*(k.z*sinf(a)+k.offset);};V col=ring[i].col;if(i==4&&j%8<5)col={233,235,196};f->face(q(i,j),q(i,j+1),q(i+1,j+1),q(i+1,j),col*(.74f+.22f*(.5f+.5f*cosf(j*2*pi/24-.7f))),steel);}
 for(int k:{-1,1}){V m=c+rt*(k*.115f)-fw*.045f-Y*.043f;f->box(m,rt*.018f,Y*.070f,fw*.052f,{67,60,45},steel);}V lamp=c+fw*.142f+Y*.044f;f->box(lamp,rt*.046f,Y*.027f,fw*.013f,{51,48,42},steel);f->box(lamp+fw*.014f,rt*.032f,Y*.014f,fw*.003f,{237,227,188},solid);
 }
 void paint(const Pose&p,V head,Piece* a,int t,int phase,float gate,std::vector<unsigned char>&dst,BayGame& game,int active,int aborting){
 auto &s=a[0].geom;float cz=s.start.z,cy=s.start.y-s.half.y,cx=(s.start.x+s.dest.x)*.5f;float time=t/60.f;
 f->tris.clear();for(auto&b:f->bins)b.clear();f->image.assign(1280*720,pack({36,41,42}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&b:f->humanSamples)b.fill(0);for(auto&b:f->humanLayerReads)b.fill(0);
 bool tight=phase>=1&&phase<=8;V look,eye;float focus=900;
 if(t<100||gate>0){look={-.13f,1.29f,.30f};eye={2.28f,1.68f,-1.70f};focus=875;}
 else if(tight){look={-.04f,1.14f,.30f};eye={1.18f,1.52f,1.17f};focus=620;}
 else{look={.02f,1.11f,.42f};eye={2.30f,1.51f,.74f};focus=880;}
 f->eye=eye;f->forward=(look-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=focus;f->cy=354;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=10.f;f->regionalLights={{{1.2f,2.50f,-.7f},4.6f},{{-1.7f,1.75f,1.6f},2.4f}};f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=floorTex;f->meshLight.begin();
 V grey{96,106,112},dark{43,50,51},mint{113,155,150},copper{150,102,66},ivory{205,201,174},gold{190,145,57};
 // Dock hall: formed concrete panels, steel stanchions and overhead I beams, rivets, cable ladder, insulated runs.
 for(int z=-4;z<6;z++)for(int x=-4;x<4;x++){float c=((x*7+z*3)&7)*.007f+.87f;block({x+.5f,-.030f,z+.5f},{.497f,.027f,.497f},V{109,112,110}*c,floorTex);}
 for(float x:{-2.35f,2.75f})for(float z=-3.6f;z<5;z+=.60f){if(x<0&&z>-.72f&&z<1.31f)continue;block({x,1.52f,z},{.09f,1.52f,.296f},grey*.74f,floorTex);block({x+(x<0?.092f:-.092f),.50f,z},{.012f,.47f,.291f},V{73,93,88},steel);}
 for(float z:{-3.50f,3.95f}){for(float x=-2.2f;x<2.8f;x+=.57f)block({x,1.53f,z},{.282f,1.53f,.06f},grey*.72f,floorTex);}
 for(float z=-3.2f;z<4.8f;z+=1.78f){for(float x:{-2.17f,2.53f}){block({x,1.48f,z},{.073f,1.48f,.06f},dark);block({x,1.48f,z+.062f},{.102f,1.48f,.012f},mint*.55f);for(float y:{.22f,1.65f,2.71f})block({x+(x<0?.082f:-.082f),y,z},{.018f,.035f,.09f},grey);}block({.15f,2.96f,z},{2.43f,.084f,.052f},dark);block({.15f,2.87f,z},{2.44f,.015f,.095f},grey);block({-.8f,2.80f,z+.07f},{.49f,.032f,.082f},{72,74,69});block({-.8f,2.761f,z+.07f},{.47f,.008f,.068f},{239,226,188},solid);}
 for(float y:{1.65f,1.88f,2.33f}){rod({-1.98f,y,-3.4f},{-1.98f,y,3.82f},y>2?.065f:.035f,y>2?copper:mint);for(float z=-3;z<3.9f;z+=.7f)rod({-1.98f,y,z},{-1.98f,y,z+.028f},y>2?.074f:.044f,ivory);}
 for(int i=0;i<19;i++){float z=-2.8f+i*.34f;block({-1.57f,2.60f,z},{.18f,.011f,.016f},dark);}for(float x:{-1.76f,-1.37f})block({x,2.62f,.20f},{.016f,.043f,3.13f},grey);
 // Trapped bay's external lifting shutter with actual vertical displacement and contrasting rescue light.
 for(int k=0;k<15;k++)block({-2.021f,.077f+.150f*k+gate*2.26f,.28f},{.053f,.073f,.71f},V{97,112,111}*(.82f+.10f*(k%2)),steel);
 for(float z:{-.47f,1.02f})block({-1.965f,1.13f,z},{.11f,1.13f,.041f},dark);block({-2.025f,2.32f,.28f},{.15f,.11f,.81f},mint);
 block({-1.865f,2.33f,.27f},{.024f,.043f,.15f},gate>0?V{82,233,147}:V{243,159,79},solid);
 // A lit external lift arrives from below; it remains behind the real wall opening.
 float lift=2.65f*(1-gate);
 block({-2.95f,-.075f-lift,.30f},{.79f,.085f,.74f},mint);block({-3.54f,1.05f-lift,.30f},{.043f,1.04f,.72f},V{120,144,129});
 for(float z:{-.36f,1.0f}){rod({-3.46f,.05f-lift,z},{-3.46f,1.57f-lift,z},.027f,gold);rod({-3.42f,1.52f-lift,z},{-2.47f,1.52f-lift,z},.020f,gold);}
 block({-3.43f,1.53f-lift,.30f},{.056f,.08f,.260f},dark);block({-3.368f,1.53f-lift,.30f},{.014f,.036f,.192f},V{122,220,171},solid);
 // Catch tray and short twin belt, with rollers and a low open collection hopper.
 block({cx,cy-.025f,cz},{.32f,.025f,.155f},{105,105,93},steel);for(float dx:{-.29f,.29f}){block({cx+dx,cy*.5f,cz+.12f},{.024f,cy*.5f,.024f},dark);block({cx+dx,cy-.07f,cz+.26f},{.018f,.069f,.435f},mint);}
 for(int k=0;k<11;k++){float z=cz+.10f+k*.05f;rod({cx-.29f,cy-.022f,z},{cx+.29f,cy-.022f,z},.021f,k%2?grey:dark,steel,8);}
 for(float dx:{-.32f,.32f}){block({cx+dx,.30f,cz+.98f},{.025f,.30f,.32f},mint*.75f);block({cx+dx,.59f,cz+.98f},{.033f,.017f,.32f},ivory);}
 block({cx,.27f,cz+1.33f},{.34f,.27f,.022f},mint*.75f);block({cx,.046f,cz+.98f},{.32f,.045f,.32f},dark);
 // Suspended chute mouths are above the emitted objects, with isolation ribs/side gussets.
 for(float dx:{-.28f,.28f}){block({cx+dx,2.75f,cz},{.036f,.22f,.19f},dark);for(int n=0;n<3;n++)block({cx+dx,2.64f+n*.11f,cz},{.044f,.011f,.20f},gold);}
 block({cx,2.99f,cz},{.32f,.06f,.21f},dark);
 // BayGame telemetry panel and cassette sockets. This is a fictional
 // one-use puzzle control, not a representation of a firefighting control.
 V key=a[2].geom.start;float ky=key.y-a[2].geom.half.y;
 block({key.x+.19f,ky-.022f,key.z},{.33f,.022f,.100f},{66,76,78},steel);
 for(int k:{-1,1}){V slot=key+V{.045f*k,-.078f,0};block(slot,{.021f,.005f,.091f},k>0?V{39,156,180}:V{132,98,186},solid);}
 block({key.x,ky-.175f,key.z-.075f},{.027f,.153f,.020f},{77,84,83},steel);
 // Distinct machine states, each separately displayed on a wall panel.
 block({-1.805f,1.52f,1.34f},{.082f,.40f,.32f},{44,55,61},steel);
 for(int k=0;k<3;k++){float yy=1.80f-k*.23f;V col=k==0?(game.field?V{46,221,176}:game.isLive(2,t)?V{241,115,61}:V{96,104,114}):k==1?(game.auxFilled?V{46,221,176}:game.isLive(3,t)?V{203,104,214}:V{96,104,114}):(game.window?V{45,215,149}:V{196,92,54});
  block({-1.713f,yy,1.34f},{.012f,.075f,.26f},col,solid);for(int n=0;n<4;n++)block({-1.699f,yy,1.15f+.10f*n},{.003f,.036f,.025f},col*.45f,solid);}
 V keyActual=a[2].centre;V kc=game.keyDest==2?V{52,153,192}:game.keyDest==3?V{151,101,202}:V{53,112,137};block(keyActual,a[2].geom.half,kc,steel);block(keyActual+Y*.079f,{.085f,.004f,.082f},{191,211,214},steel);for(int n=0;n<3;n++)block(keyActual+V{0,.084f,.044f-.035f*n},{.066f,.002f,.009f},kc,solid);
 // Stripe along functional exclusion margin, not a trigger or control pad.
 for(float z=-1.7f;z<2.5f;z+=.28f)for(float x:{-.78f,.86f})block({x,.0002f,z},{.024f,.0002f,.087f},gold,solid);
 for(int i=0;i<2;i++){auto &b=a[i];if(b.state==Queued)continue;V m=b.centre;float u=.6f+.24f*sinf(time*11.f+i);bool hot=b.state!=Caught;
   V ear=hot?V{235,105,36}:V{111,92,68};
   // Split vent cartridge. Opposing metal cheeks bound the physical grip; the
   // visible web, return flanges and broken vent ribs sit inside that box.
   for(int sg:{-1,1})block(m+V{sg*.116f,0,0},{.009f,.101f,.112f},{82,76,63},steel);
   block(m+V{0,-.087f,0},{.119f,.014f,.107f},{73,64,54},steel);
   block(m+V{0,.076f,.017f},{.116f,.010f,.090f},hot?V{192,71,26}:V{97,84,70},steel);
   for(int row=0;row<3;row++)for(int n=0;n<5;n++){float fx=(n-2)*.044f;V l=m+V{fx-.018f,-.054f+row*.045f,-.096f},r=m+V{fx+.015f,-.036f+row*.045f,-.090f};rod(l,r,.006f,(n+row)%2?ear:V{127,93,62},steel,5);}
   if(hot){for(int k=0;k<6;k++){float ph=2*pi*k/6;float spark=.5f+.5f*sinf(time*11+ph*1.7f);
    V foot=m+V{.047f*cosf(ph),.10f,.048f*sinf(ph)};float H=.065f+.093f*spark;
    V bend=V{.014f*sinf(time*6+ph),0,.017f*cosf(time*7+ph)};
    for(int q=0;q<6;q++){float a0=q*pi/3,a1=(q+1)*pi/3;V d0{cosf(a0),0,sinf(a0)},d1{cosf(a1),0,sinf(a1)};
     f->face(foot+d0*.014f,foot+d1*.014f,foot+Y*(.32f*H)+bend*.23f+d1*.018f,foot+Y*(.32f*H)+bend*.23f+d0*.018f,{234,137+spark*42,42},solid);
     f->face(foot+Y*(.32f*H)+bend*.23f+d0*.018f,foot+Y*(.32f*H)+bend*.23f+d1*.018f,foot+Y*H+bend,foot+Y*H+bend,{209,76+spark*25,34},solid);}}}
   for(int k=0;k<5;k++){float dx=(k-2)*.042f;block(m+V{dx,.083f,0},{.014f,.0173f,.1114f},(k%2?ear:V{137,100,65})*(.72f+u*.24f),steel);block(m+V{dx,0,-.1113f},{.011f,.072f,.0008f},ear*.73f,steel);}
   if(hot){for(int q=0;q<5;q++){float v=std::fmod(time*(1.33f+.13f*q)+q*.179f,1.f);V pt=m+V{.061f*sinf(q*7.f+v*2),.115f+.21f*v,.058f*cosf(q*3+v)};float r=.0031f*(1-v*.65f);block(pt,{r,r*2,r},V{236,149,54}*(1.f-.32f*v),solid);}}
 }
 teef_human::draw(*f,p,8,true);cloth(p);helmet(p,head);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake({.82f,2.52f,-.84f},6.5f,-3,-3,6.4f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;f->raster();samples+=f->texmatPixels();for(auto&b:f->humanSamples)for(auto n:b)human+=n;
 for(size_t k=0;k<f->image.size();k++){auto v=f->image[k];dst[k*3]=v;dst[k*3+1]=v>>8;dst[k*3+2]=v>>16;}
 }
};

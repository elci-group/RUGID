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
 void paint(const Pose&p,V head,SceneState&w,int tick,int stage,int route,std::vector<unsigned char>&dst){
 auto&b=w.token;auto&s=b.geom;float cy=s.start.y-s.half.y;float cz=s.start.z;float cx=w.bench;
 f->tris.clear();for(auto&x:f->bins)x.clear();f->image.assign(1280*720,pack({38,45,56}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&bb:f->humanSamples)bb.fill(0);for(auto&bb:f->humanLayerReads)bb.fill(0);
 V look,eye;float focus=870;
 if(stage>=1&&stage<=8&&route==Engage){look=p.root+V{0,1.08f,.30f};eye=look+V{1.48f,.38f,1.02f};focus=735;}
 else if(fabsf(p.root.z)<.20f){look=p.root+V{0,1.17f,.60f};eye=look+V{2.35f,.67f,-1.95f};}
 else{look=p.root+V{0,.94f,.66f};eye=look+V{p.root.z>2.2f?(route==Engage?-.55f:.65f):2.10f,1.18f,-2.45f};focus=880;}
 f->eye=eye;f->forward=(look-eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=focus;f->cy=352;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=11.f;
 f->regionalLights={{{-.9f,2.70f,1.0f},5.5f},{{1.5f,2.6f,4.f},5.f},{{-.6f,2.45f,p.root.z+1.f},3.f}};f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=floorTex;f->meshLight.begin();
 V dark{43,52,60},steelCol{104,118,119},mint{72,135,128},gold{201,150,49},blue{66,115,158},white{234,227,202};
 // Larger fictional training hall, maintenance alcove and alternate egress aisle.
 for(int z=-3;z<9;z++)for(int x=-3;x<3;x++){float c=.86f+.025f*((x*13+z*5)&3);block({x+.5f,-.027f,z+.5f},{.497f,.026f,.497f},V{106,115,120}*c,floorTex);}
 for(float x:{-2.9f,2.9f})for(float z=-2.5f;z<8.4f;z+=.62f){if(x>0&&z>p.root.z-3.1f&&z<p.root.z+1.6f)continue;block({x,1.62f,z},{.065f,1.62f,.30f},steelCol*.67f,floorTex);block({x+(x<0?.068f:-.068f),.52f,z},{.008f,.51f,.297f},mint*.59f,steel);}
 for(float z=-2.0f;z<8.6f;z+=2.1f){for(float x:{-2.70f,2.70f}){block({x,1.52f,z},{.084f,1.52f,.07f},dark);block({x,1.52f,z+.075f},{.12f,1.52f,.012f},mint);}block({0,3.02f,z},{2.72f,.066f,.07f},dark);block({0,2.93f,z},{2.7f,.018f,.108f},steelCol);for(float x:{-.9f,1.15f}){block({x,2.91f,z+.26f},{.53f,.026f,.08f},dark);block({x,2.875f,z+.26f},{.50f,.006f,.07f},white,solid);}}
 for(float y:{1.75f,2.05f,2.48f}){rod({-2.47f,y,-2.0f},{-2.47f,y,8.3f},y>2?.063f:.036f,y>2?gold:mint);for(float z=-1.9f;z<8.4f;z+=.84f)rod({-2.47f,y,z},{-2.47f,y,z+.03f},y>2?.077f:.043f,white);}
 // The motor rack stays supported while the cube remains physically present.
 V tray{cx,cy-.025f,cz};block(tray,{.36f,.025f,.20f},steelCol);for(float x:{cx-.29f,cx+.29f})block({x,cy*.5f,cz},{.035f,cy*.5f,.034f},dark);
 for(int j=0;j<14;j++){float x=-1.92f+j*.15f;block({x,.15f,cz-.20f},{.066f,.022f,.03f},gold*.75f);}
 for(float z:{cz-.16f,cz+.16f})rod({-1.9f,.11f,z},{.38f,.11f,z},.027f,steelCol,steel,8);
 V socket=s.dest+V{cx,-s.half.y-.001f,0};f->face(socket-V{.13f,0,.12f},socket+V{.13f,0,-.12f},socket+V{.13f,0,.12f},socket+V{-.13f,0,.12f},w.controlSet?V{78,225,157}:blue,solid);
 if(b.state!=Queued){V C=b.centre;block(C,s.half*.97f,w.controlSet?V{62,151,169}:V{153,90,46},steel);for(int n=0;n<6;n++){float x=(n-2.5f)*.037f;block(C+V{x,.098f,0},{.012f,.005f,.104f},w.controlSet?mint:gold,steel);}for(int k:{-1,1})block(C+V{k*.121f,0,0},{.004f,.089f,.099f},w.controlSet?blue:dark,steel);}
 // An explicitly fictional luminous game hazard beacon. Its state affects
 // game score, never calibrated physical heat or damage.
 block({-.80f,1.85f,.77f},{.17f,.32f,.13f},dark);V hue=w.controlSet?V{49,194,147}:V{238,115,53};
 for(int j=0;j<3;j++){float h=1.67f+j*.18f;block({-.80f,h,.625f},{.135f,.058f,.012f},hue*(.83f+.15f*sinf(tick*.10f+j)),solid);}
 // Distinct gates with mechanical vertical clearance and floor stripes.
 auto gate=[&](Gate G,bool active,V colour){
  for(float sign:{-1.f,1.f}){float x=G.x+sign*(G.half+.08f);block({x,1.25f,G.z},{.07f,1.25f,.095f},dark);block({x,1.15f,G.z-.102f},{.065f,1.12f,.014f},colour*.65f);}
  block({G.x,2.55f,G.z},{G.half+.16f,.15f,.13f},dark);
  block({G.x,2.56f,G.z-.144f},{.27f,.061f,.014f},active?V{65,227,153}:V{228,103,58},solid);
  for(int k=0;k<15;k++)block({G.x,.080f+k*.163f+G.open*2.58f,G.z},{G.half,.079f,.055f},colour*(.69f+.10f*(k%2)),steel);
  for(int i=0;i<8;i++)block({G.x-G.half+.08f+i*(G.half*2-.16f)/7.f,.001f,G.z-.15f},{.033f,.001f,.16f},colour,solid);
 };
 for(auto W:partitionWalls){
  block(W.c,W.h,{89,105,110},floorTex);
  block({W.c.x,.39f,W.c.z},{W.h.x+.004f,.035f,W.h.z+.004f},{60,125,129},steel);
  if(W.h.x>.2f)for(float x=W.c.x-W.h.x+.20f;x<W.c.x+W.h.x-.06f;x+=.37f)block({x,1.38f,W.c.z-.089f},{.010f,1.38f,.005f},dark,steel);
 }
 gate(w.control,w.controlSet,V{68,139,148});gate(w.withdraw,w.routeAvailable,V{179,119,68});
 for(float z=.9f;z<3.1f;z+=.48f)block({-.95f,.001f,z},{.029f,.001f,.11f},V{68,168,181},solid);
 for(float z=1.4f;z<5.5f;z+=.48f)block({1.03f,.001f,z},{.029f,.001f,.11f},gold,solid);
 teef_human::draw(*f,p,8,true);cloth(p);helmet(p,head);f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake(p.root+V{.9f,3.0f,-.4f},5.8f,p.root.x-3.4f,p.root.z-3.4f,6.8f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;f->raster();samples+=f->texmatPixels();for(auto&bb:f->humanSamples)for(auto n:bb)human+=n;for(size_t i=0;i<f->image.size();i++){auto v=f->image[i];dst[i*3]=v;dst[i*3+1]=v>>8;dst[i*3+2]=v>>16;}
 }
};

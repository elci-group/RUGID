#pragma once
#ifndef POLLO_PS4
namespace strat_lab{
static bool take(const std::string& p,std::vector<uint8_t>& dst,size_t cap){
 FILE* in=fopen(p.c_str(),"rb");if(!in)return false;
 bool b=!fseek(in,0,SEEK_END);long n=b?ftell(in):-1;
 b=n>0&&size_t(n)<=cap&&!fseek(in,0,SEEK_SET);
 if(b){dst.resize(n);b=fread(dst.data(),1,dst.size(),in)==dst.size()&&fgetc(in)==EOF;}
 fclose(in);return b;
}
static unsigned le(const uint8_t* p){return unsigned(p[0])|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;}
static unsigned rd16(const uint8_t*p){return unsigned(p[0])|unsigned(p[1])<<8;}
}
static int laminateCapture(Display& d,Frame& f,const char* dir){
 using namespace rugid_tough;
 using namespace strat_lab;
 constexpr int Nx=38,Ny=26,N=Nx*Ny,K=54,Slot=68;
 const auto path=[&](const std::string& s){return std::string(dir)+"/"+s;};
 std::vector<uint8_t> bytes,page;
 if(!d.canTough(f)||!texmat::Bank::shared().enabled()||!take(path("test.bin"),bytes,10000))return 82;
 if(bytes.size()<12||le(bytes.data())!=Nx||le(bytes.data()+4)!=Ny)return 83;
 const unsigned count=le(bytes.data()+8);
 if(count>420||bytes.size()!=12+4*count+3*N*2)return 84;
 if(!d.toughWorld.loadCustomTexmat(path("cooked/roadman.texmat").c_str()))return 85;
 const unsigned side=rugid_tough::artSize(Slot);
 if(!take(path("cooked/68.rgba"),page,side*side*4)||page.size()!=side*side*4)return 86;
 f.art[Slot][0].resize(page.size()/4);
 memcpy(f.art[Slot][0].data(),page.data(),page.size());f.mipChain(Slot,side);
 f.resolution(2);f.useLuminar=true;f.haze={37,47,58};
 f.eye={0.02f,1.48f,3.37f};f.forward=(V{0,1.20f,0}-f.eye).normal();
 f.right=cross(f.forward,Y).normal();f.up=cross(f.right,f.forward).normal();
 f.focus=1750;
 const V light={-.9f,3.15f,2.8f};
 d.toughWorld.texmatLight=(light-V{0,1.2f,0}).normal();d.toughWorld.skinLightWorld=light;d.toughWorld.skinLightRadius=6.f;d.toughWorld.customRepeat=1.0f;
 const teef_luminar::Projection lum{light,6.f};
 std::vector<U> rgba(size_t(W)*H);std::array<int,K> keys{};
 for(int frame=0;frame<K;frame++){
  f.toughStatic.reset(StaticLimit);f.toughDynamic.reset(E20DynamicLimit);
  auto quad=[&](int p,float x0,float x1,float y0,float y1,float z,float r,float g,float b,float shrink=0.f){
   auto vert=[&](float x,float y){return WorldVertex{x,y,z,(x+.40f)*1.10f,(y-.9f)*1.65f,r,g,b,.8f};};
   auto a=vert(x0+shrink,y0+shrink),c=vert(x1-shrink,y1-shrink),b0=vert(x1-shrink,y0+shrink),d0=vert(x0+shrink,y1-shrink);
   f.toughStatic.add(p,a,b0,c);f.toughStatic.add(p,a,c,d0);
  };
  quad(0,-8,8,-4,8,-.22f,13,22,31);
  for(int k=0;k<3;k++){
   const float x0=-1.335f+.953f*k,y0=.955f;
   constexpr float s=.020f;
   quad(0,x0-.028f,x0+Nx*s+.028f,y0-.025f,y0+Ny*s+.025f,-.044f,94,114,135);
   // Interlayer stays in the frame even when a front-ply fragment lifts.
   quad(0,x0,x0+Nx*s,y0,y0+Ny*s,-.020f,61,90,104);
   const auto* cut=bytes.data()+12+4*count+2*N*k;
   for(int i=0;i<N;i++){
    unsigned code=rd16(cut+2*i);
    const bool gone=code>0&&frame>int(code);
    const float el=gone?min(1.f,float(frame-int(code))/25.f):0.f;
    const float xx=x0+(i%Nx)*s,yy=y0+(i/Nx)*s;
    // Released patches retain the same underlying optical slot. Motion
    // is staged for legibility, not a prediction of shard trajectory.
    float sx=0,sy=0,az=0;
    if(gone){sx=el*.10f;sy=-el*el*.41f;az=.042f+el*.25f;}
    const float p=lum.incident({xx+sx,yy+sy,az});
    auto color=max(.5f,min(1.20f,.63f+p*.44f));
    quad(E20Start+Slot,xx+sx,xx+sx+s,yy+sy,yy+sy+s,az,color*241,color*250,color*255,gone?.0004f:0.f);
   }
   const unsigned open=frame<9?0:std::min(count,unsigned((frame-8)*48));
   for(unsigned i=0;i<open;i++){
    const unsigned a=rd16(bytes.data()+12+4*i),b=rd16(bytes.data()+14+4*i);
    if(a>=N||b>=N)return 87;
    const int x=a%Nx,y=a/Nx;
    const unsigned aa=rd16(cut+a*2),bb=rd16(cut+b*2);
    const bool one=aa>0&&unsigned(frame)>aa,two=bb>0&&unsigned(frame)>bb;
    if(one&&two)continue;
    if(b==a+1)quad(0,x0+(x+1)*s-.00065f,x0+(x+1)*s+.00065f,y0+y*s,y0+(y+1)*s,.003f,167,212,231);
    else if(b==a+Nx)quad(0,x0+x*s,x0+(x+1)*s,y0+(y+1)*s-.00065f,y0+(y+1)*s+.00065f,.003f,167,212,231);
    else return 88;
   }
   if(frame<15){
     const float x=x0+.370f,y=y0+.270f;
     const float flight=float(15-frame)*.011f;
     quad(0,x-.013f,x+.013f,y-.013f,y+.013f,.025f+flight,250,174,69);
   }
  }
  const WorldPlan plan{{&keys[frame],0,0,false},true,0,0,false};
  if(!d.toughWorld.draw(f,plan,W,H)||!d.toughWorld.texmatActive||!d.toughWorld.customTexmatActive||f.toughStatic.invalid)return 89;
  glReadPixels(0,0,W,H,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());if(glGetError()!=GL_NO_ERROR)return 90;
  FILE* o=fopen(path("glass-"+std::to_string(frame)+".rgba").c_str(),"wb");if(!o)return 91;
  const auto n=fwrite(rgba.data(),4,rgba.size(),o);fclose(o);if(n!=rgba.size())return 92;
  if(frame%12==0||frame==K-1){printf("GLASS frame=%d width=%d height=%d Luminar=%d TexMat=%d\n",frame,W,H,int(f.useLuminar),int(d.toughWorld.customTexmatActive));fflush(stdout);}
 }
 return 0;
}
#endif

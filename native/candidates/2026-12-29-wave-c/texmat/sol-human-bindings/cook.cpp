#include "render.hpp"
#include <fstream>
#include <iostream>
int main(int argc,char** argv){
 if(argc!=4)return 2;
 texmat::Bank bank;
 if(!bank.load(argv[1]))return 3;
 std::ofstream out(argv[2],std::ios::binary), roles(argv[3]);
 roles<<"[";
 for(unsigned r=0;r<human_texmat::Count;r++){
   auto s=human_texmat::stack(human_texmat::Role(r));
   if(r)roles<<",";
   roles<<"\n{\"name\":\""<<human_texmat::names[r]<<"\",\"stack\":[";
   for(unsigned j=0;j<2;j++){
     auto l=j==0?s.top:s.carrier;
     if(j)roles<<",";
     roles<<"["<<unsigned(l.page)<<","<<l.weight<<","<<l.scale<<","<<int(l.swap)<<"]";
   }
   roles<<"]}";
 }
 roles<<"\n]\n";
 for(unsigned mip=0;mip<=6;mip++){
  unsigned n=64u>>mip;
  for(unsigned role=0;role<6;role++){
   const unsigned id=role==0?68:role==1?67:71;
   if(role<3){
     auto v=bank.tile(id,mip);
     if(!v)return 4;
     out.write(reinterpret_cast<const char*>(v),n*n*4);
   }else{
     const unsigned exactMip=std::min(mip,4u),sn=16>>exactMip;
     for(unsigned y=0;y<n;y++)for(unsigned x=0;x<n;x++){
       const auto sy=y*sn/n,sx=x*sn/n;
       if(role==3){auto z=texmat::tissue::CookedBank::sample(0,sx,sy,exactMip);out.write(reinterpret_cast<const char*>(&z),4);}
       else{auto z=human_texmat::art[(role==4?0:human_texmat::texels)+human_texmat::offset(exactMip)+sy*sn+sx];out.write(reinterpret_cast<const char*>(&z),4);}
     }
   }
  }
 }
return out&&roles?0:5;
}

#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>
#include <cmath>
#include <stdexcept>
#include <openssl/sha.h>
namespace municipal4 {
// Bank aliases inherited from scoped SOL furniture work; uncalibrated appearance only.
// Source role ordinal sorted from exact Blender material roles. Glass, diffuser,
// vinyl, EPDM and unverified paper/ink are deliberately not mapped to opaque pages.
inline constexpr std::array<int,16> materialPages{{-1,-1,21,-1,-1,-1,21,-1,16,16,-1,-1,30,-1,-1,17}};
inline int page(unsigned role){return role<materialPages.size()?materialPages[role]:-1;}

struct Payload {
 std::string stop,format,revision,digest;
 unsigned w=0,h=0;int e=0,n=0;std::vector<uint32_t> pixels;
 bool verify()const{
  if(stop.empty()||revision.empty()||digest.size()!=64||!((format=="wide"&&w==800&&h==600)||(format=="portrait"&&w==432&&h==800))||pixels.size()!=size_t(w)*h)return false;
  unsigned char sh[32];SHA256(reinterpret_cast<const unsigned char*>(pixels.data()),pixels.size()*4,sh);const char hex[]="0123456789abcdef";std::string s;for(unsigned char c:sh){s+=hex[c>>4];s+=hex[c&15];}return s==digest;
 }
};
struct Admission {std::string owner,stop,format,revision,digest;int e=0,n=0;float height=0;};
struct Slot {
 Admission a;std::shared_ptr<const Payload> active;
 void admit(Admission p){a=std::move(p);active.reset();}
 bool update(bool enabled,const std::string& owner,const std::shared_ptr<const Payload>& p,double e,double n,double height){
   double de=e-a.e,dn=n-a.n,dh=height-a.height,dist=de*de+dn*dn+dh*dh,limit=active?32:24;
   if(!enabled||a.owner.empty()||owner!=a.owner||!p||p->stop!=a.stop||p->format!=a.format||p->revision!=a.revision||p->digest!=a.digest||p->e!=a.e||p->n!=a.n||!std::isfinite(dist)||dist>limit*limit){active.reset();return false;}
   // Payload is immutable and authenticated once at admission; repeated active updates avoid rehash and allocation.
   if(active!=p&&!p->verify()){active.reset();return false;}active=p;return true;
 }
};
struct Slots {
 static constexpr unsigned Max=16;std::array<Slot,Max> slot;std::array<std::string,Max> group;
 // Atomic instance-level admission. All authored information surfaces carry the same
 // stop, source revision and location; individual aspect-specific images stay distinct.
 bool admitGroup(const std::string& id,unsigned start,const std::vector<std::shared_ptr<const Payload>>& p,float h){
  if(id.empty()||p.empty()||start>=Max||p.size()>Max-start||!std::isfinite(h)||!p[0])return false;
  auto& a=*p[0];
  for(size_t i=0;i<p.size();i++){auto& x=p[i];if(!x||!x->verify()||x->stop!=a.stop||x->revision!=a.revision||x->e!=a.e||x->n!=a.n||(!group[start+i].empty()&&group[start+i]!=id))return false;}
  // No other group's bindings change; old same-group surfaces are cleared.
  for(unsigned i=0;i<Max;i++)if(group[i]==id){group[i].clear();slot[i].admit({});}
  for(size_t i=0;i<p.size();i++){auto& x=*p[i];group[start+i]=id;slot[start+i].admit({id+"/slot-"+std::to_string(i),x.stop,x.format,x.revision,x.digest,x.e,x.n,h});}
  return true;
 }
};
}

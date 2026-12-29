#include "human-default.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace trauma_core;
using namespace trauma_soft_visual;
bool same(S a,S b){return a.nx==b.nx&&a.ny==b.ny&&a.rough==b.rough&&a.ao==b.ao;}
int main(){
 Manifest m;m.registrySha=registryHash;m.syntheticFixture=true;
 for(size_t i=0;i<canonical.size();i++){BoneRecord b;b.id=canonical[i];b.shapeVerified=true;b.sourceShapeHash=b.placementProof=b.colliderHash=b.texmatProof=b.rigProof="synthetic-optical-fixture";b.role=MaterialRole::FauxStructuralBone;b.parent=i?0:-1;b.restLocal.origin={double(i)/100,0,0};m.bones.push_back(b);}
 HumanActor actor(m),legacy(Manifest{},Mode::ExplicitLegacy);
 auto before=actor.state().material.snapshot();auto oldLegacy=legacy.state().material.snapshot();uint64_t checks=0,changes[9]{};
 for(int k=0;k<9;k++)for(unsigned mip=0;mip<5;mip++)for(unsigned y=0;y<32;y++)for(unsigned x=0;x<32;x++){
  auto r=specs[k].id; auto a=actor.softOptical(r,x,y,mip),b=actor.softOptical(r,x,y,mip,false),c=legacy.softOptical(r,x,y,mip),d=sample(r,x,y,mip,true);assert(a&&b&&c&&d);
  assert(a->enhanced&&!b->enhanced&&!c->enhanced&&a->legacyId==specs[k].legacy);
  auto old=texmat::tissue::CookedBank::sample(specs[k].legacy,x,y,mip);
  assert(same(b->channels,old)&&same(c->channels,old)&&same(a->channels,d->channels));
  if(!same(a->channels,b->channels))changes[k]++;
  assert(same(legacyBone(x,y,mip),texmat::tissue::CookedBank::sample(3,x,y,mip)));
  checks+=7;
 }
 for(int k=0;k<9;k++){assert((k==5&&changes[k]==0)||(k!=5&&changes[k]>0));printf("role=%02x changed=%llu\n",int(specs[k].id),(unsigned long long)changes[k]);}
 assert(!actor.softOptical(Role(0),0,0,0)&&!actor.softOptical(Role(0xff),0,0,0)&&!actor.softOptical(Role::Glide,0,0,5));
 assert(actor.state().material.snapshot()==before&&legacy.state().material.snapshot()==oldLegacy);
 printf("checks=%llu legacy opt-out exact, Muscle and Bone exact, actor material snapshot unchanged,_invalid_role_mip_rejected, shared_page_bytes=%zu\n",(unsigned long long)checks,sizeof(pages));
}

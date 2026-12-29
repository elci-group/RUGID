#pragma once
#include "skeletal-core.hpp"
#include "body-state.hpp"
#include "soft-optical.hpp"
#include <optional>
namespace trauma_core {
// Default new human actor construction is skeletal-bound and fails closed on
// unregistered models. Prior explicitly opted-out material actors are preserved.
class HumanActor{
 std::optional<Core> core_;
 trauma_body::Combined state_;
 Mode mode_;
public:
 explicit HumanActor(Manifest m,Mode mode=HumanDefault::defaultMode(),trauma_body::Profile profile={}):state_(mode==Mode::SkeletonRequired,profile),mode_(mode){
  if(mode==Mode::SkeletonRequired)core_.emplace(std::move(m));
 }
 Mode mode()const{return mode_;}
 std::optional<trauma_soft_visual::Result> softOptical(trauma_soft_visual::Role role,unsigned u,unsigned v,unsigned mip,bool enable=true)const{
  return trauma_soft_visual::sample(role,u,v,mip,enable&&mode_==Mode::SkeletonRequired);
 }
 const trauma_body::Combined& state()const{return state_;}
 const Core* core()const{return core_?&*core_:nullptr;}
 bool apply(trauma::Event e,trauma_body::Stimulus s){return state_.apply(e,s);}
 bool advance(trauma_body::Command c={}){return state_.advance(c);}
 Vec layerPoint(const Attachment&a)const{if(!core_)throw std::logic_error("legacy actor uses only legacy renderer");return core_->layerPoint(a);}
 bool pose(unsigned i,Transform t){return core_&&core_->pose(i,t);}
};
}

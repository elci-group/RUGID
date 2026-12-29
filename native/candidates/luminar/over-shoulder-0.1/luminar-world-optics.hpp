#pragma once
// Luminar over-the-shoulder admission: world ownership is independent of each
// camera frustum. A frame can cull raster work, never optical dependencies.
// The bounded DLT panel/beam solver remains the same transport authority.
#include "luminar-view.hpp"
#include <memory>
#include <set>
namespace luminar_world {
using namespace luminar_unified;
using luminar_view::Snapshot;
struct OwnedPanel {uint64_t id;Panel panel;};
struct OwnedSource {uint64_t id;Beam beam;};
struct Camera {
 Dir eye,forward,right,up;double tanHalfX,tanHalfY,nearPlane;
 // The caller provides a orthonormal basis (either screen handedness); horizontal/vertical
 // tangents match native focus & image extents. No finite far clip is invented.
 bool sane() const{
  return finite(eye)&&finite(forward)&&finite(right)&&finite(up)&&dltFinite(tanHalfX)&&dltFinite(tanHalfY)&&dltFinite(nearPlane)&&
   tanHalfX>0&&tanHalfX<10&&tanHalfY>0&&tanHalfY<10&&nearPlane>0&&nearPlane<10&&
   std::abs(len(forward)-1)<1e-6&&std::abs(len(right)-1)<1e-6&&std::abs(len(up)-1)<1e-6&&
   std::abs(forward.dot(right))<1e-6&&std::abs(forward.dot(up))<1e-6&&std::abs(right.dot(up))<1e-6&&
   std::abs(cross(right,up).dot(forward))>.999999;
 }
 // Conservative same-plane rejection: reject only when every corner is
 // strictly outside one of five half spaces. Grazing/crossing panels stay.
 bool admits(Dir p,Dir u,Dir v)const{
  std::array<double,5> maxd;maxd.fill(-INFINITY);
  for(Dir q:{p,p+u,p+v,p+u+v}){auto r=q-eye;double z=r.dot(forward),x=r.dot(right),y=r.dot(up);
   std::array<double,5> d{z-nearPlane,z*tanHalfX+x,z*tanHalfX-x,z*tanHalfY+y,z*tanHalfY-y};
   for(unsigned i=0;i<5;i++)maxd[i]=std::max(maxd[i],d[i]);
  }
  for(auto q:maxd)if(q < -1e-7)return false;return true;
 }
 bool behind(Dir p,Dir u,Dir v)const{for(auto q:{p,p+u,p+v,p+u+v})if((q-eye).dot(forward)>=0)return false;return true;}
};
struct PlanStats{size_t opticalPanels=0,rasterPanels=0,behindPanels=0,opticalSources=0,behindSources=0,offFrustumSources=0;};
class FramePlan {
 const Camera cam_;
 const std::shared_ptr<const Snapshot> snapshot_;
 const std::shared_ptr<const std::vector<OwnedPanel>> panels_;
 const std::shared_ptr<const std::vector<OwnedSource>> sources_;
 std::vector<unsigned> draw_;
 uint64_t epoch_,revision_;
 unsigned panelIndex(uint64_t id)const{for(unsigned i=0;i<panels_->size();i++)if((*panels_)[i].id==id)return i;throw std::out_of_range("unknown world panel");}
public:
 FramePlan(Camera c,std::shared_ptr<const Snapshot>s,std::shared_ptr<const std::vector<OwnedPanel>>p,std::shared_ptr<const std::vector<OwnedSource>> b,uint64_t e,uint64_t r):
 cam_(c),snapshot_(std::move(s)),panels_(std::move(p)),sources_(std::move(b)),epoch_(e),revision_(r){
  if(!cam_.sane()||!snapshot_||!panels_||!sources_)throw std::invalid_argument("camera scope");
  for(unsigned i=0;i<panels_->size();i++){auto&q=(*panels_)[i].panel;if(cam_.admits(q.p,q.u,q.v))draw_.push_back(i);}
 }
 const std::vector<unsigned>& drawIndices()const{return draw_;}
 const OwnedPanel& drawPanel(unsigned i)const{return panels_->at(i);}
 uint64_t epoch()const{return epoch_;}uint64_t revision()const{return revision_;}
 const Snapshot* snapshotIdentity()const{return snapshot_.get();}
 PlanStats counts()const{
  PlanStats s;s.opticalPanels=panels_->size();s.rasterPanels=draw_.size();s.opticalSources=sources_->size();
  for(auto&q:*panels_)s.behindPanels+=cam_.behind(q.panel.p,q.panel.u,q.panel.v);
  for(auto&q:*sources_){s.behindSources+=cam_.behind(q.beam.p,q.beam.u,q.beam.v);s.offFrustumSources+=!cam_.admits(q.beam.p,q.beam.u,q.beam.v);}
  return s;
 }
 RGB at(uint64_t id,double u,double v,luminar_view::Stats& s)const{
  unsigned i=panelIndex(id);if(std::find(draw_.begin(),draw_.end(),i)==draw_.end())throw std::logic_error("culled raster primary");
  return snapshot_->at(i,u,v,cam_.eye,s);
 }
 // Every secondary path lives in the same full immutable world snapshot.
 RGB trace(Dir direction,luminar_view::Stats&s)const{return snapshot_->trace(cam_.eye,direction,s);}
 bool sourceBehind(unsigned index)const{auto&b=sources_->at(index).beam;return cam_.behind(b.p,b.u,b.v);}
 bool panelBehind(unsigned index)const{auto&p=panels_->at(index).panel;return cam_.behind(p.p,p.u,p.v);}
};
class World {
 Field field_;
 std::vector<OwnedPanel> panels_;
 std::vector<OwnedSource> sources_;
 std::shared_ptr<const std::vector<OwnedPanel>> panelVersion_;
 std::shared_ptr<const std::vector<OwnedSource>> sourceVersion_;
 std::shared_ptr<const Snapshot> snapshot_;
 std::unique_ptr<luminar_view::SkyIncident> sky_;
 luminar_view::Config camera_;
 uint64_t epoch_,revision_=0,builds_=0;
 unsigned skyRadial_,skyAzimuth_;
 uint64_t skyBudget_;
 unsigned sourceIndex(uint64_t id)const{for(unsigned i=0;i<sources_.size();i++)if(sources_[i].id==id)return i;throw std::out_of_range("unknown world source");}
 unsigned panelIndex(uint64_t id)const{for(unsigned i=0;i<panels_.size();i++)if(panels_[i].id==id)return i;throw std::out_of_range("unknown world panel");}
 void publish(bool newGeometry){
  if(!field_.isReady(epoch_))throw std::logic_error("world optical state invalid");
  if(newGeometry&&skyRadial_)sky_=std::make_unique<luminar_view::SkyIncident>(field_,epoch_,skyRadial_,skyAzimuth_,skyBudget_);
  auto next=std::make_shared<const Snapshot>(field_,epoch_,camera_,sky_.get());
  if(newGeometry)panelVersion_=std::make_shared<const std::vector<OwnedPanel>>(panels_);
  sourceVersion_=std::make_shared<const std::vector<OwnedSource>>(sources_);
  snapshot_=std::move(next);++builds_;
 }
public:
 World(std::vector<OwnedPanel> panels,std::vector<OwnedSource> sources,Config cfg,luminar_view::Config camera,uint64_t epoch,unsigned skyR=0,unsigned skyA=0,uint64_t skyBudget=4000000):
 panels_(std::move(panels)),sources_(std::move(sources)),camera_(camera),epoch_(epoch),skyRadial_(skyR),skyAzimuth_(skyA),skyBudget_(skyBudget){
  std::set<uint64_t> ids;std::vector<Panel> p;std::vector<Beam> b;
  if(!cfg.sidedIncident)throw std::invalid_argument("world requires sided incident field");
  for(auto& x:panels_){if(!x.id||!ids.insert(x.id).second)throw std::invalid_argument("duplicate optical id");p.push_back(x.panel);}
  for(auto& x:sources_){if(!x.id||!ids.insert(x.id).second)throw std::invalid_argument("duplicate optical id");b.push_back(x.beam);}
  if(!field_.bake(p,b,cfg,epoch_))throw std::runtime_error("world bake rejected");
  publish(true);
 }
 FramePlan plan(Camera camera)const{
  if(!snapshot_||!field_.isReady(epoch_))throw std::logic_error("world optical state invalid");
  return FramePlan(camera,snapshot_,panelVersion_,sourceVersion_,epoch_,revision_);
 }
 bool cue(uint64_t id,RGB rgb){
  if(!snapshot_||!field_.isReady(epoch_)||!valid(rgb,1e8))return false;
  unsigned i=sourceIndex(id);snapshot_.reset();
  if(!field_.cue(i,rgb,epoch_))return false;sources_[i].beam.flux=rgb;++revision_;
  try{publish(false);}catch(const std::exception&){return false;}return true;
 }
 bool moveOpaque(uint64_t id,Dir p,uint64_t next){
  if(!snapshot_||!field_.isReady(epoch_)||next<=epoch_||!finite(p))return false;
  unsigned i=panelIndex(id);if(panels_[i].panel.medium)return false;
  snapshot_.reset();if(!field_.movePanel(i,p,next))return false;
  panels_[i].panel.p=p;epoch_=next;++revision_;try{publish(true);}catch(const std::exception&){return false;}return true;
 }
 uint64_t rays()const{return field_.traceRays;}uint64_t lastMoveRays()const{return field_.lastMoveRays;}
 uint64_t snapshotBuilds()const{return builds_;}uint64_t skyRays()const{return sky_?sky_->stats().rays:0;}
 const Field& field()const{return field_;}
 // Exact per-source incident attribution at a grid node. This is an audit
 // of source field support, not an additional light term. Sorted coefficients
 // share the established per-side key convention.
 RGB sourceIrradiance(uint64_t source,uint64_t panel,unsigned x,unsigned y,unsigned side)const{
  if(!snapshot_||!field_.isReady(epoch_)||side>1)throw std::logic_error("world invalid");
  unsigned s=sourceIndex(source),i=panelIndex(panel);auto& p=panels_[i].panel;unsigned N=p.grid;
  if(x>N||y>N)throw std::out_of_range("node");
  uint32_t base=0;for(unsigned j=0;j<i;j++){auto n=panels_[j].panel.grid+1;base+=n*n;}
  uint32_t key=(base+y*(N+1)+x)*16+side*8;
  const auto& c=field_.responses(epoch_)[s].coefficients;RGB E{};
  auto it=std::lower_bound(c.keys.begin(),c.keys.end(),key);
  for(;it!=c.keys.end()&&*it<key+8;++it)E=E+c.value(it-c.keys.begin()).mul(sources_[s].beam.flux);
  double area=len(cross(p.u,p.v))/(N*N)*(x==0||x==N?.5:1)*(y==0||y==N?.5:1);return E*(1/area);
 }
};
}

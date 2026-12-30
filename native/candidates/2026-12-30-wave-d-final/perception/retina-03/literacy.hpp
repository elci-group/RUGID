#pragma once
// Retina 0.3: visibility-gated authored character regions and visible material
// appearance descriptors. This adapter consumes native RGB/depth and Retina
// 0.2 first-hit geometry; no OCR and no privileged material/char lookup in agent.
#include <mesh-retina.hpp>
#include <map>
#include <sstream>
#include <iomanip>
namespace literacy {
using retina::Vec;using retina::Eye;using retina::Color;using retina::Bytes;
using meshret::Snapshot;using meshret::Count;
constexpr unsigned maxRegions=32,maxText=16;
struct View{
 Eye eye;uint64_t generation=0;unsigned w,h;double focus,cx,cy;std::vector<uint32_t> rgb;std::vector<float>depth;
 View(Eye e,uint64_t g,unsigned W,unsigned H,double f,double x,double y):eye(e),generation(g),w(W),h(H),focus(f),cx(x),cy(y){}
 Vec ray(unsigned x,unsigned y)const{return (eye.f+eye.r*((x+.5-cx)/focus)+eye.u*((cy-y-.5)/focus)).unit();}
 std::pair<double,double> project(Vec p)const{Vec d=p-eye.p;double z=d.dot(eye.f);if(z<=retina::nearClip)return{-1e9,-1e9};return{cx+d.dot(eye.r)*focus/z,cy-d.dot(eye.u)*focus/z};}
};
struct Rect{
 uint32_t surface=0;Vec center{},right{1,0,0},up{0,1,0},normal{0,0,-1};double width=0,height=0;
 Vec point(double x,double y)const{return center+right*(width*x)+up*(height*y);}
 void validate()const{
  if(!surface||!meshret::bounded(center)||!retina::finite(right)||!retina::finite(up)||!retina::finite(normal)||fabs(right.norm()-1)>1e-8||fabs(up.norm()-1)>1e-8||fabs(normal.norm()-1)>1e-8||fabs(right.dot(up))>1e-8||fabs(normal.dot(right))>1e-8||fabs(normal.dot(up))>1e-8||!(width>.001&&width<4&&height>.001&&height<4))throw std::invalid_argument("region geometry");
 }
};
struct Glyph{Rect rect;char value='?';uint32_t firstInk=0,lastInk=0;};
struct Sign{uint64_t generation=0;std::shared_ptr<const meshret::Mesh> owner;Rect field{};std::vector<Glyph>regions;void validate()const{
 if(!generation||!owner||regions.size()>maxText)throw std::invalid_argument("sign metadata");field.validate();
 for(size_t i=0;i<regions.size();i++){auto&g=regions[i];g.rect.validate();if(g.rect.surface!=field.surface||fabs((g.rect.center-field.center).dot(field.normal))>.003||fabs((g.rect.center-field.center).dot(field.right))+g.rect.width*.5>field.width*.5+.0001||fabs((g.rect.center-field.center).dot(field.up))+g.rect.height*.5>field.height*.5+.0001)throw std::invalid_argument("glyph field ownership");if(!g.firstInk||g.lastInk<g.firstInk||g.value<'A'||g.value>'Z')throw std::invalid_argument("character");for(size_t j=0;j<i;j++){auto a=g.rect,b=regions[j].rect;if((a.center-b.center).norm()<.000001)throw std::invalid_argument("duplicate glyph rectangle");}}
}};
struct Evidence{unsigned nx=0,ny=0,visible=0,inView=0,depthRejected=0;double angleW=0,angleH=0,facing=0,pxW=0,pxH=0,visibleX=0;std::vector<int> lum;std::vector<Color>colors;std::vector<uint32_t>primitives;};
inline double luma(Color c){return (.2126*c.r+.7152*c.g+.0722*c.b)/255.;}
inline bool discovered(const retina::Frame&f,uint32_t token){for(auto s:f.samples)if((s.flags&retina::ObservedOpaque)&&s.observed==token)return true;return false;}
inline double angle(Vec a,Vec b){return acos(std::clamp(a.unit().dot(b.unit()),-1.,1.))/retina::deg;}
inline Evidence probe(const Snapshot&s,const View&v,const Rect&r,unsigned nx,unsigned ny,Count&counts){
 r.validate();if(v.generation!=s.generation())throw std::invalid_argument("stale image evidence");if(v.rgb.size()!=size_t(v.w)*v.h||v.depth.size()!=v.rgb.size()||nx<2||ny<2||nx>17||ny>17)throw std::invalid_argument("evidence frame");
 Evidence e;e.nx=nx;e.ny=ny;e.lum.assign(nx*ny,-1);e.colors.resize(nx*ny);e.primitives.assign(nx*ny,0);
 Vec toward=v.eye.p-r.center;if(toward.norm()<.03)return e;e.facing=toward.unit().dot(r.normal);
 if(e.facing<=.02)return e;
 e.angleW=angle(r.point(-.5,0)-v.eye.p,r.point(.5,0)-v.eye.p);
 e.angleH=angle(r.point(0,-.5)-v.eye.p,r.point(0,.5)-v.eye.p);
 auto a=v.project(r.point(-.5,0)),b=v.project(r.point(.5,0)),c=v.project(r.point(0,-.5)),d=v.project(r.point(0,.5));
 e.pxW=hypot(a.first-b.first,a.second-b.second);e.pxH=hypot(c.first-d.first,c.second-d.second);
 std::set<unsigned>samplePixels;
 for(unsigned y=0;y<ny;y++)for(unsigned x=0;x<nx;x++){
  size_t k=size_t(y)*nx+x;Vec world=r.point((x+.5)/nx-.5,(y+.5)/ny-.5);auto uv=v.project(world);
  if(uv.first<0||uv.second<0||uv.first>=v.w||uv.second>=v.h)continue;
  int px=int(uv.first),py=int(uv.second);unsigned index=py*v.w+px;
  if(!samplePixels.insert(index).second)continue; // no duplicate-pixel inflation
  e.inView++;auto ray=v.ray(px,py);auto h=s.nearest(v.eye.p,ray,counts,s.generation());
  if(!h.primitive||h.unresolved||h.surface!=r.surface)continue;
  Vec hit=v.eye.p+ray*h.distance;if(fabs((hit-r.center).dot(r.normal))>.004)continue;
  double u=(hit-r.center).dot(r.right),w=(hit-r.center).dot(r.up);
  if(fabs(u)>r.width*.51||fabs(w)>r.height*.51)continue;
  float depth=v.depth[index];double cameraDepth=h.distance*ray.dot(v.eye.f);
  if(depth<=0||fabs(1./depth-cameraDepth)>.004){e.depthRejected++;continue;}
  auto z=v.rgb[index];Color col={uint8_t(z),uint8_t(z>>8),uint8_t(z>>16)};e.colors[k]=col;e.primitives[k]=h.primitive;e.lum[k]=int(std::round(luma(col)*255));e.visibleX+=hit.x;e.visible++;
 }
 return e;
}
struct ReadGlyph{uint32_t surface=0;int32_t xMM=0;uint8_t value=0,confidence=0,coverage=0,contrast=0,angleW10=0,angleH10=0,facing=0,ink=0,background=0,count=0;};
inline uint8_t b(double a){return retina::byte(a);}
inline std::vector<ReadGlyph> readText(const Snapshot&s,const retina::Frame&f,const View&v,const Sign*sign,Count&stats){
 std::vector<ReadGlyph>out;if(!sign)return out;sign->validate();if(sign->generation!=s.generation()||std::none_of(s.instances().begin(),s.instances().end(),[&](auto&x){return x.mesh==sign->owner;}))throw std::invalid_argument("stale text binding");
 for(auto&g:sign->regions){
  if(!discovered(f,g.rect.surface))continue;
  auto e=probe(s,v,g.rect,5,7,stats);if(!e.visible)continue; // don't serialize wholly unseen slots or their bounds
  std::vector<int>values;for(auto x:e.lum)if(x>=0)values.push_back(x);auto mm=std::minmax_element(values.begin(),values.end());int spread=*mm.second-*mm.first,cut=(*mm.second+*mm.first)/2;unsigned dark=0,light=0;for(size_t k=0;k<e.lum.size();k++){auto q=e.lum[k];if(q<0)continue;bool ink=e.primitives[k]>=g.firstInk&&e.primitives[k]<=g.lastInk;dark+=ink&&q<cut;light+=!ink&&q>cut;}
  double cover=e.visible/35.,contrast=spread/255.,size=std::min(e.angleW/2.,e.angleH/3.);
  double confidence=cover*std::min(1.,size)*std::clamp(e.facing,0.,1.)*std::min(1.,contrast/.33);
  // This is authored literacy, not OCR: confidence thresholds need actual
  // spatial coverage, observed glyph/background radiance, and apparent size.
  bool qualified=cover>=.82&&e.angleW>=1.2&&e.angleH>=1.7&&e.pxW>=10&&e.pxH>=14&&e.facing>=.5&&contrast>=.25&&dark>=2&&light>=2&&confidence>=.60;
  ReadGlyph r;r.surface=g.rect.surface;r.xMM=int32_t(llround((qualified?g.rect.center.x:e.visibleX/e.visible)*1000));r.value=qualified?uint8_t(g.value):0;r.confidence=b(confidence*255);r.coverage=b(cover*255);r.contrast=b(spread);r.angleW10=b(e.angleW*10);r.angleH10=b(e.angleH*10);r.facing=b(std::max(0.,e.facing)*255);r.ink=b(dark);r.background=b(light);r.count=b(e.visible);out.push_back(r);
 }
 std::sort(out.begin(),out.end(),[](auto a,auto b){return a.surface!=b.surface?a.surface<b.surface:a.xMM<b.xMM;});return out;
}
enum class Appearance:uint8_t{Unknown=0,WoodLike=1,BrushedLike=2,CoatedLike=3,PolymerLike=4,Ambiguous=5};
inline const char*name(Appearance a){switch(a){case Appearance::WoodLike:return "wood-effect appearance";case Appearance::BrushedLike:return "brushed-surface appearance";case Appearance::CoatedLike:return "coated-surface appearance";case Appearance::PolymerLike:return "polymer-like appearance";case Appearance::Ambiguous:return "appearance-ambiguous";default:return "unknown appearance";}}
struct Template{Appearance cls;std::vector<Color>raster;};
struct MaterialRead{uint32_t surface=0;int32_t xMM=0;Appearance cls=Appearance::Unknown;uint8_t coverage=0,confidence=0,mean=0,spread=0,count=0;uint16_t distance100=0,margin100=0;};
inline double distance(const Evidence&e,const Template&t){
 if(t.raster.size()!=e.colors.size()||!e.visible)return 1e9;double sum=0;for(size_t i=0;i<e.colors.size();i++)if(e.lum[i]>=0){auto a=e.colors[i],b=t.raster[i];sum+=(int(a.r)-b.r)*(int(a.r)-b.r)+(int(a.g)-b.g)*(int(a.g)-b.g)+(int(a.b)-b.b)*(int(a.b)-b.b);}return sqrt(sum/(3.*e.visible));
}
inline MaterialRead classify(const Evidence&e,const Rect&r,const std::vector<Template>&lib){
 MaterialRead m;m.surface=r.surface;m.xMM=int32_t(llround((e.visible?e.visibleX/e.visible:r.center.x)*1000));m.count=b(e.visible);if(!e.visible)return m;
 double cover=e.visible/double(e.nx*e.ny),mean=0,lo=255,hi=0;for(auto a:e.lum)if(a>=0){mean+=a;lo=std::min(lo,double(a));hi=std::max(hi,double(a));}m.coverage=b(cover*255);m.mean=b(mean/e.visible);m.spread=b(hi-lo);
 if(cover<.80||e.facing<.5||e.angleW<1.8||e.angleH<1.8||e.pxW<18||e.pxH<18||lib.empty())return m;
 std::vector<std::pair<double,Appearance>> scores;for(auto&t:lib)scores.emplace_back(distance(e,t),t.cls);
 std::sort(scores.begin(),scores.end());auto best=scores[0];double second=1e9;for(auto a:scores)if(a.second!=best.second){second=a.first;break;}
 m.distance100=uint16_t(std::min(65535.,std::round(best.first*100)));m.margin100=uint16_t(std::min(65535.,std::round(std::max(0.,second-best.first)*100)));
 // Finite labelled visible examples, not page IDs. Thresholds intentionally
 // abstain for weak or appearance-equivalent evidence. Controlled studio only.
 if(best.first>2.5)return m;
 double margin=second-best.first;
 if(margin<.65){m.cls=Appearance::Ambiguous;m.confidence=b(cover*.4*255);return m;}
 m.cls=best.second;m.confidence=b(255*cover*std::clamp(e.facing,0.,1.)*std::clamp(margin/2.0,0.,1.)*(1-best.first/5.));
 if(m.confidence<128)m.cls=Appearance::Unknown;
 return m;
}
inline std::vector<MaterialRead>readMaterials(const Snapshot&s,const retina::Frame&f,const View&v,const std::vector<Rect>&regions,const std::vector<Template>&lib,Count&stats){
 if(regions.size()>maxRegions)throw std::invalid_argument("material regions");std::vector<MaterialRead>out;
 for(auto&r:regions){if(!discovered(f,r.surface))continue;auto e=probe(s,v,r,13,9,stats);if(e.visible)out.push_back(classify(e,r,lib));}
 std::sort(out.begin(),out.end(),[](auto a,auto b){return a.surface!=b.surface?a.surface<b.surface:a.xMM<b.xMM;});return out;
}
struct Packet{Bytes geometry;uint32_t visibleCompleteField=0;std::vector<ReadGlyph>text;std::vector<MaterialRead>material;};
inline Bytes encode(const Packet&p){
 if(p.geometry.size()>65536||p.text.size()>maxText||p.material.size()>maxRegions)throw std::invalid_argument("literacy packet size");
 Bytes o={'R','L','T','3'};retina::put(o,p.geometry.size(),4);o.insert(o.end(),p.geometry.begin(),p.geometry.end());retina::put(o,p.visibleCompleteField,4);retina::put(o,p.text.size(),1);
 for(auto r:p.text){retina::put(o,r.surface,4);retina::put(o,uint32_t(r.xMM),4);o.insert(o.end(),{r.value,r.confidence,r.coverage,r.contrast,r.angleW10,r.angleH10,r.facing,r.ink,r.background,r.count});}
 retina::put(o,p.material.size(),1);for(auto r:p.material){retina::put(o,r.surface,4);retina::put(o,uint32_t(r.xMM),4);o.insert(o.end(),{uint8_t(r.cls),r.coverage,r.confidence,r.mean,r.spread,r.count});retina::put(o,r.distance100,2);retina::put(o,r.margin100,2);}return o;
}
inline Packet decode(const Bytes&o){
 if(o.size()<10||memcmp(o.data(),"RLT3",4))throw std::invalid_argument("literacy header");size_t i=4;auto n=retina::get(o,i,4);if(n>65536||n>o.size()-i)throw std::invalid_argument("geometry length");Packet p;p.geometry.assign(o.begin()+i,o.begin()+i+n);i+=n;auto geo=retina::decodeCanonical(p.geometry);p.visibleCompleteField=retina::get(o,i,4);if(p.visibleCompleteField&&!discovered(geo,p.visibleCompleteField))throw std::invalid_argument("undiscovered field");auto c=retina::get(o,i,1);if(c>maxText)throw std::invalid_argument("region count");
 auto byte=[&](){return uint8_t(retina::get(o,i,1));};
 for(unsigned j=0;j<c;j++){ReadGlyph r;r.surface=retina::get(o,i,4);r.xMM=int32_t(uint32_t(retina::get(o,i,4)));r.value=byte();r.confidence=byte();r.coverage=byte();r.contrast=byte();r.angleW10=byte();r.angleH10=byte();r.facing=byte();r.ink=byte();r.background=byte();r.count=byte();
  if(!discovered(geo,r.surface)||!r.count||r.count>35||r.ink+r.background>r.count||r.coverage!=b(r.count*255./35.)||r.confidence>r.coverage||(r.value&&(!(r.value>='A'&&r.value<='Z')||r.confidence<153||r.coverage<209||r.contrast<64||r.ink<2||r.background<2)))throw std::invalid_argument("text evidence");
  if(j&&std::pair(r.surface,r.xMM)<=std::pair(p.text.back().surface,p.text.back().xMM))throw std::invalid_argument("region order");p.text.push_back(r);}
 auto m=retina::get(o,i,1);if(m>maxRegions)throw std::invalid_argument("material count");
 for(unsigned j=0;j<m;j++){MaterialRead r;r.surface=retina::get(o,i,4);r.xMM=int32_t(uint32_t(retina::get(o,i,4)));r.cls=Appearance(byte());r.coverage=byte();r.confidence=byte();r.mean=byte();r.spread=byte();r.count=byte();r.distance100=retina::get(o,i,2);r.margin100=retina::get(o,i,2);if(!discovered(geo,r.surface)||!r.count||r.count>117||r.coverage!=b(r.count*255./117.)||r.confidence>r.coverage||uint8_t(r.cls)>5||(r.cls>=Appearance::WoodLike&&r.cls<=Appearance::PolymerLike&&(r.coverage<204||r.confidence<128)))throw std::invalid_argument("material evidence");p.material.push_back(r);}
 if(i!=o.size())throw std::invalid_argument("packet tail");return p;
}
inline std::string observedWord(const Packet&p){std::string s;for(auto r:p.text)s+=r.value?char(r.value):'?';return s;} // only observed records, not hidden layout
inline bool contiguousWord(const Packet&p){
 if(!p.visibleCompleteField||p.text.size()!=4)return false;for(size_t i=0;i<4;i++){if(!p.text[i].value||p.text[i].surface!=p.visibleCompleteField)return false;if(i&&abs((p.text[i].xMM-p.text[i-1].xMM)-220)>3)return false;}return true;
}
inline const char*decision(const Packet&p){if(!contiguousWord(p))return "HOLD_UNREADABLE";auto word=observedWord(p);if(word=="WAIT")return "WAIT_SIGN";if(word!="MOVE")return "HOLD_UNREADABLE";
 for(auto m:p.material)if(m.cls==Appearance::WoodLike&&m.confidence>=128)return "MOVE_TO_MARKED_PAD";
 return "HOLD_MATERIAL_UNCERTAIN";}
inline std::string infPacket(const Packet&p){std::ostringstream o;o<<"{\"version\":\"retina/0.3\",\"geometry\":"<<retina::infPacket(retina::decodeCanonical(p.geometry))<<",\"visible_character_regions\":[";
 bool first=true;for(auto r:p.text){if(!first)o<<',';first=false;o<<"{\"surface\":"<<r.surface<<",\"observed_region_x_mm\":"<<r.xMM<<",\"authored_character\":";if(r.value)o<<'"'<<char(r.value)<<'"';else o<<"null";o<<",\"coverage_byte\":"<<int(r.coverage)<<",\"confidence_byte\":"<<int(r.confidence)<<",\"contrast_byte\":"<<int(r.contrast)<<",\"angle_width_tenth_deg\":"<<int(r.angleW10)<<",\"angle_height_tenth_deg\":"<<int(r.angleH10)<<",\"dark_probes\":"<<int(r.ink)<<",\"light_probes\":"<<int(r.background)<<"}";}
 o<<"],\"visible_material_regions\":[";first=true;for(auto r:p.material){if(!first)o<<',';first=false;o<<"{\"surface\":"<<r.surface<<",\"observed_region_x_mm\":"<<r.xMM<<",\"appearance\":\""<<name(r.cls)<<"\",\"confidence_byte\":"<<int(r.confidence)<<",\"coverage_byte\":"<<int(r.coverage)<<",\"substrate\":\"unknown\",\"visible_mean_luma\":"<<int(r.mean)<<",\"visible_spread\":"<<int(r.spread)<<"}";}
 o<<"],\"confirmed_sampled_field\":"<<p.visibleCompleteField<<",\"decision\":\""<<decision(p)<<"\",\"unobserved_regions\":\"unknown\"}";return o.str();}
}

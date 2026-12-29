#pragma once
#include "submacro_texmat.hpp"
#include "submacro_laminate.hpp"
namespace rugid_submacro {
// Explicit demonstration material, not a calibrated commercial coating.
// A designer supplies a reversible darkening range and attenuation at full
// response. Only the nominated cell of this top-facing material chart changes.
struct HeatCoating {I lowMK=21000,highMK=26000,maxDarkenQ=Q/2;};
template<unsigned N>void bindCoating(Chart& chart,const World& w,const DryColumn<N>& col,U owner,int page,HeatCoating mat={}){
 if(mat.lowMK<Tmin||mat.highMK>Tmax||mat.lowMK>=mat.highMK||mat.maxDarkenQ<0||mat.maxDarkenQ>Q)throw std::invalid_argument("coating response");
 col.checkBinding(w);auto c=col.position(),t=tile(c);
 if(!chart.matches(owner,page)||chart.tick!=w.tick()||!(chart.tileId==t)||c.y-t.y*Side!=Side-1)throw std::invalid_argument("coating surface chart binding");
 int x=c.x-t.x*Side,z=c.z-t.z*Side;auto o=w.top(t,x,z);
 I heat=std::clamp(col.temperatureMK(0)-mat.lowMK,I(0),mat.highMK-mat.lowMK);
 o.albedoQ=o.albedoQ*(Q-heat*mat.maxDarkenQ/(mat.highMK-mat.lowMK))/Q;
 chart.values[unsigned(z*Side+x)]=o;
}
}

#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <limits>
namespace terra_dimension {
/// Necessary geometry compatibility only; never sufficient for a physics bind.
/// Comparable dimensions: length, height, wheelbase, front track, rear track.
using Geometry = std::array<double,5>;
enum class Status { InvalidInput, NoUniformSolution, SelectedScaleIncompatible,
                    SourceOrVariantUnconfirmed, NecessaryGeometryCompatible };
struct Result {
 Status status=Status::InvalidInput;
 double lo{},hi{},minimax{},minimum_max_error{},selected_max_error{};
 bool any_uniform_fit=false, selected_fit=false;
};
inline Result evaluate(const Geometry& source, const Geometry& ref,
                       double scale, double rel_tol, bool source_pinned,
                       bool exact_variant_confirmed) noexcept {
 Result r;
 if(!std::isfinite(scale)||scale<=0||scale>1e4||!std::isfinite(rel_tol)||rel_tol<0||rel_tol>=1)return r;
 double minq=std::numeric_limits<double>::infinity(),maxq=0,err=0;
 for(size_t i=0;i<source.size();++i){
   if(!std::isfinite(source[i])||!std::isfinite(ref[i])||source[i]<=1e-6||source[i]>1e4||
      ref[i]<=1e-6||ref[i]>1e4)return Result{};
   double q=ref[i]/source[i];
   minq=std::min(minq,q);maxq=std::max(maxq,q);
   err=std::max(err,std::abs(scale/q-1));
 }
 r.lo=maxq*(1-rel_tol);r.hi=minq*(1+rel_tol);
 r.minimax=2*minq*maxq/(minq+maxq);
 r.minimum_max_error=(maxq-minq)/(maxq+minq);
 r.selected_max_error=err;
 r.any_uniform_fit=r.lo<=r.hi;
 r.selected_fit=r.any_uniform_fit&&scale>=r.lo&&scale<=r.hi;
 r.status=!r.any_uniform_fit?Status::NoUniformSolution:
          !r.selected_fit?Status::SelectedScaleIncompatible:
          (!source_pinned||!exact_variant_confirmed)?Status::SourceOrVariantUnconfirmed:
          Status::NecessaryGeometryCompatible;
 return r;
}
} // terra_dimension

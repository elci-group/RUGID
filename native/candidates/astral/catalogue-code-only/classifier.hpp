#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
namespace astral_catalogue {
struct Boundary {
 double lo_hours, hi_hours, dec_min_deg;
 std::string code;
};
struct Constellations {
 std::vector<Boundary> regions;
 bool load(const std::string &path) {
  std::ifstream f(path);std::string s;
  if(!std::getline(f,s)||s!="ra_lo_hours,ra_hi_hours,dec_min_deg,iau3")return false;
  std::vector<Boundary> next;
  while(std::getline(f,s)){
   std::replace(s.begin(),s.end(),',',' ');std::istringstream in(s);Boundary b{};std::string excess;
   if(!(in>>b.lo_hours>>b.hi_hours>>b.dec_min_deg>>b.code)||(in>>excess)||!std::isfinite(b.lo_hours)||!std::isfinite(b.hi_hours)||!std::isfinite(b.dec_min_deg)||b.lo_hours<0||b.lo_hours>=b.hi_hours||b.hi_hours>24||b.dec_min_deg < -90||b.dec_min_deg>90||b.code.size()!=3||(!next.empty()&&b.dec_min_deg>next.back().dec_min_deg))return false;
   next.push_back(b);
  }
  if(next.size()!=357||next.back().lo_hours!=0||next.back().hi_hours!=24||next.back().dec_min_deg!=-90||next.back().code!="Oct"||next.front().code!="UMi")return false;
  regions.swap(next);return true;
 }
 // Requires coordinates ALREADY transformed to the B1875 equator/equinox.
 // For exact source-table boundaries: RA lower inclusive, upper exclusive,
 // Dec lower inclusive; first descending-declination strip wins.
 std::string classify(double ra_hours,double dec_deg) const {
  if(!std::isfinite(ra_hours)||!std::isfinite(dec_deg)||dec_deg< -90||dec_deg>90||regions.empty())return {};
  ra_hours=std::fmod(ra_hours,24.0);if(ra_hours<0)ra_hours+=24.0;if(ra_hours>=24.)ra_hours=0.;
  // Canonicalize only sub-picohour float drift near exact source decimal endpoints.
  double snapped=std::round(ra_hours*10000.)/10000.;if(std::abs(snapped-ra_hours)<=1e-12)ra_hours=snapped;
  if(ra_hours>=24.)ra_hours=0.;
  if(dec_deg==90)return "UMi";if(dec_deg==-90)return "Oct";
  for(const auto &b:regions)
   if(dec_deg>=b.dec_min_deg&&ra_hours>=b.lo_hours&&ra_hours<b.hi_hours)return b.code;
  return {};
 }
};
}

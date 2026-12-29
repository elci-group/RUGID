#pragma once
#include <array>
#include <vector>
#include <string>
#include <memory>
#include <algorithm>
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <cmath>
#include <cstring>
#include <fstream>
#include <numeric>
#include <map>
#include <sstream>
namespace teef_ad {
constexpr unsigned Rate=24,ClipFrames=96,SourceW=512,SourceH=288,WallW=1536,WallH=604;
constexpr size_t SourceBytes=size_t(SourceW)*SourceH*3,WallBytes=size_t(WallW)*WallH*3;
struct MediaContract{
 unsigned width=SourceW,height=SourceH,frames=ClipFrames;
 bool valid()const{return width>=16&&width<=1024&&height>=9&&height<=576&&width*9==height*16&&frames>=6&&frames<=720;}
 size_t pictureBytes()const{if(!valid())throw std::invalid_argument("media contract");return size_t(width)*height*3;}
 static MediaContract env(){MediaContract c;if(auto x=getenv("TEEF_AD_WIDTH"))c.width=unsigned(std::stoul(x));if(auto x=getenv("TEEF_AD_HEIGHT"))c.height=unsigned(std::stoul(x));if(auto x=getenv("TEEF_AD_FRAMES"))c.frames=unsigned(std::stoul(x));if(!c.valid())throw std::invalid_argument("media contract");return c;}
};
using Cue=std::array<std::array<double,3>,16>;
struct Selection{unsigned campaign=0,frame=0;};
inline bool same(Selection a,Selection b){return a.campaign==b.campaign&&a.frame==b.frame;}
inline std::string quoted(const std::string&s){std::string r="'";for(char c:s){if(c=='\'')r+="'\\''";else r+=c;}return r+"'";}
inline std::string adPath(const std::string& dir,unsigned id){char b[20];std::snprintf(b,sizeof(b),"ad%03u.mp4",id);return (std::filesystem::path(dir)/b).string();}
inline uint64_t ticksFromNs(uint64_t ns){ // exact without overflow, no floating-point wall clock drift
 return (ns/1000000000ULL)*Rate+((ns%1000000000ULL)*Rate)/1000000000ULL;
}
class Clock {uint64_t last=0,now=0;bool paused=false,started=false;
public:
 uint64_t mediaNs() const{return now;}
 void sync(uint64_t simNs){if(!started){last=simNs;started=true;return;}if(simNs<last)throw std::invalid_argument("nonmonotonic sim clock");uint64_t step=simNs-last;last=simNs;if(!paused){if(step>UINT64_MAX-now)throw std::overflow_error("media clock");now+=step;}}
 void pause(bool p){paused=p;}
 void seek(uint64_t ns){now=ns;}
};
inline Selection select(uint64_t tick,unsigned slot,unsigned count,unsigned clipFrames=ClipFrames){
 if(!count||count>100||slot>=6||clipFrames<6||clipFrames>720)throw std::invalid_argument("ad schedule");
 uint64_t t=tick+(uint64_t(clipFrames)*slot)/6;return {unsigned((slot+6*(t/clipFrames))%count)+1,unsigned(t%clipFrames)};
}
struct Counters{uint64_t presented=0,held=0,coalesced=0,decodes=0,reopens=0,fallback=0;};
class Slot {
 FILE*pipe_=nullptr;unsigned campaign_=0,ordinal_=UINT32_MAX;bool bad_=false;
 std::vector<uint8_t> frame_;MediaContract contract_{};
 void stop(){if(pipe_){pclose(pipe_);pipe_=nullptr;}}
public:
 Slot()=default;void reserve(size_t n){frame_.reserve(n);}
 void configure(MediaContract c){contract_=c;frame_.resize(c.pictureBytes());}Slot(const Slot&)=delete;Slot&operator=(const Slot&)=delete;
 ~Slot(){stop();}
 const std::vector<uint8_t>&pixels() const{return frame_;}
 const MediaContract& contract()const{return contract_;}
 bool fetch(const std::string&path,Selection sel,bool admitted,MediaContract contract,Counters&stats){
  if(sel.campaign==campaign_&&sel.frame==ordinal_)return !bad_;
  bool reset=campaign_!=sel.campaign||ordinal_==UINT32_MAX||sel.frame<ordinal_;
  if(reset){
   stop();configure(contract);campaign_=sel.campaign;ordinal_=UINT32_MAX;bad_=!admitted;
   if(!bad_){std::string cmd="ffmpeg -nostdin -hide_banner -loglevel error -xerror -threads 1 -i "+quoted(path)+" -map 0:v:0 -an -sn -dn -threads 1 -vf scale="+std::to_string(contract_.width)+":"+std::to_string(contract_.height)+" -frames:v "+std::to_string(contract_.frames)+" -fps_mode passthrough -pix_fmt rgb24 -f rawvideo - 2>/dev/null";pipe_=popen(cmd.c_str(),"r");++stats.reopens;if(!pipe_)bad_=true;}
  }
  // Only current frame is retained; skipping over late frames decodes sequentially,
  // max 96 frames per slot after arbitrary seek, with no unbounded queue.
  if(!bad_){unsigned begin=ordinal_==UINT32_MAX?0:ordinal_+1;for(unsigned i=begin;i<=sel.frame;++i){if(fread(frame_.data(),1,frame_.size(),pipe_)!=frame_.size()){bad_=true;stop();break;}++stats.decodes;}}
  ordinal_=sel.frame;
  if(bad_){std::fill(frame_.begin(),frame_.end(),0);++stats.fallback;}
  return !bad_;
 }
};
inline bool validateClip(const std::string&path,MediaContract contract={}){
 // Metadata must identify a single silent, exactly 96-frame 24 fps H264 stream.
 // The decoder also checks each actual raw frame length and black-clears on failure.
 if(!std::filesystem::is_regular_file(path))return false;
 std::string cmd="ffprobe -v error -show_entries stream=codec_type,codec_name,width,height,pix_fmt,r_frame_rate,avg_frame_rate,nb_frames,sample_aspect_ratio -of default=noprint_wrappers=1 "+quoted(path)+" 2>/dev/null";
 FILE*fp=popen(cmd.c_str(),"r");if(!fp)return false;char b[256];std::string out;while(fgets(b,sizeof(b),fp)&&out.size()<4096)out+=b;int status=pclose(fp);
 auto has=[&](std::string x){return out.find(x+"\n")!=std::string::npos;};
 return status==0&&has("codec_name=h264")&&has("codec_type=video")&&has("width="+std::to_string(contract.width))&&has("height="+std::to_string(contract.height))&&has("pix_fmt=yuv420p")&&has("r_frame_rate=24/1")&&has("avg_frame_rate=24/1")&&has("nb_frames="+std::to_string(contract.frames))&&(has("sample_aspect_ratio=1:1")||has("sample_aspect_ratio=N/A"))&&out.find("codec_type=audio")==std::string::npos;
}
// Strict bounded CSV registry, including quoted brand names with embedded commas.
// The raw media is subsequently independently ffprobed against its own record.
inline std::vector<std::string> csvFields(std::string line){
 std::vector<std::string> ret;std::string field;bool quote=false;
 for(size_t i=0;i<line.size();i++){char c=line[i];if(c=='"'){if(quote&&i+1<line.size()&&line[i+1]=='"'){field+='"';++i;}else quote=!quote;}
  else if(c==','&&!quote){ret.push_back(field);field.clear();}else if(c!='\r')field+=c;}
 if(quote)throw std::invalid_argument("manifest quote");ret.push_back(field);return ret;
}
inline unsigned integer(const std::string&s){if(s.empty()||!std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';}))throw std::invalid_argument("manifest integer");auto v=std::stoul(s);if(v>UINT32_MAX)throw std::invalid_argument("manifest integer range");return unsigned(v);}
inline std::vector<MediaContract> readManifest(const std::string&path,unsigned count,MediaContract fallback){
 if(!count||count>100||!fallback.valid())throw std::invalid_argument("manifest count/profile");std::vector<MediaContract> c(count+1,fallback);if(path.empty())return c;
 if(std::filesystem::file_size(path)>1024*1024)throw std::invalid_argument("manifest bound");std::ifstream in(path);std::string line;if(!std::getline(in,line))throw std::invalid_argument("manifest open");
 auto fields=csvFields(line);std::map<std::string,unsigned> index;for(unsigned i=0;i<fields.size();i++){if(!index.emplace(fields[i],i).second)throw std::invalid_argument("duplicate manifest key");}
 for(auto k:{"id","frames","width","height","fps","codec","pix_fmt","audio_streams"})if(!index.count(k))throw std::invalid_argument(std::string("manifest missing ")+k);
 std::vector<bool> used(count+1);unsigned seen=0;
 while(std::getline(in,line)){
  if(line.empty())continue;auto f=csvFields(line);if(f.size()!=fields.size())throw std::invalid_argument("manifest width");
  auto get=[&](const char*k)->const std::string&{return f.at(index.at(k));};unsigned id=integer(get("id"));if(id==0||id>count||used[id])throw std::invalid_argument("manifest ID");
  auto rate=get("fps");if(rate!="24"&&rate!="24/1"&&rate!="24.0"&&rate!="24.000000")throw std::invalid_argument("manifest FPS");
  if(get("codec")!="h264"||get("pix_fmt")!="yuv420p"||integer(get("audio_streams"))!=0)throw std::invalid_argument("manifest codec");
  MediaContract profile{integer(get("width")),integer(get("height")),integer(get("frames"))};if(!profile.valid())throw std::invalid_argument("manifest media bound");
  if(index.count("duration_s")){double d=std::stod(get("duration_s"));if(!std::isfinite(d)||std::abs(d-profile.frames/24.)>.00001)throw std::invalid_argument("manifest duration mismatch");}
  if(index.count("video")){char b[20];snprintf(b,sizeof(b),"ad%03u.mp4",id);if(std::filesystem::path(get("video")).filename()!=b)throw std::invalid_argument("manifest filename");}
  c[id]=profile;used[id]=true;++seen;
 }
 if(seen!=count)throw std::invalid_argument("incomplete manifest");return c;
}
struct Timeline {
 std::array<std::vector<unsigned>,6> ids;
 std::array<std::vector<uint64_t>,6> prefixes;
 std::array<uint64_t,6> phase{};
 explicit Timeline(const std::vector<MediaContract>&catalog){
  unsigned count=unsigned(catalog.size()-1);if(!count||count>100)throw std::invalid_argument("timeline count");
  unsigned period=count/std::gcd(count,6u);
  for(unsigned s=0;s<6;s++){auto&pre=prefixes[s];pre.push_back(0);for(unsigned k=0;k<period;k++){unsigned id=(s+6*k)%count+1;ids[s].push_back(id);pre.push_back(pre.back()+catalog[id].frames);}
   phase[s]=uint64_t(catalog[ids[s][0]].frames)*s/6;}
 }
 Selection at(uint64_t tick,unsigned slot)const{
  const auto&p=prefixes.at(slot);uint64_t t=(tick%p.back()+phase[slot])%p.back();
  size_t i=size_t(std::upper_bound(p.begin(),p.end(),t)-p.begin()-1);return {ids[slot][i],unsigned(t-p[i])};
 }
 uint64_t findCampaign(unsigned id)const{
  uint64_t end=0;for(auto&p:prefixes)end=std::max(end,p.back());
  for(uint64_t tick=0;tick<end;tick++)for(unsigned k=0;k<6;k++)if(at(tick,k).campaign==id)return tick;
  throw std::logic_error("campaign not on any timeline");
 }
};
class Wall{
 std::string dir_;unsigned count_;MediaContract contract_;std::vector<MediaContract> catalog_;Timeline timeline_;size_t maxPicture_=0;std::array<Slot,6> slots_;
 // Validate lazily only when first requested; known absence stays dark until
 // player/registry recreation rather than nondeterministically changing on disk.
 std::array<int8_t,101> valid_{};
 std::vector<uint8_t> picture_=std::vector<uint8_t>(WallBytes);Cue lights_{};
 uint64_t last_=UINT64_MAX;std::array<Selection,6> active_{};
 static double lin(unsigned u){static const auto lut=[](){std::array<double,256> v{};for(unsigned i=0;i<256;i++){double x=i/255.;v[i]=x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);}return v;}();return lut[u];}
 void compose(){
  std::fill(picture_.begin(),picture_.end(),0);
  // The single physical LED has six logical cells. Top quarter/quarter/half,
  // bottom half/quarter/quarter; original video aspect is always retained.
  const unsigned X0[]={0,WallW/4,WallW/2,0,WallW/2,3*WallW/4},X1[]={WallW/4,WallW/2,WallW,WallW/2,3*WallW/4,WallW};
  for(unsigned k=0;k<6;k++){auto& src=slots_[k].pixels();auto profile=slots_[k].contract();unsigned cw=X1[k]-X0[k],ch=WallH/2;
   unsigned w=cw,h=cw*profile.height/profile.width;if(h>ch){h=ch;w=ch*profile.width/profile.height;}
   unsigned x0=X0[k]+(cw-w)/2,y0=(k>=3?ch:0)+(ch-h)/2;
   for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
    size_t dst=(size_t(y0+y)*WallW+x0+x)*3,srcp=(size_t(y*profile.height/h)*profile.width+x*profile.width/w)*3;
    memcpy(picture_.data()+dst,src.data()+srcp,3);
   }
  }
  // Every emitted composed RGB sample contributes once to its physical sector.
  // The exact 16 means are in linear RGB; no gamma-averaged roundtrip.
  lights_={};constexpr unsigned cells=(WallW/8)*(WallH/2);
  for(unsigned y=0;y<WallH;y++)for(unsigned x=0;x<WallW;x++){unsigned sector=(x/(WallW/8))*2+(y>=WallH/2);size_t j=(size_t(y)*WallW+x)*3;for(unsigned c=0;c<3;c++)lights_[sector][c]+=lin(picture_[j+c]);}
  for(auto&r:lights_)for(double& c:r)c/=cells;
 }
public:
 Counters stats;
 Wall(std::string dir,unsigned campaigns,MediaContract profile={},std::string manifest={}):dir_(std::move(dir)),count_(campaigns),contract_(profile),catalog_(readManifest(manifest,campaigns,profile)),timeline_(catalog_){
 if(!campaigns||campaigns>100||!profile.valid())throw std::invalid_argument("campaign count/profile");
 for(unsigned i=1;i<=count_;i++)maxPicture_=std::max(maxPicture_,catalog_[i].pictureBytes());for(auto&s:slots_)s.reserve(maxPicture_);valid_.fill(-1);}
 const Timeline& timeline()const{return timeline_;}
 const MediaContract& contract()const{return contract_;}
 bool publish(uint64_t mediaNs){uint64_t tick=ticksFromNs(mediaNs);if(tick==last_){++stats.held;return false;}
  if(last_!=UINT64_MAX&&tick>last_&&tick-last_>1)stats.coalesced+=tick-last_-1;
  for(unsigned k=0;k<6;k++){Selection s=timeline_.at(tick,k);auto path=adPath(dir_,s.campaign);auto profile=catalog_[s.campaign];if(valid_[s.campaign]<0)valid_[s.campaign]=validateClip(path,profile);
   slots_[k].fetch(path,s,valid_[s.campaign]>0,profile,stats);active_[k]=s;}
  compose();last_=tick;++stats.presented;return true;
 }
 uint64_t tick()const{return last_;}
 const auto& picture()const{return picture_;}
 const Cue& cue()const{return lights_;}
 const auto& active()const{return active_;}
 size_t pixelBufferBound()const{return 6*maxPicture_+WallBytes;}
 size_t rendererPixelBufferBound()const{return pixelBufferBound()+WallBytes;}
};
}

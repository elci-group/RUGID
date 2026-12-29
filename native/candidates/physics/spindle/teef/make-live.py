"""Graft a live in-process fixture onto the exact SPN1 renderer A/B."""
import pathlib,sys
p=pathlib.Path(sys.argv[1])
s=p.read_text()
def rep(a,b):
    global s
    assert s.count(a)==1, (a,s.count(a))
    s=s.replace(a,b)
rep("namespace teef_spindle_view {",'''extern "C" {
void* rugid_spindle_flag_new();
bool rugid_spindle_flag_advance(void*,size_t,void*,size_t,float*);
void rugid_spindle_flag_free(void*);
}
namespace teef_spindle_view {
struct XYZ {float x,y,z;};
static_assert(sizeof(XYZ)==12 && alignof(XYZ)==alignof(float));
struct LiveFixture {
 void* handle=nullptr;
 ~LiveFixture(){if(handle)rugid_spindle_flag_free(handle);}
 LiveFixture()=default;
 LiveFixture(const LiveFixture&)=delete;
 LiveFixture& operator=(const LiveFixture&)=delete;
};''')
a=s.index(' FILE* file=fopen(path,"rb");')
b=s.index(' const auto& a=Atlas::shared();',a)
s=s[:a]+''' const bool live=path==nullptr;
 LiveFixture fixture;
 std::vector<Pose> poses;
 if(live){
   fixture.handle=rugid_spindle_flag_new();
   if(!fixture.handle)return 189;
 } else {
   FILE* file=fopen(path,"rb");if(!file)return 190;
   const bool valid=decode(file,poses);fclose(file);
   if(!valid)return 191;
 }
'''+s[b:]
rep('W,H,poses.size(),Triangles,baseTris);','W,H,live?size_t(Frames):poses.size(),Triangles,baseTris);\n printf("pose_source=%s\\n",live?"linked-rust-fixed-step":"spn1-reference");')
old='const unsigned index=selected[j];const auto& pose=poses[index];const auto& w=pose.weather;'
rep(old,'''const unsigned index=selected[j];
    Pose current;
    if(live){
       std::vector<XYZ> xyz(NX*NY);
       float weather[4];
       if(!rugid_spindle_flag_advance(fixture.handle,index,xyz.data(),xyz.size(),weather))return 188;
       current.weather={weather[0],weather[1],weather[2],weather[3]};
       current.v.reserve(xyz.size());
       for(const auto& p:xyz)current.v.push_back({p.x,p.y,p.z});
    }
    const auto& pose=live?current:poses[index];const auto& w=pose.weather;''')
p.write_text(s)
p=pathlib.Path(sys.argv[2])
s=p.read_text()
needle=' if(argc==4&&std::string(argv[1])=="spindle-weather-proof")'
assert s.count(needle)==1
p.write_text(s.replace(needle,''' if(argc==3&&std::string(argv[1])=="spindle-weather-live")return teef_spindle_view::benchmark(display,frame,g,nullptr,argv[2]);
'''+needle))

#pragma once
// Purely visual fixed-tick state. No root movement, force or gameplay authority.
namespace teef_loco {
constexpr float walkDuty=.575f,jogDuty=.414f,walkStride=1.2998f,jogStride=1.8578f;
constexpr float walkClearance=.095f,jogClearance=.166f;
inline float smooth(float x){x=clamp(x);return x*x*(3-2*x);}
struct Foot{V anchor{},from{},dest{},point{};float elapsed=0,duration=.35f;bool swing=false;};
struct State {
 Foot foot[2];V prev{},heading{0,0,1};float speed=0,blend=0,phase=0,reaction=0;unsigned next=0;bool ready=false;
 void reset(const Park&w,V root,V dir){*this=State{};ready=true;prev=root;heading=dir.normal();for(int k=0;k<2;k++){auto&f=foot[k];f.anchor=root+heading.side()*(k?.09f:-.09f);f.anchor.y=w.floor(f.anchor);f.point=f.anchor;}}
 void tick(const Park&w,V root,V dir,float dt,float surprise=0){
  if(!ready||(root-prev).span()>1.25f){reset(w,root,dir);return;}
  if(dt<=0||dt>.05f)return;V vel=(root-prev)/dt;vel.y=0;float raw=min(4.0f,vel.span());prev=root;
  speed+=clamp(raw-speed,-dt*7.f,dt*7.f);blend+=clamp(smooth((speed-1.84f)/.9f)-blend,-dt*2.5f,dt*2.5f);
  dir.y=0;dir=dir.normal();float angle=atan2f(cross(heading,dir).y,heading.dot(dir));
  float spin=clamp(angle,-dt*5.f,dt*5.f);heading=(heading*cosf(spin)+cross(Y,heading)*sinf(spin)).normal();
  reaction+=clamp(clamp(surprise)-reaction,-dt*2.8f,dt*5.f);
  float stride=mix(walkStride,jogStride,blend),duty=mix(walkDuty,jogDuty,blend);
  phase+=raw*dt/stride;phase-=floorf(phase);
  for(int k=0;k<2;k++){auto&f=foot[k];if(!f.swing)continue;
    f.elapsed+=dt;float u=clamp(f.elapsed/f.duration);float s=smooth(u);f.point=f.from+(f.dest-f.from)*s;f.point.y=w.floor(f.point)+mix(walkClearance,jogClearance,blend)*sq(sinf(pi*u));
    if(u>=1){f.swing=false;f.anchor=f.dest;f.point=f.anchor;}
  }
  // Stance feet stay world-fixed; schedule a bounded swing when current
  // anchor is lagging the root or turn is bringing the stance width around.
  // Allow run overlap only if prior swing will finish shortly.
  for(int j=0;j<2;j++){int k=(next+j)%2;auto&f=foot[k];auto&o=foot[1-k];if(f.swing)continue;
    V neutral=root+heading.side()*(k?.09f:-.09f);
    float err=(neutral-f.anchor).span();float lag=(neutral-f.anchor).dot(heading);
    float trigger=mix(.16f,.18f,blend),duration=clamp(stride*(1-duty)/max(.75f,speed),.17f,mix(.29f,.20f,blend));
    bool finish=raw<.07f&&speed<.13f&&err>.14f;
    if(!(err>trigger&&(raw>.07f||fabsf(angle)>.25f)||finish))continue;
    if(o.swing&&(blend<.80f||o.elapsed<o.duration*.72f))continue;
    f.from=f.point;f.dest=neutral+vel*(finish?0:duration)+heading*(finish?0:mix(.19f,.25f,blend));
    V delta=f.dest-root; delta.y=0;float cap=max(.32f,speed*duration+.27f);if(delta.span()>cap)f.dest=root+delta*(cap/delta.span());
    f.dest.y=w.floor(f.dest);f.elapsed=0;f.duration=finish?.30f:duration;f.swing=true;next=1-k;
    (void)lag;
  }
 }
};
inline bool enabled(){static bool v=[](){const char*e=getenv("TEEF_WALK_CONTACT");return e&&e[0]=='1'&&!e[1];}();return v;}
}

#pragma once
// Fictional TEEF gameplay vehicle classes. MPH values are game limits, not real road advice.
namespace teef_riding {
enum class Vehicle : unsigned { Stock, City, Modified };
constexpr float mphToMps=0.44704f;
constexpr float mpsToMph=1.f/mphToMps;
struct Profile { const char* name; float mph; float acceleration; };
constexpr Profile profiles[]={{"STOCK E-BIKE",40,1},{"CITY BIKE",18,.52f},{"MODDED E-BIKE",65,1.26f}};
inline const Profile& profile(Vehicle v){return profiles[unsigned(v)%3];}
inline float cap(Vehicle v){return profile(v).mph*mphToMps;}
inline Vehicle next(Vehicle v){return Vehicle((unsigned(v)+1)%3);}
inline float npcTarget(bool busy,bool heavy=false){return (busy?12.f:heavy?18.f:20.f)*mphToMps;}
inline float npcAdvance(float speed,float desired,float dt,float maximum){return clamp(speed+clamp((desired-speed)*2.f,-5.f,2.7f)*dt,0.f,maximum);}
inline float postureSpeed(float speed){const float t=clamp(speed/(40.f*mphToMps));return t*t*(3-2*t);}
}

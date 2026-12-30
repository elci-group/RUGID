#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// SI. Wheel order FL FR RL RR. Knots at 0, 0.5, 1 and 2 times scale,
// extended linearly above the last knot. Zero force at zero displacement.
typedef struct { double scale, half, full, twice; } Curve;
typedef struct {
    Curve spring, compression, rebound, tyre;
    double mass, ratio, bump, droop, stop, heat_capacity, cooling;
} Corner;
typedef struct {
    double mass, pitch_inertia, roll_inertia, height, front, rear, track[2], bar[2];
    Corner wheel[4];
} Setup;
typedef struct {
    double q[7], v[7], heat[4]; // heave, nose up, left up, four hub heights, excess K
} State;
typedef struct {
    double road[4], ax, ay, payload, health[4]; // payload at CG, damper health 0..1
} Input;
typedef struct {
    double normal[4], travel[4], support[4], power[4], acceleration[7];
} Output;
enum Profile { COMFORT, SPORT, VAN, OFFROAD, BUS, TRACK };
int boing_preset(unsigned id, Setup *config);
// One common clock. Input interpolates across dt. Returns zero on rejection.
// On failure both state and endpoint output are unchanged.
int boing_step(const Setup*, State*, const Input*, const Input*, double dt, Output*);
// Pure aerodynamic downward axle loads in newtons, independently interpolated.
int boing_step_aero(const Setup*,State*,const Input*,const Input*,double,Output*,double,double,double,double);
#ifdef __cplusplus
}
#endif

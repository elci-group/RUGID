"""Generic 4-stroke passenger engine model. SI throughout. No audio synthesis."""
import math
from dataclasses import dataclass
TAU=2*math.pi
ORDER=(0,2,3,1)
TDC=(0,math.pi,math.pi,0)
@dataclass(frozen=True)
class Profile:
    name:str; bore:float; stroke:float; rod:float; inertia:float; max_rpm:float; max_torque:float
PROFILES=(Profile("generic_hatchback_i4",.076,.083,.139,.19,6500,155),
          Profile("generic_police_i4_turbo",.086,.086,.145,.24,6500,340))
def geometry(p,theta,c):
    a=theta+TDC[c]; r=p.stroke/2
    y=r*math.sin(a); z=r*math.cos(a)
    return y,z,z+math.sqrt(p.rod*p.rod-y*y)
def phase(theta,c):
    return (theta-ORDER.index(c)*math.pi)%(4*math.pi)
def lift(theta,c,which):
    # Between approximate overlap-free opening and closing, metres.
    q=phase(theta,c)
    d=(q-(2*math.pi if which=="intake" else math.pi))%(4*math.pi)
    return .009*math.sin(d)**2 if d<math.pi else 0.
def combustion(p,theta,rpm,throttle):
    # Calibrated abstract gas torque: peak 2 x mean, normalized over 720 degrees.
    speed=max(0,min(1,rpm/p.max_rpm))
    curve=max(0,1-.65*((speed-.55)/.55)**2)
    wave=sum(4*math.sin(phase(theta,c))**2 for c in ORDER if phase(theta,c)<math.pi)
    return p.max_torque*curve*throttle*wave/2
def step(p,theta,omega,dt,throttle,load,starter=False):
    assert 0<dt<=.002 and 0<=throttle<=1 and load>=0 and omega>=0
    rpm=omega*60/TAU
    gas=combustion(p,theta,rpm,throttle) if rpm>=200 else 0.
    start_torque=45. if starter and rpm<700 else 0.
    drive=gas+start_torque
    friction=3+.025*omega
    applied_load=min(load+friction,drive+p.inertia*omega/max(dt,1e-12))
    new=max(0,omega+dt*(drive-applied_load)/p.inertia)
    cap=p.max_rpm*TAU/60
    brake=max(0,(new-cap)*p.inertia/dt); new=min(new,cap)
    applied_load+=brake
    delta=dt*(omega+new)/2
    t1=theta+delta
    # crank energy balance exact for midpoint work given piecewise-constant torque.
    shaft_work=(drive-applied_load)*delta
    out={"theta":t1,"omega":new,"rpm":new*60/TAU,"combustion_nm":gas,
         "starter_nm":start_torque,"shaft_nm":drive-applied_load,"load_nm":applied_load,"shaft_work_j":shaft_work,
         "energy_residual_j":.5*p.inertia*(new*new-omega*omega)-shaft_work,"events":[]}
    for i in range(math.floor(theta/math.pi)+1, math.floor(t1/math.pi)+1):
        if gas<=0: continue
        out["events"].append({"event":"combustion","cylinder":ORDER[i%4]+1,
            "fractional_step":(i*math.pi-theta)/delta,"rpm":out["rpm"],
            "load_fraction":throttle,"torque_nm":gas,"audible_source":"external_sound_adapter"})
    return out
def traction_force(shaft_torque_nm, overall_ratio, efficiency, wheel_radius_m, grip_limit_n):
    """External drivetrain adapter; bounded signed tyre force, Newtons."""
    assert overall_ratio>=0 and 0<=efficiency<=1 and wheel_radius_m>0 and grip_limit_n>=0
    f=shaft_torque_nm*overall_ratio*efficiency/wheel_radius_m
    return max(-grip_limit_n,min(grip_limit_n,f))
if __name__=="__main__":
    import json
    tests={}
    for p in PROFILES:
        theta=0.; omega=900*TAU/60; err=0.; rod=0.; events=0; prev=theta
        for i in range(20000):
            throttle=(1+math.sin(i/3000))/2
            v=step(p,theta,omega,.001,throttle,20)
            err=max(err,abs(v["energy_residual_j"]))
            assert all(math.isfinite(x) for x in (v["omega"],v["theta"],v["shaft_nm"]))
            theta=v["theta"]; omega=v["omega"]
            assert theta>=prev and 0<=v["rpm"]<=p.max_rpm+1e-9
            prev=theta; events+=len(v["events"])
            for c in range(4):
                y,z,h=geometry(p,theta,c)
                rod=max(rod,abs(math.hypot(y,h-z)-p.rod))
                assert 0<=lift(theta,c,"intake")<=.009 and 0<=lift(theta,c,"exhaust")<=.009
        assert rod<1e-12 and err<1e-9 and events>10
        assert combustion(p,0,1000,0)==0
        assert lift(1.5*math.pi,0,"exhaust")>.008 and lift(2.5*math.pi,0,"intake")>.008
        start=step(p,0.,0.,.001,0.,0.,True)
        assert start["omega"]>0 and start["starter_nm"]>0
        assert traction_force(100,10,.9,.3,1000)==1000
        tests[p.name]={"steps":20000,"events":events,"max_energy_residual_j":err,"rod_max_error_m":rod}
    print(json.dumps(tests,indent=2))

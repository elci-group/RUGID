import json, hashlib, csv
from pathlib import Path
import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
P=Path(__file__).resolve().parent
receipt=json.loads((P/'mesh-receipt.json').read_text())
fig,axs=plt.subplots(3,1,figsize=(12,9),layout='constrained')
stats={}
for ax,name,nx,ny,nu in zip(axs,['empty','coarse','fine'],[240,240,360],[90,90,135],[.06,.06,.09]):
 a=np.fromfile(P/f'{name}-field.bin',np.float32).reshape(ny,nx,4)
 mask=a[:,:,3].astype(bool);u=a[:,:,0];v=a[:,:,1]
 speed=np.hypot(u,v)
 speed=np.ma.masked_where(mask,speed)
 dx=18/nx;x=-7+(np.arange(nx)+.5)*dx;y=-3.375+(np.arange(ny)+.5)*dx
 pos=np.meshgrid(x,y)
 upstream=(pos[0]>-5)&(pos[0]<-3.8)&(abs(pos[1])<.4)&~mask
 wake=(pos[0]>2.8)&(pos[0]<4)&(abs(pos[1])<.4)&~mask
 im=ax.pcolormesh(x,y,speed/.035,vmin=0,vmax=2.3,cmap='turbo',shading='nearest')
 ax.contourf(x,y,mask,levels=[.5,1.5],colors=['#101820'])
 step=max(2,int(nx/90))
 ax.quiver(x[::step],y[::step],np.ma.masked_where(mask,u)[::step,::step],np.ma.masked_where(mask,v)[::step,::step],scale=1.9,color='white',alpha=.6,width=.001)
 hist=np.genfromtxt(P/f'{name}-history.csv',delimiter=',',names=True)
 st={'grid':[nx,ny],'fluid_nodes':int((~mask).sum()),'tau':.5+3*nu,'viscosity_lattice':nu,'target_mean_u_lattice':.035,'nominal_re_vehicle_length_based':.035*(4.79007/dx)/nu,'max_mach_lattice':float(hist['max_speed'].max()*np.sqrt(3)),'steps':int(hist['step'][-1]), 'maximum_logged_mass_relative_error':float(hist['mass_relative_error'].max()),'final_relative_field_change_500_steps':float(hist['field_relative_l2_per_500steps'][-1]),'final_density_range':[float(hist['rho_min'][-1]),float(hist['rho_max'][-1])], 'final_mean_u':float(hist['mean_u'][-1]),'upstream_centre_mean_u':float(u[upstream].mean()),'wake_centre_mean_u':float(u[wake].mean()),'relative_wake_speed':float(u[wake].mean()/u[upstream].mean()), 'finite':bool(np.isfinite(a).all()), 'field_sha256':hashlib.sha256((P/f'{name}-field.bin').read_bytes()).hexdigest(),'maximum_obstacle_speed_stored':float(speed.filled(0)[mask].max())}
 stats[name]=st
 ax.set(title=f'{name.upper()}  •  {nx} × {ny}  •  {st["steps"]:,} steps  •  centre wake/upstream velocity: {st["relative_wake_speed"]:.3f}',ylabel='Lateral (m)',xlim=(-7,11),ylim=(-3.375,3.375),aspect='equal')
 ax.set_xlabel('Distance (m; visual geometry only)  –  Air moves left to right')
fig.colorbar(im,ax=axs,label='Computed speed / target mean speed',shrink=.85)
fig.suptitle('TEEF • LUMEN26  |  Numerical wind-tunnel pilot\n2-D projected geometry / low-Re lattice flow • not full-car CFD',fontsize=15,fontweight='bold')
fig.savefig(P/'LUMEN26-flow-field.png',dpi=130)
(P/'flow-receipt.json').write_text(json.dumps({'mesh':receipt,'numerics':stats,'status':'2D_NUMERICAL_PILOT_ONLY','limits':['Periodic channel repeats car section, not inlet/outlet wind tunnel; forcing feedback fixes volume mean.','Actual projected plan-view mesh, not cross-section, 3-D geometry, moving ground or spinning tyres.','Low illustrative lattice Reynolds, not full-scale real air.','Momentum exchange in lattice force units not physical N or calibrated Cd/Cl. No downforce or track performance derivable.','Coarse/fine agreement is a precision check only; no validation against real wind tunnel.']},indent=2))
print(json.dumps(stats,indent=2))

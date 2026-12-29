// D2Q9 BGK lattice Boltzmann, stationary half-way bounce-back obstacle/walls,
// periodic streamwise section and a body-force controller fixing mean flow.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <string>
#include <vector>
using namespace std;
constexpr int ex[9]={0,1,0,-1,0,1,-1,-1,1},ey[9]={0,0,1,0,-1,1,1,-1,-1},opp[9]={0,3,4,1,2,7,8,5,6};
constexpr double w[9]={4./9,1./9,1./9,1./9,1./9,1./36,1./36,1./36,1./36};
int main(int argc,char**argv){
 int nx=atoi(argv[1]),ny=atoi(argv[2]),steps=atoi(argv[3]); double nu=atof(argv[4]),target=atof(argv[5]),tau=.5+3*nu,omega=1/tau;
 string input=argv[6],prefix=argv[7]; int N=nx*ny;
 vector<uint8_t> mask(N),car(N); ifstream in(input,ios::binary);in.read((char*)car.data(),N);if(in.gcount()!=N)return 2;mask=car;
 if(argc>8)fill(mask.begin(),mask.end(),0);
 for(int x=0;x<nx;++x)mask[x]=mask[(ny-1)*nx+x]=1;
 vector<array<double,9>> f(N),next(N);
 vector<array<int,9>> dest(N);
 vector<double> u(N),v(N),rho(N),prevu(N),prevv(N);
 int nf=0;long long obslinks=0;
 for(int y=1;y<ny-1;y++)for(int x=0;x<nx;x++){
   int i=y*nx+x;if(mask[i])continue;nf++;
   double ux=target*6.*(double(y-.5)/(ny-2))*(1.-double(y-.5)/(ny-2));
   for(int q=0;q<9;q++){
    double p=ex[q]*ux;f[i][q]=w[q]*(1+3*p+4.5*p*p-1.5*ux*ux);
    int j=(y+ey[q])*nx+(x+ex[q]+nx)%nx;
    dest[i][q]=j;if(mask[j]&&car[j])obslinks++;
   }
 }
 double previousRaw=0,previousForce=0,previousOb=0,previousWall=0,previousMass=0,maxBudgetResidual=0, Fx=.000001, totalmass=nf, maxmassdrift=0, error=0;
 ofstream probe(prefix+"-last100.csv");probe<<"step,raw_momentum,obstacle_momentum_x,wall_momentum_x,force,mass,momentum_residual\n";ofstream hist(prefix+"-history.csv");hist<<"step,mean_u,force,mass_relative_error,rho_min,rho_max,max_speed,field_relative_l2_per_500steps,obstacle_momentum_x,obstacle_momentum_y,wall_momentum_x,total_raw_momentum_x,raw_momentum_balance_previous_step\n";
 for(int step=1;step<=steps;step++){
  double sumu=0,sm=0,maxvel=0,minrho=1e9,maxrho=0,Fobx=0,Foby=0,Fwallx=0,raw=0;
  for(int i=nx;i<N-nx;i++){if(mask[i])continue;auto &a=f[i];
    double r=0,mx=0,my=0;for(int q=0;q<9;q++){r+=a[q];mx+=a[q]*ex[q];my+=a[q]*ey[q];}
    raw+=mx;double ux=mx/r+.5*Fx,uy=my/r, usq=ux*ux+uy*uy;
    if(!isfinite(r)||!isfinite(usq)||r<.7||r>1.3||usq>.12*.12){cerr<<"Unstable step="<<step<<" density="<<r<<" speed="<<sqrt(usq)<<"\n";return 4;}
    rho[i]=r;u[i]=ux;v[i]=uy;sumu+=ux;sm+=r;minrho=min(minrho,r);maxrho=max(maxrho,r);maxvel=max(maxvel,sqrt(usq));
    for(int q=0;q<9;q++){double eu=ex[q]*ux+ey[q]*uy, eq=w[q]*r*(1+3*eu+4.5*eu*eu-1.5*usq);
     double guo=w[q]*(1-.5*omega)*r*Fx*(3*(ex[q]-ux)+9*eu*ex[q]);
     double post=a[q]-omega*(a[q]-eq)+guo;int j=dest[i][q];
     if(mask[j]){next[i][opp[q]]=post;if(car[j]){Fobx+=2*post*ex[q];Foby+=2*post*ey[q];}else Fwallx+=2*post*ex[q];}
     else next[j][q]=post;
    }
  }
  double balance=step>1?raw-previousRaw-previousForce*previousMass+previousOb+previousWall:0;maxBudgetResidual=max(maxBudgetResidual,abs(balance));previousRaw=raw;previousForce=Fx;previousOb=Fobx;previousWall=Fwallx;previousMass=sm;double mu=sumu/nf,drift=abs(sm/nf-1);maxmassdrift=max(maxmassdrift,drift);
  if(step>steps-100)probe<<setprecision(15)<<step<<","<<raw<<","<<Fobx<<","<<Fwallx<<","<<Fx<<","<<sm<<","<<balance<<"\n";
  if(step%500==0||step==1||step==steps){
   double dif=0,mag=0;for(int i=0;i<N;i++)if(!mask[i]){dif+=pow(u[i]-prevu[i],2)+pow(v[i]-prevv[i],2);mag+=u[i]*u[i]+v[i]*v[i];}
   error=sqrt(dif/mag);prevu=u;prevv=v;
   hist<<setprecision(13)<<step<<','<<mu<<','<<Fx<<','<<drift<<','<<minrho<<','<<maxrho<<','<<maxvel<<','<<error<<','<<Fobx<<','<<Foby<<','<<Fwallx<<','<<raw<<','<<balance<<'\n';
  }
  // Slow integral controller: target volume mean maintained, not open-boundary freestream.
  Fx=clamp(Fx+0.0000008*(target-mu),-0.00005,0.00005);
  f.swap(next);
 }
 ofstream f_out(prefix+"-field.bin",ios::binary);for(int i=0;i<N;i++){float out[4]={(float)u[i],(float)v[i],(float)rho[i],(float)mask[i]};f_out.write((char*)out,sizeof out);}
 cout<<"nx="<<nx<<" ny="<<ny<<" fluid="<<nf<<" no-slip obstacle links="<<obslinks<<" tau="<<tau<<" nu="<<nu<<" completed="<<steps<<" mass_drift_max="<<maxmassdrift<<" momentum_budget_residual_max="<<maxBudgetResidual<<" last_field_L2="<<error<<"\n";
}

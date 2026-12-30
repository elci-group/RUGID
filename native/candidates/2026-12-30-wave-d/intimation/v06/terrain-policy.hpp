// Included in ri namespace; neutral ordinary stepping terrain control.
struct Patch {bool valid=false;double y=0,rough=0,slope=0;std::array<double,9> profile{};};
struct GroundControl {
 Floor expected; double deadband=.003,delay=.155,maxShift=.065;
 Patch patch(const Floor&f,P q,double yaw)const{
  Patch p;p.y=f(q.x,q.z);double sx=0,sz=0;int i=0;double sx2=0,sz2=0;
  for(double z:{-.09,.045,.18})for(double x:{-.045,0.,.045}){P d=rotate({x,0,z-.045},yaw);double h=f(q.x+d.x,q.z+d.z);p.profile[i++]=h;if(!std::isfinite(h)||!std::isfinite(p.y))return {};sx+=x*h;sz+=(z-.045)*h;sx2+=x*x;sz2+=(z-.045)*(z-.045);}
  double a=sx/sx2,b=sz/sz2,c=0;for(auto h:p.profile)c+=h/9;double err=0;i=0;
  for(double z:{-.135,0.,.135})for(double x:{-.045,0.,.045}){err=std::max(err,std::abs(p.profile[i++]-c-a*x-b*z));}
  p.rough=err;p.slope=std::hypot(a,b);p.valid=p.slope<=.26&&err<=.026&&std::abs(c-p.y)<.055;return p;
 }
 // Score a small reachable landing neighborhood before toe-off. Actual headless
 // solver independently decides reach/corridor. Candidate spacing is an art parameter.
 bool select(const Floor&f,P base,double yaw,P&out)const{
  double best=1e9;bool found=false;
  for(double z:{0.,-.025,.025,-.05,.05})for(double x:{0.,-.022,.022,-.044,.044,-.065,.065}){
   if(std::hypot(x,z)>maxShift+1e-9)continue;
   P q=base+rotate({x,0,z},yaw);auto a=patch(f,q,yaw);
   if(!a.valid)continue;
   double cost=3.8*a.rough+.007*a.slope+.055*std::hypot(x,z);
   if(cost<best-1e-12){best=cost;out=q;found=true;}
  }return found;
 }
 double discrepancy(const Patch&a,const Patch&b)const{
  double e=0;for(int j=0;j<9;j++)e=std::max(e,std::abs(a.profile[j]-b.profile[j]));return e;
 }
};

#define main historical_capture_main
#include "play.cpp"
#undef main
// Controlled native free-ride capture, not a replay of cinematics.
// No gameplay state writes after each initial class/reset.
// Camera tracks the moving body solely for review of hands and axle.
int main(int argc,char**argv){
  bool video=argc>1&&std::string(argv[1])=="video";
  int res=argc>2?atoi(argv[2]):2;
  FILE* raw=nullptr;
  if(video){raw=fdopen(dup(1),"wb");if(!raw)return 4;dup2(2,1);}
  if(!teef_human::load())return 42;
  Park w; w.load(); // exact native asset loading
  Game g(w); Frame f(w,true); f.resolution(res); f.useLuminar=true; f.useLuminarMoving=true;
  FILE* csv=fopen("review-state.csv","wb"); if(!csv)return 3;
  fprintf(csv,"class,tick,x,y,z,vx,vy,vz,yaw,roll,pitch,steer,travel,mode,score,contact\n");
  for(int cls=0;cls<3;cls++){
    g.reset(0);g.r.vehicle=teef_riding::Vehicle(cls);g.skin=0;
    Controls prev{};
    for(int j=0;j<240;j++){
      Controls c;c.gas=j<150?.36f:.12f;
      c.turn=j<100?0:(j<170?.19f:-.14f);
      if(j%4==0){g.button(c,prev);prev=c;}
      g.tick(c);
      if(g.mode!=FREE||g.fight.active||g.inBikeTransition())return 60;
      auto &b=g.r;
      fprintf(csv,"%d,%d,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%.9g,%d,%d,%d\n",cls,j,b.p.x,b.p.y,b.p.z,b.v.x,b.v.y,b.v.z,b.yaw,b.roll,b.pitch,b.steer,b.travel,int(g.mode),g.score,int(b.grounded));
      if(j%5!=4)continue;
      const bool snapshot=(j==59||j==159||j==219);
      if(!video&&!snapshot)continue;
      const V forward=b.facing(),side=forward.side();
      // Both bar ends shown from front-oblique; changing lateral side
      // across the class cuts, with a higher near-front grip view.
      float lateral=(cls==1?-2.45f:2.45f);
      float leading=j<120?1.65f:2.0f;
      f.surveyCam=true;f.surveyEye=b.p+side*lateral+forward*leading+Y*(j<120?1.77f:2.17f);
      f.surveyTarget=b.p+Y*.87f;
      f.draw(g);
      if(video&&fwrite(f.image.data(),4,f.image.size(),raw)!=f.image.size())return 5;
      if(snapshot){char file[128];snprintf(file,sizeof file,"class%d-tick%d.ppm",cls,j);
        if(!video){FILE* im=fopen(file,"wb");if(!im)return 6;fprintf(im,"P6\n%d %d\n255\n",f.width,f.height);
        std::vector<unsigned char> row(3*f.width);for(int y=0;y<f.height;y++){for(int x=0;x<f.width;x++){auto u=f.image[y*f.width+x];row[3*x]=u&255;row[3*x+1]=(u>>8)&255;row[3*x+2]=(u>>16)&255;}if(fwrite(row.data(),1,row.size(),im)!=row.size())return 6;}fclose(im);}
        fprintf(stderr,"snapshot cls%d tick%d mps %.3f Luminar %d rays %d tris %zu\n",cls,j,b.v.span(),f.useLuminar,f.traces,f.tris.size());}
    }
  }
  fclose(csv);if(raw&&fclose(raw))return 7;
  return 0;
}

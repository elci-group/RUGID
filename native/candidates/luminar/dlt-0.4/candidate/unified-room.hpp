struct Room{
 std::vector<Panel> panels;std::vector<V> tint;std::vector<unsigned> roles;std::vector<Beam> beams;
 void panel(Dir c,Dir u,Dir v,Material m,V t,unsigned role,unsigned grid=32,unsigned medium=0){panels.push_back({c-u*.5-v*.5,u,v,m,medium,grid});tint.push_back(t);roles.push_back(role);}
 Room(bool blocked=false,bool wet=true){
  Material wall{{.65,.65,.65},{},{},.9,1.45}, mirror{{.03,.03,.03},{.88,.88,.88},{},0,1.45},glass{{.015,.015,.015},{.04,.04,.04},{.78,.91,.85},0,1.52}, black{{.02,.02,.02},{},{},1,1.45};
  panel({-3,1.5,0},{2.5,0,2.5},{0,3,0},mirror,{125,139,151},72);
  panel({3,1.5,0},{2.5,0,2.5},{0,3,0},mirror,{125,139,151},72);
  // Medium 1 is a closed plate, with both major faces and all four sides.
  Dir u{2.4*std::cos(.35),0,2.4*std::sin(.35)},v{0,3,0},thick{-.4*std::sin(.35),0,.4*std::cos(.35)},c{-7.5,1.5,0};
  panel(c-thick*.5,u,v,glass,{77,149,128},72,32,1);
  panel(c+thick*.5,u,v,glass,{77,149,128},72,32,1);
  panel(c-u*.5,thick,v,glass,{77,149,128},72,16,1);
  panel(c+u*.5,thick,v,glass,{77,149,128},72,16,1);
  panel(c-v*.5,u,thick,glass,{77,149,128},72,16,1);
  panel(c+v*.5,u,thick,glass,{77,149,128},72,16,1);
  // Independent wall panels: detector receives only spatially resolved ray intersections.
  panel({-7.5,2.1,5},{5.5,0,0},{0,4.2,0},wall,{190,198,188},68,64);
  panel({3,2.1,5},{5.5,0,0},{0,4.2,0},wall,{190,198,188},68,64);
  panel({8,2.1,5},{4.5,0,0},{0,4.2,0},wall,{190,198,188},68,64);
  // Wet material from existing TexMat-DLT cooking; compare same material dry.
  auto m=fromCooked({.36,.31,.26},.6,wet?1:0,false);
  panel({8,0,0},{4,0,0},{0,0,6},m,{130,120,109},71,64);
  panel({-2,0,.5},{15,0,0},{0,0,13},black,{63,67,75},71,32);
  panel({0,1.5,blocked?0.:3.5},{0,0,2.2},{0,3.0,0},black,{82,87,94},72);
  // 3 independent finite collimated aperture beams. Source 0 must reflect twice, source 1 refract twice,
  // source 2 reflects off pavement toward its detector at z=5.
  beams.push_back({{-3.65,1.0,-5},{1.3,0,0},{0,1,0},{0,0,1},{15,7,2},48});
  beams.push_back({{-8.10,1.0,-5},{1.2,0,0},{0,1,0},{0,0,1},{3,12,17},48});
  beams.push_back({{7.35,3,-4.5},{1.3,0,0},{0,.5,0},{0,-.6,1},{18,13,5},48});
 }
};

#pragma once
#ifndef POLLO_PS4
static int liveTrafficContactQA(){
 using namespace teef_east;
 const auto& a=Atlas::shared();const auto& t=TerrainLayer::shared();
 if(!a.ready||!t.ready)return 141;
 int road=-1;for(auto id:a.atlasRoads)if(a.shapes[id].key=="OS3312754"){road=id;break;}
 if(road<0)return 142;const auto& link=a.shapes[road];
 const auto& cat=vehicle_contact::contactCatalog();
 if(cat.complete!=1000)return 143;
 RegionalRide hit,miss;V forward{};V start=link.sample(13.f,forward);start=start-forward.side()*1.72f;
 const auto ground=t.sample(start);if(!ground.valid)return 144;start.y=ground.h;
 for(auto* p:{&hit,&miss}){
   p->active=p->liveReady=true;p->road=road;p->along=13.f;p->p=start;p->facing=forward;
   if(!RegionalBikePhysics::start(t,p->liveBody,start,forward))return 145;
   p->liveBody.v=forward*8.f;p->adaptive.recruit=100.f;
 }
 V npc=link.sample(27.f,forward);npc=npc-forward.side()*1.72f;npc.y=t.sample(npc).h+.10f;
 auto& actor=hit.adaptive.traffic[0];
 actor={road,true,false,27.f,0.f,npc,forward*-1.f,{},847,npc,rugid_tough::Saloon};
 actor.birthRoad=road;actor.exhausted=true;
 unsigned found=0;
 for(int i=0;i<320;i++){
    Controls c{};c.gas=.72f;
    hit.liveTick(a,c);miss.liveTick(a,c);
    if(hit.liveContacts&&hit.lastImpact>1.0f){found=i;break;}
 }
 fprintf(stderr,"world contact state hit=%.2f %.2f actor=%.2f %.2f control=%.2f %.2f game_contacts=%u last=%.3f tick=%u\n",hit.p.x,hit.p.z,npc.x,npc.z,miss.p.x,miss.p.z,hit.liveContacts,hit.lastImpact,found);
 if(!found||hit.lastImpact<1.f||actor.contacts==0||actor.serial!=847)return 146;
 const float speedHit=hit.bodyPhysics().v.dot(forward),speedMiss=miss.bodyPhysics().v.dot(forward);
 if(speedMiss-speedHit<1.5f||actor.impactVelocity.span()<.02f||(hit.p-npc).span()<1.25f)return 147;
#ifdef TEEF_ZONAL_CRUMPLE
 unsigned damaged=0;float dent=0;for(float d:actor.damage.depths()){if(d>0.000001f){++damaged;dent=d;}}
 printf("live_zonal_crumple zones=%u depth_m=%.5f updates=%u\n",damaged,dent,actor.damage.lastContact);
 if(damaged!=1||actor.damage.lastContact!=1||!(dent>0.000001f)||actor.damage.zoneDiffCount()!=1)return 148;
 printf("ram_patch slots=%zu payload_bytes=%zu pristine_payload=0 actor_inline_bytes=%zu\n",
    actor.damage.zoneDiffCount(),actor.damage.zoneDiffBytes(),sizeof(actor.damage));
#ifdef TEEF_STRUCTURAL_MOUNTS
 const auto m=actor.damage.lastMount();
 printf("vehicle_mount_probe revision=%u broken=%u detached=%u cracked=%u joint_peak_N_per_mm=%.3f spent_J=%.3f\n",
    m.revision,m.broken,m.detached,m.cracked,m.maximumNPerMM,m.usedJ);
 if(!m.revision||!(m.maximumNPerMM>0)||!(m.usedJ>0)||m.usedJ>1500.f||actor.damage.seamDiffCount()==0)return 149;
 printf("ram_mount_patch seams=%zu payload_bytes=%zu\n",actor.damage.seamDiffCount(),actor.damage.seamDiffBytes());
#endif
#endif
 printf("live_vehicle_contact=pass model_cooked=%zu tick=%u impulse_Ns=%.2f speed_before_control=%.3f speed_contact=%.3f npc_speed=%.3f token_preserved=%u\n",cat.complete,found,hit.lastImpact,speedMiss,speedHit,actor.impactVelocity.span(),actor.serial);
 return 0;
}
static int icelandAB(Frame&f,Game&g,const std::string& path){
 using namespace teef_east;
 const auto& a=Atlas::shared();const auto& t=TerrainLayer::shared();
 if(!a.ready||!t.ready)return 151;
 f.resolution(2);f.surveyCam=true;f.useLuminar=false;
 struct Shop{const char* name;unsigned id;V at,offset;float look;};
 const Shop shops[]={
    {"north",3900001551u,{-1629.61f,0,1200.66f},{23.f,5.4f,7.f},4.7f},
    {"south",3900001552u,{-1658.24f,0,2023.47f},{-35.f,12.f,-11.f},9.6f}
 };
 for(const auto& x:shops){
    RegionalRide r;r.active=true;r.p=x.at+x.offset*.30f;
    const auto ht=t.sample(x.at);if(!ht.valid)return 152;const auto h=t.sample(r.p);if(!h.valid)return 153;
    r.p.y=h.h;r.facing=(x.offset*-1).normal();
    float best=1e8f;for(int i:a.atlasRoads){const auto& s=a.shapes[i];if(!RegionalRide::drivable(s)||!s.bounds(r.p,110.f))continue;
      const auto q=s.nearest(r.p);if(q.distance<best){best=q.distance;r.road=i;r.along=q.along;}
    }
    if(r.road<0)return 154;
    f.surveyEye=x.at+x.offset+Y*ht.h;f.surveyTarget=x.at+Y*(ht.h+x.look);
    f.districtMeshId=x.id;
    f.useDistricts=false;r.draw(f,a,g);const auto before=f.image;
    f.useDistricts=true;r.draw(f,a,g);
    size_t changed=0;for(size_t j=0;j<before.size();j++)changed+=before[j]!=f.image[j];
    if(f.districtMeshes!=1||changed<12000)return 155;
    if(!writePPM(f,(path+"/"+x.name+"-after.ppm").c_str()))return 156;
    f.image=before;
    if(!writePPM(f,(path+"/"+x.name+"-before.ppm").c_str()))return 156;
    printf("iceland=%s id=%u replaced=1 rgb_changed=%zu\n",x.name,x.id,changed);
 }
 return 0;
}
#endif

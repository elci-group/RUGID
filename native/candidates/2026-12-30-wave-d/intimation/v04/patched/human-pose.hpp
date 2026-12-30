#pragma once
#include "tissue-texmat.hpp"
namespace teef_char {
struct BodyPose {
 V centre,root,forward,right,up,pelvis,chest,neck;
 V arms[2][3],legs[2][3];
 V fabric,trousers,skin;
 // Opt-in ordinary walking visual point-equivalence; original poses default exact.
 bool naturalWalk=false;
 float torsoYaw=0,torsoPitch=0,torsoRoll=0,headYaw=0,headPitch=0,headRoll=0,headPivotY=0;
 float footPitch[2]{},soleFloor[2]{};
 float exposure=1,detail=1,handClose=0,handGuard=0;
 float forearmRoll[2]{},breadth=1,legBuild=1,handScale=1;
 int style=0;
 const texmat::tissue::State* tissue=nullptr;
 // Isolated display-only calibration carried between fixed-tick sample and raster.
 float visualPelvisRequested=0,visualPelvisDown=0;bool visualPelvisValid=false;
};
}

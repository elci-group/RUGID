#pragma once
#include <functional>
#include "tissue-texmat.hpp"
namespace teef_char {
struct BodyPose {
 V centre,root,forward,right,up,pelvis,chest,neck;
 V arms[2][3],legs[2][3];
 // Opt-in, ordinary object handling only. World space parcel frame/positions.
 bool workChain=false; bool workTask=false; V workRight{1,0,0},workForward{0,0,1},workCentre{},workHalf{.125f,.101f,.112f};
 float workAim[2]{},workCurl[2]{},workAdvance[2]{},workLift[2]{},workPitch=0,workTwist=0,workGaze=0;
 unsigned workStage=0;double workKg=0,workLoadFraction=0;
 V fabric,trousers,skin;
 // Opt-in ordinary walking visual point-equivalence; original poses default exact.
 bool multiMotor=false,multiEye=false; float multiCurl[2]{},eyeYaw[2]{},eyePitch[2]{};
 bool naturalWalk=false; bool fullIntimation=false;float headSide=0;
 float torsoYaw=0,torsoPitch=0,torsoRoll=0,headYaw=0,headPitch=0,headRoll=0,headPivotY=0;
 float footPitch[2]{},soleFloor[2]{};bool rollingShoe=false,walkingHinge=false,turningWalk=false;float thighTwist[2]{},turningEffort[2]{.5f,.5f};float payloadMass=0;V carryCentre{},carryHalf{.17f,.115f,.12f};V carryHandle[2]{};V shoeUp[2]{},shoeForward[2]{};
 // Opt-in local height-field ordinary walking, caller-owned synchronous query.
 const std::function<float(V)>* floorQuery=nullptr;
 float soleLift[2]{},copTarget[2]{};double supportShare[2]{},bodyWeight=0;
 float exposure=1,detail=1,handClose=0,handGuard=0;
 float forearmRoll[2]{},breadth=1,legBuild=1,handScale=1;
 int style=0;
 const texmat::tissue::State* tissue=nullptr;
 // Isolated display-only calibration carried between fixed-tick sample and raster.
 float visualPelvisRequested=0,visualPelvisDown=0;bool visualPelvisValid=false;
};
}

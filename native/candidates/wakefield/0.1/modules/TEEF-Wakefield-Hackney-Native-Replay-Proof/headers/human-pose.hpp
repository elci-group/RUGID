#pragma once
namespace teef_char {
struct BodyPose {
 V centre,root,forward,right,up,pelvis,chest,neck;
 V arms[2][3],legs[2][3];
 V fabric,trousers,skin;
 float exposure=1,detail=1,handClose=0,handGuard=0;
 float forearmRoll[2]{},breadth=1,legBuild=1,handScale=1;
 // Riding-only contact contract; index 0 anatomical left, 1 right.
 bool ridingHands=false;
 V grip[2]{},gripAxis{},gripForward{},gripUp{};
 float gripWeight[2]{},planted[2]{},gripRadius=.019f,gripHalfSpan=.428f;
 float gripDepth=.048f,gripFraction=.80f,gripCurl=1.20f;
 int style=0;
};
}

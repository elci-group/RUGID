// Reduced-order ordinary locomotion advice. No clinical force limits.
#pragma once
namespace ri{
struct BalanceAdvice {
 bool enabled=false,known=false;
 double cruise=0,mass=75,height=.9,forceBudget=165,leanPitch=0,leanRoll=0,pelvisForward=0,pelvisSide=0;
 double requiredCopError=0,captureError=0;
 double comX=0,comZ=0,copX=0,copZ=0,captureX=0,captureZ=0;
 double supportX=0,supportZ=0,contactAX=0,contactAZ=0,stepX=0,stepZ=0;
};
}

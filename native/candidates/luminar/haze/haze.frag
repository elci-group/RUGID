#version 300 es
precision highp float;
precision highp sampler3D;
precision highp sampler2D;
uniform sampler2D uScene;
uniform sampler2D uInverseDepth;
uniform sampler3D uTransmission;
uniform sampler3D uPathRadiance;
// volume layout: slice is texture X, across image is Y, down image is Z.
uniform ivec3 uGrid;
uniform vec2 uImageSize;
uniform float uNearZ,uFarZ;
uniform bool uEnabled;
out vec4 outputColor;
vec3 decode(vec3 x){return mix(x/12.92,pow((x+.055)/1.055,vec3(2.4)),greaterThan(x,vec3(.04045)));}
vec3 encode(vec3 x){x=clamp(x,0.,1.);return mix(x*12.92,1.055*pow(x,vec3(1./2.4))-.055,greaterThan(x,vec3(.0031308)));}
void main(){
 ivec2 pixel=ivec2(gl_FragCoord.xy);
 vec4 scene=texelFetch(uScene,pixel,0);
 if(!uEnabled){outputColor=scene;return;}
 float inv=texelFetch(uInverseDepth,pixel,0).r;
 if(inv<0.||isnan(inv)||isinf(inv)){outputColor=scene;return;}
 float z=inv==0.?uFarZ:min(uFarZ,1./inv);
 float f=log(uFarZ/uNearZ);
 float slice=z<=uNearZ?0.:min(float(uGrid.x-2),floor(1.+log(z/uNearZ)/f*float(uGrid.x-2)));
 float a=slice==0.?0.:uNearZ*exp(f*(slice-1.)/float(uGrid.x-2));
 float b=uNearZ*exp(f*slice/float(uGrid.x-2));
 float t=clamp((z-a)/max(b-a,1.e-8),0.,1.);
 vec2 xy=(gl_FragCoord.xy/uImageSize*vec2(uGrid.yz-1)+.5)/vec2(uGrid.yz);
 vec3 c0=vec3((slice+.5)/float(uGrid.x),xy),c1=vec3((slice+1.5)/float(uGrid.x),xy);
 vec3 T0=texture(uTransmission,c0).rgb,T1=texture(uTransmission,c1).rgb;
 vec3 L0=texture(uPathRadiance,c0).rgb,L1=texture(uPathRadiance,c1).rgb;
 vec3 end=clamp(T1/max(T0,vec3(1.e-12)),1.e-20,1.);
 vec3 tr=pow(end,vec3(t));
 tr=mix(tr,1.-(1.-end)*t,lessThan(1.-end,vec3(.035)));
 vec3 T=T0*tr;
 vec3 blend=mix((1.-tr)/max(1.-end,vec3(1.e-5)),vec3(t),lessThanEqual(1.-end,vec3(1.e-5)));
 vec3 L=mix(L0,L1,blend);
 T=mix(T,mix(T0,T1,t),lessThan(T0,vec3(1.e-12)));
 L=mix(L,mix(L0,L1,t),lessThan(T0,vec3(1.e-12)));
 outputColor=vec4(encode(decode(scene.rgb)*T+L),scene.a);
}

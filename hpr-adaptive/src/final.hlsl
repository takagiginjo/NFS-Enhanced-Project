// Replacement for verified final pre-UI composite E6A78F4E, when native sharpening/CA are off.
Texture2D<float4> scene : register(t0);
Texture2D<float4> velocity : register(t1);
Texture2D<float4> depthTex : register(t2);
SamplerState sceneSampler : register(s0);
cbuffer TAA : register(b1) { float4 taa[11]; };
cbuffer Controls : register(b2) { float4 settings; float4 dimensions; float4 rejection; float4 grade; float4 grade2; }; // samples, shutter, CA edge px, packed max blur / Mountain Morning / compensation; width,height,1/w,1/h
float depthAt(float2 uv) { return depthTex.Load(int3(clamp(int2(uv*dimensions.xy),int2(0,0),int2(dimensions.xy)-1),0)).x; }
float2 rawAt(float2 uv) { return velocity.Load(int3(clamp(int2(uv*dimensions.xy),int2(0,0),int2(dimensions.xy)-1),0)).xy; }
float2 motionAt(float2 uv,float d) {
 int2 p=clamp(int2(uv*dimensions.xy),int2(0,0),int2(dimensions.xy)-1);
 float2 raw=velocity.Load(int3(p,0)).xy;
 float2 ndc=(uv-0.5)*float2(2,-2);
 float3 prev=ndc.x*taa[4].xyw+ndc.y*taa[5].xyw+d*taa[6].xyw+taa[7].xyw;
 float2 camera=abs(prev.z)>1e-5?(prev.xy/prev.z-ndc)*float2(0.5,-0.5):float2(0,0);
 return any(raw>0.0)? -(raw*2.0-1.0):camera;
}
float2 lensOffset(float2 p){
 float2 r=p*2-1;float d=length(r);float k=smoothstep(.60,1.16,d);
 float2 o=r/max(d,.001)*k*k*fmod(settings.z,256.0)*.0115*dimensions.zw;
 return sign(o)*min(abs(o),max(0.0,min(p,1-p)-.5*dimensions.zw));}
float3 pointColorAt(float2 uv,float2 ca) {
 int2 p=clamp(int2(uv*dimensions.xy),int2(0,0),int2(dimensions.xy)-1);
 float3 c=scene.Load(int3(p,0)).rgb;
 if(any(ca!=0.0)) {
  int2 pr=clamp(int2((uv+ca)*dimensions.xy),int2(0,0),int2(dimensions.xy)-1);
  int2 pb=clamp(int2((uv-ca)*dimensions.xy),int2(0,0),int2(dimensions.xy)-1);
  c.r=scene.Load(int3(pr,0)).r; c.b=scene.Load(int3(pb,0)).b;
 }
 return c;
}
float3 colorAt(float2 uv,float2 ca) {
 float3 c=scene.SampleLevel(sceneSampler,saturate(uv),0).rgb;
 if(any(ca!=0.0)) { c.r=scene.SampleLevel(sceneSampler,saturate(uv+ca),0).r; c.b=scene.SampleLevel(sceneSampler,saturate(uv-ca),0).b; }
 return c;
}
// Neutral at 100%. Applied once after blur/CA, before HUD, no extra samples.
float3 MountainMorningInspired(float3 c) {
  c=saturate(c);
  float y=dot(c,float3(.2126,.7152,.0722));
  float shaped=saturate(y+.14*(y-.5)*4*y*(1-y));
  float3 g=c*(shaped/max(y,.0001));
  g*=lerp(float3(.91,.97,1.045),float3(1.035,1.015,.965),smoothstep(.2,.78,y));
  float l=dot(g,float3(.2126,.7152,.0722));
  float green=smoothstep(.015,.25,c.g-max(c.r,c.b));
  return saturate(lerp(l.xxx,g,.91-.13*green));
}
float mountainAmount(){return fmod(floor(settings.w/128.0),128.0)*.01;}
float compensationAmount(){return floor(settings.w/16384.0)*.01;}
float lumaHpr(float3 c){return dot(c,float3(.2126,.7152,.0722));}
// Luminance-only detail restoration, with strong-edge and overshoot protection.
float3 compensateDetail(float2 uv,float3 center){
 float amount=compensationAmount();
 if(amount<=0)return center;
 float2 d=dimensions.zw;
 float y=lumaHpr(scene.SampleLevel(sceneSampler,saturate(uv),0).rgb);
 float a=lumaHpr(scene.SampleLevel(sceneSampler,saturate(uv+float2(d.x,0)),0).rgb);
 float b=lumaHpr(scene.SampleLevel(sceneSampler,saturate(uv-float2(d.x,0)),0).rgb);
 float c=lumaHpr(scene.SampleLevel(sceneSampler,saturate(uv+float2(0,d.y)),0).rgb);
 float e=lumaHpr(scene.SampleLevel(sceneSampler,saturate(uv-float2(0,d.y)),0).rgb);
 float lo=min(y,min(min(a,b),min(c,e))),hi=max(y,max(max(a,b),max(c,e)));
 float range=hi-lo;
 float gate=1.0-smoothstep(.15,.70,range/max(hi,.12));
 float detail=(y-.25*(a+b+c+e))*.85*saturate(amount)*gate;
 float limit=min(.025,range*.08);
 detail=clamp(detail,max(-.025,lo-limit-y),min(.025,hi+limit-y));
 return max(0.0,center+detail);
}
float3 gradeColor(float3 c) {
 float mountain=saturate(mountainAmount());
 if(all(grade==1.0)&&grade2.x==1.0) return mountain>0?lerp(c,MountainMorningInspired(c),mountain):c;
 float y=dot(c,float3(0.2126,0.7152,0.0722));
 float shadowMask=1.0-smoothstep(0.0,0.6,y);
 float highlightMask=smoothstep(0.4,1.0,y);
 c+= (grade.w-1.0)*0.18*shadowMask*(1.0-saturate(c));
 c*=1.0+(grade2.x-1.0)*0.35*highlightMask;
 c=(c-0.5)*grade.x+0.5;
 y=dot(c,float3(0.2126,0.7152,0.0722));
 float sat=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));
 float v=grade.y-1.0;
 c=lerp(y.xxx,c,1.0+v*(v>0.0?1.0-saturate(sat):1.0));
 float t=(grade.z-1.0)*0.14;
 c*=float3(1.0+t,1.0,1.0-t);
 return saturate(mountain>0?lerp(c,MountainMorningInspired(c),mountain):c);
}
// Experimental chase-camera mask: screen ellipse plus optional depth agreement.
 // Not an object ID. Tune with the debug mask; only this region gets rejection.
 float carMask(float2 uv,float seed) {
  float2 e=(uv-float2(0.5,grade2.y))/max(rejection.zw,float2(0.001,0.001));
  float r2=dot(e,e);
  if(r2>=1.0) return 0.0;
  float mask=1.0-smoothstep(0.70,1.0,r2);
  if(grade2.z<=0.0) return mask;
  float z=depthAt(uv);
  float tol=max(0.00005,abs(seed)*0.01*grade2.z);
  return mask*(1.0-smoothstep(tol,2.0*tol,abs(z-seed)));
 }
float4 main(float4 pos:SV_Position,float2 uv:TEXCOORD0):SV_Target {
 float2 radial=(uv-0.5)*2.0;
 float2 ca=lensOffset(uv);
 float softness=floor(settings.z/256.0)*.01*smoothstep(.60,1.34,length(radial));
 float3 center=compensateDetail(uv,colorAt(uv,ca));
 if(softness>0){
 float2 a=min(2.4*softness*dimensions.zw,max(0.0,min(uv,1-uv)-.5*dimensions.zw));
 float2 b=float2(a.x,-a.y);
 float3 soft=.25*(colorAt(uv+a,lensOffset(uv+a))+colorAt(uv-a,lensOffset(uv-a))+colorAt(uv+b,lensOffset(uv+b))+colorAt(uv-b,lensOffset(uv-b)));
 center=lerp(center,soft,.8*softness);}
 if(settings.x<1.0) return float4(gradeColor(center),1);
 bool carOnly=rejection.y==1.0;
 bool globalReject=rejection.y==0.0;
 float seed=carOnly?depthAt(float2(0.5,grade2.y)):0.0;
 float car=carOnly?carMask(uv,seed):0.0;
 if(carOnly && grade2.w>0.5) return float4(lerp(gradeColor(center),float3(1,0,1),car*0.85),1);
 if(settings.y<=0.0 || car>=0.98) return float4(gradeColor(center),1);
 float d=depthAt(uv); float2 mv=motionAt(uv,d)*dimensions.xy*settings.y;
 float2 originalMotion=mv;
 float len=length(mv);
 if(!(len>=0.5 && len<1e6)) return float4(gradeColor(center),1);
 mv*=min(1.0,fmod(settings.w,128.0)/max(len,1e-5));
 float2 offset=mv*dimensions.zw;
 // Conservative local edge detection. Raw depth is non-linear; avoid a fixed
 // large tolerance at distant geometry. A velocity validity transition is
 // additional evidence, not a depth estimate.
 float protect=globalReject?saturate(rejection.x):0.0;
 float edge=0.0;
 float depthTol=lerp(max(0.001,abs(d)*0.01),max(0.00003,abs(d)*0.0015),protect);
 float motionTol=lerp(max(4.0,len*0.75),max(1.5,len*0.25),protect);
 bool objectCenter=false; if(globalReject) objectCenter=any(rawAt(uv)>0.0);
 if(protect>0.0) {
  [unroll] for(int j=0;j<4;j++){
   float2 axis=j==0?float2(1,0):j==1?float2(-1,0):j==2?float2(0,1):float2(0,-1);
   float2 q=saturate(uv+axis*dimensions.zw);
   float dq=depthAt(q);
   float2 mq=motionAt(q,dq)*dimensions.xy*settings.y;
   float e=max(saturate(abs(dq-d)/depthTol),saturate(length(mq-originalMotion)/motionTol));
   if(any(rawAt(q)>0.0)!=objectCenter) e=max(e,0.75);
   edge=max(edge,e);
  }
  // Thin surfaces get a short, local blur rather than a long streak across background.
  float cap=lerp(length(mv),min(length(mv),2.0),edge*protect);
  mv*=min(1.0,cap/max(length(mv),1e-5));
  offset=mv*dimensions.zw;
 }
 float3 sum=center; float weight=1;
 int count=(int)settings.x;
 [loop] for(int i=0;i<count-1;i++) {
  float t=((i+0.5)/(count-1)-0.5); float2 q=uv+offset*t;
  if(any(q<0.0)||any(q>1.0)) continue;
  float w=1.0-0.9*abs(t);
  float dqAdaptive=depthAt(q);
  float2 adaptiveMotion=motionAt(q,dqAdaptive)*dimensions.xy*settings.y;
  float difference=length(adaptiveMotion-originalMotion);
  float adaptiveTolerance=1.5+0.20*max(length(originalMotion),length(adaptiveMotion));
  w*=1.0-smoothstep(adaptiveTolerance,3.0*adaptiveTolerance,difference);
  if(globalReject) {
   float dq=depthAt(q); float2 other=motionAt(q,dq)*dimensions.xy*settings.y;
   w*=1-saturate(abs(dq-d)/depthTol);
   w*=1-saturate(length(other-originalMotion)/motionTol);
   if(protect>0.0 && any(rawAt(q)>0.0)!=objectCenter) w*=1-protect;
  } else if(carOnly) {
   // Reject only taps belonging to the proxy car mask, not scene discontinuities.
   w*=1.0-carMask(q,seed);
  }
  // At discontinuities, prevent the bilinear footprint itself from
  // importing background colour. Retain CA in the ordinary path.
  float2 lensQ=q;
 if(softness>0){float angle=float(i)*2.399963; lensQ=clamp(q+float2(cos(angle),sin(angle))*softness*1.65*dimensions.zw,.5*dimensions.zw,1-.5*dimensions.zw);}
 float3 tap=colorAt(lensQ,lensOffset(lensQ));
  if(protect>0.0 && edge>0.0) {
   tap=lerp(tap,pointColorAt(q,lensOffset(q)),edge*protect);
  }
  sum+=tap*w;weight+=w;
 }
 return float4(gradeColor(lerp(sum/weight,center,car)),1);
}

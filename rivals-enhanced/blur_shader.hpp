#pragma once
inline constexpr char kShader[] = R"HLSL(
Texture2D<float> sceneDepth : register(t0);
Texture2D<float4> sceneColor : register(t1);
Texture2D<float4> originalMask : register(t5);
Texture2D<float2> nativeVelocity : register(t3);
SamplerState sceneSampler : register(s1);
SamplerState velocitySampler : register(s3);
cbuffer GameConstants : register(b0) { float4 game[7]; };
cbuffer Controls : register(b13) {
    float strength; float maxPixels; float sampleCount; float mode;
    float nativeMask; float autoFlow; float depthReject; float haveDepth;
    float shutterSoftness; float lengthScale; float2 spare; float4 fogParams; float4 gradeParams; float4 temporal;
};
float rawLuma(float3 c){return dot(max(c,0),float3(.2126,.7152,.0722));}
float3 carSpatialAA(float2 uv,float3 center){
    uint w,h;originalMask.GetDimensions(w,h);float2 d=1.0/float2(w,h);
    float3 n=originalMask.SampleLevel(sceneSampler,saturate(uv-float2(0,d.y)),0).rgb;
    float3 s=originalMask.SampleLevel(sceneSampler,saturate(uv+float2(0,d.y)),0).rgb;
    float3 e=originalMask.SampleLevel(sceneSampler,saturate(uv+float2(d.x,0)),0).rgb;
    float3 wv=originalMask.SampleLevel(sceneSampler,saturate(uv-float2(d.x,0)),0).rgb;
    float lc=rawLuma(center),ln=rawLuma(n),ls=rawLuma(s),le=rawLuma(e),lw=rawLuma(wv);
    float hi=max(lc,max(max(ln,ls),max(le,lw))),lo=min(lc,min(min(ln,ls),min(le,lw)));
    float span=hi-lo;if(span<max(.015,hi*.10))return center;
    float gx=abs(le-lw),gy=abs(ls-ln);
    float2 axis=gx>gy?float2(d.x,0):float2(0,d.y);
    float3 a=originalMask.SampleLevel(sceneSampler,saturate(uv-axis*.5),0).rgb;
    float3 b=originalMask.SampleLevel(sceneSampler,saturate(uv+axis*.5),0).rgb;
    return lerp(center,(a+b)*.5,.70*saturate(span/max(.015,hi)));
}
float4 sampleScene(float2 uv,float lod) {
    float4 v=sceneColor.SampleLevel(sceneSampler,uv,lod);
    [branch] if(temporal.x>0.5){
        float4 raw=originalMask.SampleLevel(sceneSampler,uv,lod);v.a=raw.a;
        [branch] if(temporal.w>.5){
            if(temporal.w>4.5)v.rgb=lerp(v.rgb,float3(.05,.75,.05),.65);
            else if(temporal.w<1.5 || (temporal.w<2.5 && uv.x<.5))v.rgb=raw.rgb;
            else if(temporal.w>2.5){
                float region=(1.0-smoothstep(.18,.32,abs(uv.x-.5)))*smoothstep(.38,.52,uv.y)*(1.0-smoothstep(.93,1.0,uv.y));
                float mask=region*(1.0-smoothstep(.12,.55,raw.a));
                [branch] if(mask>.001){float3 c=raw.rgb;if(temporal.w>3.5)c=carSpatialAA(uv,c);v.rgb=lerp(v.rgb,c,mask);}
            }
        }
    }
    return v;
}
float2 decode(float2 uv) {
    float2 signedValue = nativeVelocity.SampleLevel(velocitySampler, saturate(uv), 0) * 2.0 - 1.0;
    // UNORM8 cannot represent exactly 0.5; remove its one-code neutral error.
    signedValue = sign(signedValue) * max(abs(signedValue) - (1.001 / 255.0), 0.0);
    return signedValue * game[6].y;
}
float zAt(float2 uv, uint2 dim) {
    int2 px = min(int2(saturate(uv) * dim), int2(dim) - 1);
    return sceneDepth.Load(int3(px, 0));
}
float horizonAO(float2 uv,float2 dim,float radius,float power){
 float z=.0600002334/max(1.00000393-zAt(uv,uint2(dim)),.000004);
 if(z>=45)return 1;
 float occ=0; int n=sampleCount>10?4:3;int steps=n==4?6:4;
 [loop]for(int i=0;i<n;i++){
 float a=3.141593*i/n;float2 dir=float2(cos(a),sin(a));
 float2 hor=-1;
 [loop]for(int k=1;k<=steps;k++){
 float px=max(1.,min(32.,radius*dim.y/z)*k/steps);
 float2 d=dir*px/dim;
 float2 dz=z-.0600002334/max(1.00000393-float2(zAt(saturate(uv+d),uint2(dim)),zAt(saturate(uv-d),uint2(dim))),.000004);
 float dist=px*z/dim.y;
 float2 len=sqrt(dz*dz+dist*dist);
 hor=max(hor,lerp(float2(-1,-1),dz/len,1-smoothstep(radius*.55,radius*1.35,len)));
 }
 occ+=saturate((hor.x+hor.y)*.5-.035);
 }
 return 1-min(.48,occ/n*power*(1-smoothstep(20.,45.,z)));
}
float aoAt(float2 uv,float2 dim,float4 center){
    uint w=uint(dim.x),h=uint(dim.y);
    float visibility=1;
    if(spare.x>0 || spare.y<0){
        if(haveDepth>.5){
            float z=.0600002334/max(1.00000393-zAt(uv,uint2(w,h)),.000004);
            float r=max(.01,abs(spare.y));
            float occ=0;
            if(z<45 && center.a>.12){
                [unroll] for(int j=0;j<4;j++){
                    float a=.78539816*j;
                    float2 d=float2(cos(a),sin(a))*clamp(r*dim.y/z,1.5,24.0)/dim;
                    float p=.0600002334/max(1.00000393-zAt(uv+d,uint2(w,h)),.000004)-z;
                    float q=.0600002334/max(1.00000393-zAt(uv-d,uint2(w,h)),.000004)-z;
                    float edgeFade=1-smoothstep(.20,.75,max(abs(p),abs(q))/r);
 float2 v=float2(p,q)/r;
                    float2 t=-v*(1-smoothstep(.45,1.5,max(abs(v.x),abs(v.y))));
                    float gate=min(smoothstep(.12,.55,sampleScene(saturate(uv+d),0).a),smoothstep(.12,.55,sampleScene(saturate(uv-d),0).a));
                    occ+=edgeFade*gate*smoothstep(.15,.60,t.x+t.y);
                }
            }
            visibility=1-min(.16,smoothstep(.12,.55,center.a)*occ/4.0*max(.01,spare.x)*(1-smoothstep(15,45,z)));
        }
    }
    return visibility;
}
float3 atmosphere(float3 rgb,float2 uv,float2 dim){
 if(haveDepth<.5 || fogParams.x<=0)return rgb;
 float z=.0600002334/max(1.00000393-zAt(uv,uint2(dim)),.000004);
 float f=fogParams.x*(1-exp2(-max(0,z-fogParams.y)/max(1.0,fogParams.w)));
 return lerp(rgb,float3(.38,.39,.4)+fogParams.z*float3(.10,.025,-.095),f);
}
float4 applyProfile(float3 rgb,float2 uv,float2 dim,float travel,float visibility){
 // Optional achromatic lens softness: center untouched, four diagonal taps.
 [branch] if(temporal.y>0.0){
   float2 centered=2.0*uv-1.0;
   float edge=smoothstep(temporal.z,1.0,length(centered)*0.70710678);
   float blend=.65*edge*(1-smoothstep(.2,3.0,travel));
   [branch] if(blend>0.001){
      float2 d=.70710678*temporal.y*edge/dim;
      d=min(d,max(0.0,min(uv,1.0-uv)-.5/dim));
      float3 sides=.25*(sceneColor.SampleLevel(sceneSampler,saturate(uv+(d)),0).rgb+sceneColor.SampleLevel(sceneSampler,saturate(uv+(-d)),0).rgb+sceneColor.SampleLevel(sceneSampler,saturate(uv+(float2(d.x,-d.y))),0).rgb+sceneColor.SampleLevel(sceneSampler,saturate(uv+(float2(-d.x,d.y))),0).rgb);
      rgb=lerp(rgb,sides*visibility,blend);
   }
 }

 if(gradeParams.x>0){
 float2 r=2*uv-1;float2 d=r*dot(r,r)*.354*gradeParams.x/dim;
 float3 base=sampleScene(uv,0).rgb;
 rgb.r+=sampleScene(saturate(uv+d),0).r-base.r;
 rgb.b+=sampleScene(saturate(uv-d),0).b-base.b;
 }
 if(any(gradeParams!=0)){
 rgb=max(0,lerp(dot(rgb,float3(.2126,.7152,.0722)).xxx,rgb,1+gradeParams.y))*exp2(gradeParams.z);
 rgb/=1+gradeParams.w*max(0,max(rgb.r,max(rgb.g,rgb.b))-1);
 }
 return float4(rgb,1);
}
float4 mainPS(float4 pos : SV_Position) : SV_Target {
    uint w,h;
    sceneColor.GetDimensions(w,h);
    float2 dim = float2(w,h);
    float2 uv = pos.xy / dim;
    float4 center = sampleScene(uv,0);
    if(fogParams.x < -9){
 float vis=horizonAO(uv,dim,abs(spare.y),spare.x);
 vis=lerp(1.,vis,smoothstep(.12,.55,center.a));
 return spare.y<0?float4(vis.xxx,1):float4(center.rgb*vis,center.a);
 }
    float2 nativeUV = decode(uv);
    if(spare.y< -1.5) return float4(saturate(.5+nativeUV*dim/64),1-center.a,1);
    if(spare.y<0 && haveDepth<.5)return float4(1,0,1,1);
    float visibility=aoAt(uv,dim,center);
    if(spare.y<0)return float4(visibility.xxx,1);
    float vehicleGate=smoothstep(.12,.55,center.a);
    if(vehicleGate>.001 && mode>1.5){
        float2 d=4.0/dim;
        float xPair=max(sampleScene(saturate(uv-float2(d.x,0)),0).a,sampleScene(saturate(uv+float2(d.x,0)),0).a);
        float yPair=max(sampleScene(saturate(uv-float2(0,d.y)),0).a,sampleScene(saturate(uv+float2(0,d.y)),0).a);
        vehicleGate*=lerp(.65,1.0,smoothstep(.12,.55,min(xPair,yPair)));
    }
    if(mode > 4.5){
        float gate=1.0-smoothstep(.12,.55,center.a);
        float mask=1.0-vehicleGate;
        float slow=1.0-smoothstep(.5,3.0,length(decode(uv)*float2(w,h)));
        float3 paint=mode>5.5?float3(mask*(1-slow),mask*slow,(1-mask)*slow):float3(mask*(1-gate),mask*gate,0);
        return float4(lerp(center.rgb*.35,paint,.8*max(paint.r,max(paint.g,paint.b))),1);
    }
    if(mode > 3.5) return float4(saturate(center.aaa),1);
    if(mode > 2.5) {
        float2 px = nativeUV*dim;
        return float4(saturate(0.5 + px / 32.0), saturate(length(px)/32.0),1);
    }
    center.rgb=atmosphere(center.rgb,uv,dim);
    float centerProtection = vehicleGate * lerp(1.0, saturate(center.a), saturate(nativeMask));
    if(mode < 1.5 || strength <= 0.0 || centerProtection < 0.001)
        return applyProfile(center.rgb*visibility,uv,dim,0.0,visibility);
    float2 motionUV = nativeUV * strength * lengthScale;
    float pixels = length(motionUV*dim);
    if(pixels < 0.20) return applyProfile(center.rgb*visibility,uv,dim,0.0,visibility);
    motionUV *= min(1.0, maxPixels / max(pixels, 1e-5));
    int n = sampleCount > 12 ? 16 : 8;
    float centerDepth = 0;
    if(haveDepth > 0.5 && depthReject > 0.0) centerDepth=zAt(uv,uint2(w,h));
    float3 sum = 0;
    float weightSum = 0;
    float nativeLength = length(nativeUV * dim);
    // Symmetric, screen-stable interleaved-gradient phase. Reduces discrete ghost bands
    // on long streaks without temporal noise or increasing the 8/16 color-tap budget.
    float noise = frac(52.9829189 * frac(dot(floor(pos.xy), float2(0.06711056,0.00583715))));
    float jitter = (noise - 0.5) * smoothstep(4.0,float(n)*1.5,pixels);
    [loop] for(int i=0;i<n;++i) {
        // Centered deterministic shutter, without one-sided noise/trails.
        float phase = (i+0.5)/n - 0.5;
        phase += sign(phase)*jitter/n;
        phase=lerp(phase,phase*(.85+.6*phase*phase),.5);
        float2 suv = uv + motionUV*phase;
        if(any(suv<0) || any(suv>1)) continue;
        float4 tap = sampleScene(suv,0);
        // Native alpha is a protection mask, not a confidence for every color sample.
        // Reject across a mask boundary rather than multiplying two global masks.
        float maskEdge = smoothstep(0.12,0.65,abs(tap.a-center.a));
        float weight = (1.0-saturate(nativeMask)*maskEdge)*smoothstep(.12,.55,tap.a);
        // Blend flat and rounded shutter profiles without changing the tap count.
        weight *= lerp(1.0, max(0.08, 1.0-4.0*phase*phase), saturate(shutterSoftness));
        if(autoFlow > 0.0 || nativeLength>10.0) {
            float delta = length((decode(suv)-nativeUV)*dim);
            float tolerance=1.25+nativeLength*0.22;
            // Relative vector mismatch catches opposing/foreground motion more gently
            // than a hard edge threshold and remains fully bypassable at zero.
            float mismatch=smoothstep(tolerance,tolerance*3.0,delta);
            weight *= 1.0-max(saturate(autoFlow)*mismatch,smoothstep(.95,1.55,delta/max(nativeLength,1.0))*smoothstep(10.0,24.0,nativeLength));
        }
        if(haveDepth > 0.5 && depthReject > 0.0) {
            float delta = abs(zAt(suv,uint2(w,h))-centerDepth);
            float edge = smoothstep(0.0003,0.008,delta);
            weight *= 1.0-saturate(depthReject)*edge;
        }
        float2 halfStep=motionUV*(.22/n);
        if(n==16 && pixels>16){
            float4 lo=sampleScene(saturate(suv-halfStep),0), hi=sampleScene(saturate(suv+halfStep),0);
            tap.rgb+=.25*((lo.rgb-tap.rgb)*smoothstep(.35,.65,lo.a)+(hi.rgb-tap.rgb)*smoothstep(.35,.65,hi.a));
        }
        if(weight>0) sum += atmosphere(tap.rgb,suv,dim)*aoAt(suv,dim,tap)*weight;
        weightSum += weight;
    }
    // Retain a stable center as a low-weight fallback when there are few valid taps.
    float centerWeight = lerp(0.65,0.12,smoothstep(1.0,8.0,pixels));
    float3 result = (sum+center.rgb*visibility*centerWeight)/max(weightSum+centerWeight,1e-5);
    return applyProfile(lerp(center.rgb*visibility,result,centerProtection),uv,dim,pixels,visibility);
}
)HLSL";

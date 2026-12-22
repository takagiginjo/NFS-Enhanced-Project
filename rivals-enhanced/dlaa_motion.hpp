#pragma once
inline constexpr char kDlaaMotion[]=R"HLSL(
Texture2D<float> depthTex:register(t0);
Texture2D<float4> sceneMask:register(t1);
RWTexture2D<float2> motion:register(u0);
cbuffer Frame:register(b0) {
    float4 reprojX,reprojY,reprojZ,reprojW;
    float2 rasterJitter;
    uint2 size;
    float vehicleStrength;
    float3 pad;
};
[numthreads(8,8,1)]
void motionCS(uint3 id:SV_DispatchThreadID) {
    if(any(id.xy>=size))return;
    float2 uv=(float2(id.xy)+0.5-rasterJitter)/float2(size);
    float depth=depthTex.Load(int3(id.xy,0));
    float3 prev=uv.x*reprojX.xyz+uv.y*reprojY.xyz+depth*reprojZ.xyz+reprojW.xyz;
    float2 mv=0;
    if(abs(prev.z)>1e-6)mv=clamp((prev.xy/prev.z-uv)*float2(size),-16384.0,16384.0);
    if(any(isnan(mv))||any(isinf(mv)))mv=0;
    // The native velocity source is camera reprojection, not rigid-body motion.
    // A low alpha identifies protected scene content in the existing VMB path.
    // Restrict mitigation to the central chase-camera region to avoid freezing
    // unrelated UI, sky, and peripheral scenery. This is a heuristic, not true
    // object vectors; retain a live strength/off control.
    float2 screen=(float2(id.xy)+0.5)/float2(size);
    float alpha=sceneMask.Load(int3(id.xy,0)).a;
    float mask=1.0-smoothstep(.12,.55,alpha);
    float region=(1.0-smoothstep(.18,.32,abs(screen.x-.5)))*smoothstep(.38,.52,screen.y)*(1.0-smoothstep(.93,1.0,screen.y));
    mv*=1.0-saturate(vehicleStrength)*mask*region;
    motion[id.xy]=mv;
}
)HLSL";

inline constexpr char kTaaResolve[]=R"HLSL(
Texture2D<float4> currentColor:register(t0);
Texture2D<float4> historyColor:register(t1);
Texture2D<float2> motionTex:register(t2);
RWTexture2D<float4> result:register(u0);
SamplerState linearClamp:register(s0);
cbuffer Resolve:register(b0){float2 jitter;uint2 size;float feedback;uint reset;float2 pad;};
[numthreads(8,8,1)]
void taaCS(uint3 id:SV_DispatchThreadID){
 if(any(id.xy>=size))return;
 float2 dim=float2(size),uv=(float2(id.xy)+.5)/dim;
 float2 currUV=uv+jitter/dim;
 float4 curr=currentColor.SampleLevel(linearClamp,currUV,0);
 if(reset){result[id.xy]=curr;return;}
 int2 p=clamp(int2(currUV*dim),int2(0,0),int2(size)-1);
 float2 mv=motionTex.Load(int3(p,0));
 float2 prev=uv+mv/dim;
 if(any(prev<.5/dim)||any(prev>1-.5/dim)||any(isnan(prev))||any(isinf(prev))){result[id.xy]=curr;return;}
 float3 lo=curr.rgb,hi=curr.rgb;
 [unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++){
  float3 c=currentColor.Load(int3(clamp(p+int2(x,y),int2(0,0),int2(size)-1),0)).rgb;
  lo=min(lo,c);hi=max(hi,c);
 }
 float3 h=historyColor.SampleLevel(linearClamp,prev,0).rgb;
 h=clamp(h,lo,hi);
 float blend=lerp(feedback,min(feedback,.55),smoothstep(.5,24.,length(mv)));
 result[id.xy]=float4(lerp(curr.rgb,h,blend),curr.a);
}
)HLSL";

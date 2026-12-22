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

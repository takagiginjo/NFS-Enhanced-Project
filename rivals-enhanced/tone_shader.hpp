#pragma once
inline constexpr char kToneShader[] = R"HLSL(
Texture2D<float4> hdrScene : register(t0);
SamplerState sceneSampler : register(s0);
cbuffer ToneControls : register(b13) {
    float exposureEV; float contrast; float shadows; float highlights;
    float saturation; float gamma; float warmth; float chromaticPixels;
    float shoulder; float displayEncoded; float pad0; float pad1; float vignette; float radiusV; float2 reserved;
};
float2 boundedUV(float2 uv,float2 d) {return clamp(uv,0.5/d,1.0-0.5/d);}
float4 gradePS(float4 pos:SV_Position):SV_Target {
    uint width,height;hdrScene.GetDimensions(width,height);
    float2 dim=float2(width,height);
    float2 uv=pos.xy/dim;
    float4 src=hdrScene.SampleLevel(sceneSampler,boundedUV(uv,dim),0);
    // Radial, pixel-sized CA, identity at zero, no effect on scene alpha.
    if(abs(chromaticPixels)>0.001) {
        float2 dir=(uv-0.5)*2.0;
        float radius2=dot(dir,dir)*0.5;
        float2 offset=normalize(dir+float2(1e-6,0))*radius2*clamp(chromaticPixels,-1.5,1.5)/dim;
        float3 original=src.rgb;
        src.r=hdrScene.SampleLevel(sceneSampler,boundedUV(uv+offset,dim),0).r;
        src.b=hdrScene.SampleLevel(sceneSampler,boundedUV(uv-offset,dim),0).b;
        src.rgb=original+clamp(src.rgb-original,-.12*(original+.06),.12*(original+.06));
    }
    float3 c=max(src.rgb,0.0);
    [branch] if(pad0>0){
        float3 glow=0; float total=0;
        [loop] for(int j=0;j<169;j++){
            float2 grid=float2(j%13-6,j/13-6)/6.0;
            float t=dot(grid,grid);
            float2 delta=grid*min(pad1,12.0)/dim;
            float3 q=max(0.0,hdrScene.SampleLevel(sceneSampler,boundedUV(uv+delta,dim),0).rgb);
            q=q/(1.0+0.25*max(q.r,max(q.g,q.b)));
            float lum=dot(q,float3(.2126,.7152,.0722));
            float knee=clamp(lum-.50,0.0,.44);
            float bright=max(lum-.72,knee*knee/.88);
            float weight=exp(-3.5*t);
            glow+=q*(bright/max(lum,.0001))*weight;
            total+=weight;
        }
        float3 addBloom=glow*(min(pad0,2.0)/total);
        c+=.14*addBloom/(.14+addBloom)*saturate(1.0-c*.85);
    }
    // FXAA fallback consumes display-referred UNORM input. Work approximately in linear light.
    if(displayEncoded>0.5)c=pow(c,2.2);
    c*=exp2(exposureEV);
    c*=exp2(float3(warmth*0.15,0,-warmth*0.15));
    const float3 lumaWeights=float3(0.2126,0.7152,0.0722);
    float l=max(dot(c,lumaWeights),1e-6);
    // HDR contrast about middle gray (unity at 0); avoid harsh clipping.
    float logL=log2(l/0.18);
    float graded=0.18*exp2(logL*exp2(contrast*0.5));
    // Selective toe lift/darken; keep highlights unaffected and black equal to zero.
    float toe=1.0-smoothstep(0.015,0.35,graded);
    graded*=exp2(shadows*toe);
    // Positive highlights boosts HDR, negative gently rolls it off.
    float highlightWeight=graded/(graded+0.5);
    if(highlights<0) graded/=1.0+(-highlights)*highlightWeight*graded;
    else graded*=exp2(highlights*highlightWeight);
    graded /= 1.0+saturate(shoulder)*max(graded-0.18,0.0);
    graded=0.18*pow(max(graded/0.18,1e-6),1.0/max(gamma,0.1));
    if(reserved.x>0.5){
        float x=min(graded,10000.0);
        float mapped=x/(1+x);
        if(reserved.x>2.5) mapped=1.379064*((x*(.15*x+.05)+.004)/(x*(.15*x+.50)+.06)-.06666667);
        else if(reserved.x>1.5) mapped=(x*(2.51*x+.03))/(x*(2.43*x+.59)+.14);
        graded=lerp(graded,max(mapped,0.0),saturate(reserved.y));
    }
    c*=graded/l;
    float y=dot(c,lumaWeights);
    c=max(lerp(y.xxx,c,saturation),0.0);
    if(displayEncoded>0.5)c=pow(saturate(c),1.0/2.2);
    c*=1.0-vignette*smoothstep(radiusV,radiusV+.55,length((uv-.5)*2.0)); return float4(c,src.a);
}
)HLSL";

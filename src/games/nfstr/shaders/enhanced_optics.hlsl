#ifndef NFSTR_ENHANCED_OPTICS_HLSL
#define NFSTR_ENHANCED_OPTICS_HLSL
#include "../shared.h"
// Native scene and bloom texture sampling; preserve center alpha.
// FXAA-style directional scene filter, using perceptual luma and preserving native alpha.
float FxaaLuma(float3 c) {
  float3 p = sqrt(saturate(max(c,0.0) / (1.0 + max(c,0.0))));
  return dot(p,float3(0.299,0.587,0.114));
}
float3 FxaaProtected(float4 v, float4 center) {
  return lerp(center.rgb,v.rgb,1.0-smoothstep(0.001,0.015,abs(v.a-center.a)));
}
float3 EnhancedFXAA(Texture2D<float4> tex, SamplerState samp, float2 uv, float4 c) {
  [branch] if (SI.fxaa_strength <= 0.001) return c.rgb;
  uint w,h; tex.GetDimensions(w,h);
  float2 px=1.0/max(float2(w,h),1.0);
  float3 nw=FxaaProtected(tex.SampleLevel(samp,saturate(uv+px*float2(-1,-1)),0),c);
  float3 ne=FxaaProtected(tex.SampleLevel(samp,saturate(uv+px*float2(1,-1)),0),c);
  float3 sw=FxaaProtected(tex.SampleLevel(samp,saturate(uv+px*float2(-1,1)),0),c);
  float3 se=FxaaProtected(tex.SampleLevel(samp,saturate(uv+px*float2(1,1)),0),c);
  float m=FxaaLuma(c.rgb), nwl=FxaaLuma(nw), nel=FxaaLuma(ne), swl=FxaaLuma(sw), sel=FxaaLuma(se);
  float lo=min(m,min(min(nwl,nel),min(swl,sel)));
  float hi=max(m,max(max(nwl,nel),max(swl,sel)));
  [branch] if (hi-lo < max(0.025,hi*SI.fxaa_threshold)) return c.rgb;
  float2 dir=float2(-((nwl+nel)-(swl+sel)),(nwl+swl)-(nel+sel));
  float reduce=max((nwl+nel+swl+sel)*0.03125,0.0078125);
  dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),-8.0,8.0)*px;
  float3 x=0.5*(FxaaProtected(tex.SampleLevel(samp,saturate(uv-dir/6.0),0),c)+FxaaProtected(tex.SampleLevel(samp,saturate(uv+dir/6.0),0),c));
  float3 y=0.5*x+0.25*(FxaaProtected(tex.SampleLevel(samp,saturate(uv-dir*0.5),0),c)+FxaaProtected(tex.SampleLevel(samp,saturate(uv+dir*0.5),0),c));
  float ly=FxaaLuma(y);
  float3 aa=(ly<lo || ly>hi)?x:y;
  float sub=saturate(abs((nwl+nel+swl+sel)*0.25-m)/max(hi-lo,0.0001));
  sub=sub*sub*SI.fxaa_subpixel;
  aa=lerp(aa,(nw+ne+sw+se)*0.25,sub);
  return lerp(c.rgb,aa,saturate(SI.fxaa_strength));
}
float4 EnhancedScene(Texture2D<float4> tex, SamplerState samp, float2 uv) {
  float4 c = tex.Sample(samp, uv);
  float4 original = c;
  c.rgb = EnhancedFXAA(tex, samp, uv, original);
  float2 radial = (uv - 0.5) * 2.0;
  float len = length(radial);
  float mask = smoothstep(0.45, 0.95, len);
  [branch] if (SI.ca_pixels > 0.001 && mask > 0.0001) {
    uint w,h; tex.GetDimensions(w,h);
    float2 px = 1.0 / max(float2(w,h), 1.0);
    float2 delta = radial / max(len, 0.0001) * pow(saturate(len), SI.ca_power) * mask * min(SI.ca_pixels, 2.0) * px;
    float4 red = tex.SampleLevel(samp, saturate(uv + delta), 0);
    float4 blue = tex.SampleLevel(samp, saturate(uv - delta), 0);
    // Reject samples crossing the native scene/blur mask.
    float wr = 1.0 - smoothstep(0.001, 0.015, abs(red.a - c.a));
    float wb = 1.0 - smoothstep(0.001, 0.015, abs(blue.a - c.a));
    float3 shifted = c.rgb + float3((red.r-original.r)*wr, 0.0, (blue.b-original.b)*wb);
    c.rgb = lerp(c.rgb, shifted, mask);
  }
  return c;
}
float3 EnhancedBloom(Texture2D<float4> tex, SamplerState samp, float2 uv) {
  float3 c = tex.Sample(samp, uv).rgb;
  [branch] if (SI.bloom_softness > 0.001 && SI.bloom_radius > 0.001) {
    uint w,h; tex.GetDimensions(w,h);
    float2 d = SI.bloom_radius / float2(w,h);
    float3 soft = c * 4.0;
    soft += tex.Sample(samp, saturate(uv+float2(d.x,0))).rgb * 2.0;
    soft += tex.Sample(samp, saturate(uv-float2(d.x,0))).rgb * 2.0;
    soft += tex.Sample(samp, saturate(uv+float2(0,d.y))).rgb * 2.0;
    soft += tex.Sample(samp, saturate(uv-float2(0,d.y))).rgb * 2.0;
    soft += tex.Sample(samp, saturate(uv+d)).rgb;
    soft += tex.Sample(samp, saturate(uv-d)).rgb;
    soft += tex.Sample(samp, saturate(uv+float2(d.x,-d.y))).rgb;
    soft += tex.Sample(samp, saturate(uv+float2(-d.x,d.y))).rgb;
    c = lerp(c, soft / 16.0, SI.bloom_softness);
  }
  return c;
}

#endif

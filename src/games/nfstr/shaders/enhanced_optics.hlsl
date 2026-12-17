#ifndef NFSTR_ENHANCED_OPTICS_HLSL
#define NFSTR_ENHANCED_OPTICS_HLSL
#include "../shared.h"
// Native scene and bloom texture sampling; preserve center alpha.
float4 EnhancedScene(Texture2D<float4> tex, SamplerState samp, float2 uv) {
  float4 c = tex.Sample(samp, uv);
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
    float3 shifted = float3(lerp(c.r, red.r, wr), c.g, lerp(c.b, blue.b, wb));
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

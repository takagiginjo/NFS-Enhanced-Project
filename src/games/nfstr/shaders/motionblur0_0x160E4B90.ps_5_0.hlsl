// ---- Created with 3Dmigoto v1.3.16 on Tue Sep 09 14:18:32 2025

cbuffer _Globals : register(b0)
{
  float2 invPixelSize : packoffset(c0);
  float4 depthFactors : packoffset(c1);
  float2 fadeParams : packoffset(c2);
  float4 color : packoffset(c3);
  float4 colorMatrix0 : packoffset(c4);
  float4 colorMatrix1 : packoffset(c5);
  float4 colorMatrix2 : packoffset(c6);
  float exponent : packoffset(c7);
  float4 combineTextureWeights[2] : packoffset(c8);
  float4 colorScale : packoffset(c10);
  float2 invTexelSize : packoffset(c11);
  float4 downsampleQuarterZOffset : packoffset(c12);
  int sampleCount : packoffset(c13);
  float filterWidth : packoffset(c13.y);
  float mipLevelSource : packoffset(c13.z);
  float4 HexDOF_Params : packoffset(c14);
  float4 HexDOF_Params2 : packoffset(c15);
  float4 radialBlurScales : packoffset(c16);
  float2 radialBlurCenter : packoffset(c17);
  float4 poissonRadialBlurConstants : packoffset(c18);
  float blendFactor : packoffset(c19);
  float4 cameraMotionBlur_XXX : packoffset(c20);
  float4 cameraMotionBlur_YYY : packoffset(c21);
  float4 cameraMotionBlur_WWW : packoffset(c22);
  float4 cameraMotionBlur_ZZZ : packoffset(c23);
  float4 blur_Intensity : packoffset(c24);
}

SamplerState mainTexture_s : register(s0);
SamplerState depthTexture_s : register(s1);
Texture2D<float4> depthTexture : register(t0);
Texture2D<float4> mainTexture : register(t1);


// 3Dmigoto declarations
#define cmp -
#include "../shared.h"

float4 edgeSample(float2 p){
 float4 c=mainTexture.SampleLevel(mainTexture_s,p,0);
 float2 r=p*2-1;float k=smoothstep(.62,1.12,length(r));
 if(k>0&&SI.ca_pixels>.001){uint w,h;mainTexture.GetDimensions(w,h);float2 px=1.0/float2(w,h);
 float2 d=r/max(length(r),.001)*pow(k,max(1.,SI.ca_power*.65))*min(.48*SI.ca_pixels,1.15)*px;
 d=sign(d)*min(abs(d),max(0,min(p,1-p)-px*.5));
 c.r=mainTexture.SampleLevel(mainTexture_s,p+d,0).r;c.b=mainTexture.SampleLevel(mainTexture_s,p-d,0).b;}return c;}
void main(
  float4 v0 : SV_Position0,
  float4 v1 : TEXCOORD0,
  float4 v2 : TEXCOORD1,
  out float4 o0 : SV_Target0)
{
  // Screen-space gradients are evaluated before divergent blur branches.
  float2 uvDx = ddx(v1.xy), uvDy = ddy(v1.xy);
  float3 rayDx = ddx(v2.xyz), rayDy = ddy(v2.xyz);
  float uvDet = uvDx.x * uvDy.y - uvDx.y * uvDy.x;
  if (SI.mb_mode >= 0.5) {
    float2 uv = v1.xy;
    float4 center = edgeSample(uv);
    uint dw,dh; depthTexture.GetDimensions(dw,dh);
    int2 depthMax = int2(dw,dh)-1;
    float depth = depthTexture.Load(int3(clamp(int2(uv*float2(dw,dh)),int2(0,0),depthMax),0)).x;
    float3 projected = cameraMotionBlur_ZZZ.xyz * depth + v2.xyz;
    float2 motion = uv * projected.z + projected.xy;
    motion *= saturate(max(0.0, 0.6 * blur_Intensity.w) / max(length(motion), 1e-6));
    float2 motionVector = motion * (SI.motionblur_amount >= 0 ? SI.motionblur_amount * 1.2 : blur_Intensity.xy) * SI.mb_length;
    uint w,h; mainTexture.GetDimensions(w,h);
    float2 size = float2(w,h);
    float pixels = length(motionVector * size);
    motionVector *= min(1.0, SI.mb_cap / max(pixels, 1e-5));
    float4 accum = center;
    float weight = 1.0;
    if (SI.mb_mode < 1.5 && pixels > 0.5) {
      int taps = SI.mb_samples > 0.5 ? 16 : 8;
      [loop] for(int i=1; i<taps; ++i) {
        // The center is sampled twice; the remaining taps are symmetric.
        float t = (float(i) - 0.5 * float(taps)) / (0.5 * float(taps));
        float2 sampleUV = uv + motionVector * (0.5 * t);
        if (any(sampleUV < 0.0) || any(sampleUV > 1.0)) continue;
        float d = depthTexture.Load(int3(clamp(int2(sampleUV*float2(dw,dh)),int2(0,0),depthMax),0)).x;
        float accept = SI.mb_rejection <= 0 ? 1.0 : 1.0-smoothstep(SI.mb_rejection*0.5, SI.mb_rejection, abs(d-depth));
        // Reconstruct the camera motion at this tap from its depth and the
        // locally interpolated camera ray; no per-object velocity is assumed.
        float2 deltaUV = sampleUV - uv;
        float2 pixelOffset = abs(uvDet) > 1e-12
          ? float2(deltaUV.x * uvDy.y - deltaUV.y * uvDy.x,
                   uvDx.x * deltaUV.y - uvDx.y * deltaUV.x) / uvDet
          : float2(0,0);
        float3 tapRay = v2.xyz + rayDx * pixelOffset.x + rayDy * pixelOffset.y;
        float3 tapProjection = cameraMotionBlur_ZZZ.xyz * d + tapRay;
        float2 tapMotion = sampleUV * tapProjection.z + tapProjection.xy;
        tapMotion *= saturate(max(0.0, 0.6 * blur_Intensity.w) / max(length(tapMotion), 1e-6));
        float2 tapVector = tapMotion * (SI.motionblur_amount >= 0 ? SI.motionblur_amount * 1.2 : blur_Intensity.xy) * SI.mb_length;
        tapVector *= min(1.0, SI.mb_cap / max(length(tapVector * size), 1e-5));
        float mismatch = length((tapVector - motionVector) * size);
        float threshold = 1.5 + 0.2 * max(length(tapVector * size), length(motionVector * size));
        float adaptive = 1.0 - smoothstep(threshold, threshold * 3.0, mismatch);
        float tapWeight = accept * adaptive * (1.0 - 0.5*abs(t));
        accum += edgeSample(sampleUV)*tapWeight;
        weight += tapWeight;
      }
    }
    o0 = accum / weight;
    return;
  }
  static const int   SAMPLE_COUNT     = 12;
  static const float BLUR_EXTENT      = 0.8;
  static const float BLUR_THRESHOLD_SQ = 0.0002;

  float4 r0;

  r0.x = depthTexture.Sample(depthTexture_s, v1.xy).x;
  r0.x *= SI.motionblur_strict;
  r0.xyz = cameraMotionBlur_ZZZ.xyz * r0.xxx + v2.xyz;
  r0.xyzw = v1.xyxy * r0.zzzz + r0.xyxy;

  float r1x = dot(r0.zw, r0.zw);
  r1x = sqrt(r1x);
  float r1y = 0.6 * blur_Intensity.w;
  r1x = 9.99999997e-007 + r1x;
  r1x = saturate(r1y / r1x);
  r0.xyzw = r1x * r0.xyzw;

  // Center sample (always taken)
  float4 center = mainTexture.Sample(mainTexture_s, v1.xy);

  // Threshold check before intensity scaling, matching original behaviour
  bool doBlur = dot(r0.zw, r0.zw) > BLUR_THRESHOLD_SQ;

  // Per-axis intensity scale → final blur motionVector
  float2 blurVec = (SI.motionblur_amount >= 0 ? SI.motionblur_amount * 1.2 : blur_Intensity.xy) * r0.xy;

  float4 result;
  if (doBlur) {
    // Step outward from center; each iteration samples symmetrically in both directions.
    float2 step = blurVec * (BLUR_EXTENT / SAMPLE_COUNT);

    float4 acc = center;
    [loop]
    for (int i = 1; i <= SAMPLE_COUNT; i++) {
      float2 offset = step * i;
      acc += mainTexture.Sample(mainTexture_s, v1.xy + offset);
      acc += mainTexture.Sample(mainTexture_s, v1.xy - offset);
    }
    // Simple uniform average: 1 center + SAMPLE_COUNT*2 directional taps
    result = acc / (2.0 * SAMPLE_COUNT + 1.0);
  } else {
    result = center;
  }

  o0.xyzw = result;
  return;
}
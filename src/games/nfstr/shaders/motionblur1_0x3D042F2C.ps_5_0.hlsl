// ---- Created with 3Dmigoto v1.3.16 on Sun Jul 05 19:42:46 2026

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
    float2 motionVector = motion * (SI.motionblur_amount >= 0 ? SI.motionblur_amount * 0.3 : blur_Intensity.xy) * SI.mb_length;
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
        float2 tapVector = tapMotion * (SI.motionblur_amount >= 0 ? SI.motionblur_amount * 0.3 : blur_Intensity.xy) * SI.mb_length;
        tapVector *= min(1.0, SI.mb_cap / max(length(tapVector * size), 1e-5));
        float mismatch = length((tapVector - motionVector) * size);
        float threshold = 1.5 + 0.2 * max(length(tapVector * size), length(motionVector * size));
        float adaptive = 1.0 - smoothstep(threshold, threshold * 3.0, mismatch);
        float tapWeight = accept * adaptive * (1.0 - 0.5*abs(t));
        accum += edgeSample(sampleUV)*tapWeight;
        weight += tapWeight;
      }
    }
    o0 = float4(accum.xyz / max(0.001, accum.w), (SI.mb_mode >= 1.5 || pixels <= 0.5) ? 0.0 : saturate(440.0 * length(motionVector)));
    return;
  }
  static const int   SAMPLE_COUNT      = 10;
  static const float BLUR_THRESHOLD_SQ  = 0.0002;

  float4 r0;

  r0.x = depthTexture.Sample(depthTexture_s, v1.xy).x;
  r0.x *= SI.motionblur_strict;
  r0.xyz = cameraMotionBlur_ZZZ.xyz * r0.xxx + v2.xyz;
  r0.xy = v1.xy * r0.zz + r0.xy;

  r0.z = dot(r0.xy, r0.xy);
  r0.z = sqrt(r0.z);
  r0.w = 0.6 * blur_Intensity.w; 
  r0.z = 9.99999997e-007 + r0.z;
  r0.z = saturate(r0.w / r0.z);
  r0.xy = r0.xy * r0.zz;

  // Full blur motionVector (direction * per-axis intensity scale)
  float2 blurVec = (SI.motionblur_amount >= 0 ? SI.motionblur_amount * 0.3 : blur_Intensity.xy) * r0.xy;

  // Step size used for the alpha/magnitude output (preserves original scale factor)
  float2 blurStep1 = 0.2 * blurVec;

  // Only blur pixels where the motion motionVector is non-trivial
  bool doBlur = dot(r0.xy, r0.xy) > BLUR_THRESHOLD_SQ;

  // Distribute SAMPLE_COUNT taps evenly from -0.5*blurVec to +0.5*blurVec
  float2 sampleUV  = v1.xy - blurVec * 0.5;
  float2 sampleStep = blurVec / (SAMPLE_COUNT - 1);

  float4 result = mainTexture.Sample(mainTexture_s, sampleUV);
  if (doBlur) {
    float4 acc = result;
    [loop]
    for (int i = 1; i < SAMPLE_COUNT; i++) {
      sampleUV += sampleStep;
      acc += mainTexture.Sample(mainTexture_s, sampleUV);
    }
    result = acc;
  }

  // Normalise by accumulated alpha (pre-multiplied alpha blend)
  float normW = max(0.001, result.w);
  o0.xyz = result.xyz / normW;

  // Output blur magnitude in alpha (matches original: 2200 * length(blurVec * 0.2))
  o0.w = 2200 * length(blurStep1);
  return;

  /*
  float4 r0,r1,r2,r3,r4,r5,r6;
  uint4 bitmask, uiDest;
  float4 fDest;

  r0.x = depthTexture.Sample(depthTexture_s, v1.xy).x;
  r0.xyz = cameraMotionBlur_ZZZ.xyz * r0.xxx + v2.xyz;
  r0.xy = v1.xy * r0.zz + r0.xy;
  r0.z = dot(r0.xy, r0.xy);
  r0.z = sqrt(r0.z);
  r0.w = 0.600000024 * blur_Intensity.w;
  r0.z = 9.99999997e-007 + r0.z;
  r0.z = saturate(r0.w / r0.z);
  r0.xy = r0.xy * r0.zz;
  r1.xyzw = blur_Intensity.xyxy * r0.xyxy;
  r0.zw = float2(0.200000003,0.200000003) * r1.xy;
  r1.zw = r1.zw * float2(-0.5,-0.5) + v1.xy;
  r0.x = dot(r0.xy, r0.xy);
  r2.xyzw = mainTexture.Sample(mainTexture_s, r1.zw).xyzw;

  r0.x = cmp(0.00200000009 < r0.x);

  r1.zw = r1.xy * float2(0.200000003,0.200000003) + r1.zw;
  r3.xyzw = mainTexture.Sample(mainTexture_s, r1.zw).xyzw;
  r1.zw = r1.xy * float2(0.200000003,0.200000003) + r1.zw;
  r4.xyzw = mainTexture.Sample(mainTexture_s, r1.zw).xyzw;
  r1.zw = r1.xy * float2(0.200000003,0.200000003) + r1.zw;
  r5.xyzw = mainTexture.Sample(mainTexture_s, r1.zw).xyzw;
  r1.zw = r1.xy * float2(0.200000003,0.200000003) + r1.zw;
  r6.xyzw = mainTexture.Sample(mainTexture_s, r1.zw).xyzw;
  r1.xy = r1.xy * float2(0.200000003,0.200000003) + r1.zw;
  r1.xyzw = mainTexture.Sample(mainTexture_s, r1.xy).xyzw;

  if (r0.x != 0) {
    r3.xyzw = r3.xyzw + r2.xyzw;
    r3.xyzw = r3.xyzw + r4.xyzw;
    r3.xyzw = r3.xyzw + r5.xyzw;
    r3.xyzw = r3.xyzw + r6.xyzw;
    r2.xyzw = r3.xyzw + r1.xyzw;
  }
    
  r0.x = max(0.00100000005, r2.w);
  o0.xyz = r2.xyz / r0.xxx;
  r0.x = dot(r0.zw, r0.zw);
  r0.x = sqrt(r0.x);
  o0.w = 2200 * r0.x;
  return;
  */
}
/*
//
// Generated by Microsoft (R) HLSL Shader Compiler 9.29.952.3111
//
//
// Buffer Definitions: 
//
// cbuffer $Globals
// {
//
//   float2 invPixelSize;               // Offset:    0 Size:     8 [unused]
//   float4 depthFactors;               // Offset:   16 Size:    16 [unused]
//   float2 fadeParams;                 // Offset:   32 Size:     8 [unused]
//   float4 color;                      // Offset:   48 Size:    16 [unused]
//   float4 colorMatrix0;               // Offset:   64 Size:    16 [unused]
//   float4 colorMatrix1;               // Offset:   80 Size:    16 [unused]
//   float4 colorMatrix2;               // Offset:   96 Size:    16 [unused]
//   float exponent;                    // Offset:  112 Size:     4 [unused]
//   float4 combineTextureWeights[2];   // Offset:  128 Size:    32 [unused]
//   float4 colorScale;                 // Offset:  160 Size:    16 [unused]
//   float2 invTexelSize;               // Offset:  176 Size:     8 [unused]
//   float4 downsampleQuarterZOffset;   // Offset:  192 Size:    16 [unused]
//   int sampleCount;                   // Offset:  208 Size:     4 [unused]
//   float filterWidth;                 // Offset:  212 Size:     4 [unused]
//   float mipLevelSource;              // Offset:  216 Size:     4 [unused]
//   float4 HexDOF_Params;              // Offset:  224 Size:    16 [unused]
//   float4 HexDOF_Params2;             // Offset:  240 Size:    16 [unused]
//   float4 radialBlurScales;           // Offset:  256 Size:    16 [unused]
//   float2 radialBlurCenter;           // Offset:  272 Size:     8 [unused]
//   float4 poissonRadialBlurConstants; // Offset:  288 Size:    16 [unused]
//   float blendFactor;                 // Offset:  304 Size:     4 [unused]
//   float4 cameraMotionBlur_XXX;       // Offset:  320 Size:    16 [unused]
//   float4 cameraMotionBlur_YYY;       // Offset:  336 Size:    16 [unused]
//   float4 cameraMotionBlur_WWW;       // Offset:  352 Size:    16 [unused]
//   float4 cameraMotionBlur_ZZZ;       // Offset:  368 Size:    16
//   float4 blur_Intensity;             // Offset:  384 Size:    16
//
// }
//
//
// Resource Bindings:
//
// Name                                 Type  Format         Dim      HLSL Bind  Count
// ------------------------------ ---------- ------- ----------- -------------- ------
// mainTexture                       sampler      NA          NA             s0      1 
// depthTexture                      sampler      NA          NA             s1      1 
// depthTexture                      texture  float4          2d             t0      1 
// mainTexture                       texture  float4          2d             t1      1 
// $Globals                          cbuffer      NA          NA            cb0      1 
//
//
//
// Input signature:
//
// Name                 Index   Mask Register SysValue  Format   Used
// -------------------- ----- ------ -------- -------- ------- ------
// SV_Position              0   xyzw        0      POS   float       
// TEXCOORD                 0   xyzw        1     NONE   float   xy  
// TEXCOORD                 1   xyzw        2     NONE   float   xyz 
//
//
// Output signature:
//
// Name                 Index   Mask Register SysValue  Format   Used
// -------------------- ----- ------ -------- -------- ------- ------
// SV_Target                0   xyzw        0   TARGET   float   xyzw
//
ps_5_0
dcl_globalFlags refactoringAllowed
dcl_constantbuffer CB0[25], immediateIndexed
dcl_sampler s0, mode_default
dcl_sampler s1, mode_default
dcl_resource_texture2d (float,float,float,float) t0
dcl_resource_texture2d (float,float,float,float) t1
dcl_input_ps linear v1.xy
dcl_input_ps linear v2.xyz
dcl_output o0.xyzw
dcl_temps 7
sample_indexable(texture2d)(float,float,float,float) r0.x, v1.xyxx, t0.xyzw, s1
mad r0.xyz, cb0[23].xyzx, r0.xxxx, v2.xyzx
mad r0.xy, v1.xyxx, r0.zzzz, r0.xyxx
dp2 r0.z, r0.xyxx, r0.xyxx
sqrt r0.z, r0.z
mul r0.w, cb0[24].w, l(0.600000)
add r0.z, r0.z, l(0.000001)
div_sat r0.z, r0.w, r0.z
mul r0.xy, r0.zzzz, r0.xyxx
mul r1.xyzw, r0.xyxy, cb0[24].xyxy
mul r0.zw, r1.xxxy, l(0.000000, 0.000000, 0.200000, 0.200000)
mad r1.zw, r1.zzzw, l(0.000000, 0.000000, -0.500000, -0.500000), v1.xxxy
dp2 r0.x, r0.xyxx, r0.xyxx
sample_indexable(texture2d)(float,float,float,float) r2.xyzw, r1.zwzz, t1.xyzw, s0
lt r0.x, l(0.002000), r0.x
mad r1.zw, r1.xxxy, l(0.000000, 0.000000, 0.200000, 0.200000), r1.zzzw
sample_indexable(texture2d)(float,float,float,float) r3.xyzw, r1.zwzz, t1.xyzw, s0
mad r1.zw, r1.xxxy, l(0.000000, 0.000000, 0.200000, 0.200000), r1.zzzw
sample_indexable(texture2d)(float,float,float,float) r4.xyzw, r1.zwzz, t1.xyzw, s0
mad r1.zw, r1.xxxy, l(0.000000, 0.000000, 0.200000, 0.200000), r1.zzzw
sample_indexable(texture2d)(float,float,float,float) r5.xyzw, r1.zwzz, t1.xyzw, s0
mad r1.zw, r1.xxxy, l(0.000000, 0.000000, 0.200000, 0.200000), r1.zzzw
sample_indexable(texture2d)(float,float,float,float) r6.xyzw, r1.zwzz, t1.xyzw, s0
mad r1.xy, r1.xyxx, l(0.200000, 0.200000, 0.000000, 0.000000), r1.zwzz
sample_indexable(texture2d)(float,float,float,float) r1.xyzw, r1.xyxx, t1.xyzw, s0
if_nz r0.x
  add r3.xyzw, r2.xyzw, r3.xyzw
  add r3.xyzw, r4.xyzw, r3.xyzw
  add r3.xyzw, r5.xyzw, r3.xyzw
  add r3.xyzw, r6.xyzw, r3.xyzw
  add r2.xyzw, r1.xyzw, r3.xyzw
endif 
max r0.x, r2.w, l(0.001000)
div o0.xyz, r2.xyzx, r0.xxxx
dp2 r0.x, r0.zwzz, r0.zwzz
sqrt r0.x, r0.x
mul o0.w, r0.x, l(2200.000000)
ret 
// Approximately 38 instruction slots used
*/
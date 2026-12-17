#ifndef NFSTR_ENHANCED_AO_HLSL
#define NFSTR_ENHANCED_AO_HLSL
#include "../shared.h"
// Experimental relative-depth horizon proxy. Projection near/far are not verified.
float AO_RelativeDepth(float d) {
  float z = SI.ao_reverse >= 0.5 ? 1.0-d : d;
  return rcp(max(1.0-z, 0.00001));
}
float EnhancedAO(Texture2D<float4> tex, float2 uv) {
  if (SI.ao_strength <= 0.0 && SI.ao_debug < 0.5) return 1.0;
  uint w,h; tex.GetDimensions(w,h);
  if (w == 0 || h == 0) return 1.0;
  int2 extent = int2(w,h)-1;
  int2 p = clamp(int2(uv*float2(w,h)), int2(0,0), extent);
  float raw = tex.Load(int3(p,0)).x;
  float z = AO_RelativeDepth(raw);
  if (SI.ao_debug >= 0.5 && SI.ao_debug < 1.5) return saturate(raw);
  if (SI.ao_debug >= 1.5 && SI.ao_debug < 2.5) return saturate(log2(max(z,1.0))/16.0);
  if (raw <= 0.000001 || raw >= 0.999999) return 1.0;
  static const int2 dirs[8] = {int2(1,0),int2(-1,0),int2(0,1),int2(0,-1),int2(1,1),int2(-1,1),int2(1,-1),int2(-1,-1)};
  float radius = clamp(SI.ao_radius * 3.0 * rsqrt(max(z * 0.02, 1.0)), 2.0, 48.0);
  radius *= lerp(0.5, 1.0, smoothstep(1.0, 16.0, z));
  float zx0=AO_RelativeDepth(tex.Load(int3(clamp(p-int2(1,0),int2(0,0),extent),0)).x);
  float zx1=AO_RelativeDepth(tex.Load(int3(clamp(p+int2(1,0),int2(0,0),extent),0)).x);
  float zy0=AO_RelativeDepth(tex.Load(int3(clamp(p-int2(0,1),int2(0,0),extent),0)).x);
  float zy1=AO_RelativeDepth(tex.Load(int3(clamp(p+int2(0,1),int2(0,0),extent),0)).x);
  float2 slope=float2(abs(zx1-z)<abs(z-zx0)?zx1-z:z-zx0,abs(zy1-z)<abs(z-zy0)?zy1-z:z-zy0);
  float sum = 0.0;
  [unroll] for(int i=0;i<8;i++) {
    float horizon = 0.0;
    [unroll] for(int j=1;j<=2;j++) {
      int2 q = p + int2(round(normalize(float2(dirs[i])) * radius * (0.5*j)));
      if (any(q<0) || any(q>extent)) continue;
      float d = tex.Load(int3(q,0)).x;
      if (d <= 0.000001 || d >= 0.999999) continue;
      float dz = (z-AO_RelativeDepth(d)+SI.ao_normal_weight*dot(slope,float2(q-p)))/max(z,1.0);
      float bias = max(SI.ao_bias, 0.00001);
      float range = max(SI.ao_range*8.0, bias*4.0);
      float occ = smoothstep(bias,bias*4.0,dz)*(1.0-smoothstep(range*0.5,range,abs(dz)));
      horizon = max(horizon,occ);
    }
    sum += horizon;
  }
  float nearFade = lerp(0.35, 1.0, smoothstep(2.0, 24.0, z));
  return 1.0 - min(0.35, sum * 0.125 * nearFade * (SI.ao_debug >= 2.5 ? 1.0 : SI.ao_strength));
}
#endif

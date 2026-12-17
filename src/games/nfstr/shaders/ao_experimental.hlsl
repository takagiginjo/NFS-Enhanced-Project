#ifndef NFSTR_ENHANCED_AO_HLSL
#define NFSTR_ENHANCED_AO_HLSL
#include "../shared.h"
// Raw-depth contact occlusion experiment, not native lighting AO or HBAO.
float EnhancedAO(Texture2D<float4> tex, float2 uv) {
  if (SI.ao_strength <= 0.0) return 1.0;
  uint w,h; tex.GetDimensions(w,h);
  if (w == 0 || h == 0) return 1.0;
  int2 extent = int2(w,h)-1;
  int2 p = clamp(int2(uv*float2(w,h)), int2(0,0), extent);
  float center = tex.Load(int3(p,0)).x;
  if (center <= 0.00001 || center >= 0.99999) return 1.0;
  static const int2 dirs[8] = {int2(1,0),int2(-1,0),int2(0,1),int2(0,-1),int2(1,1),int2(-1,1),int2(1,-1),int2(-1,-1)};
  float sum = 0.0;
  [unroll] for(int i=0;i<8;i++) {
    int2 q = p + int2(round(float2(dirs[i])*SI.ao_radius));
    if (any(q<0) || any(q>extent)) continue;
    float z = tex.Load(int3(q,0)).x;
    if (z <= 0.00001 || z >= 0.99999) continue;
    float delta = (center-z)*(SI.ao_reverse>=0.5 ? -1.0 : 1.0);
    float range = max(SI.ao_range, SI.ao_bias*4.0);
    sum += smoothstep(SI.ao_bias, SI.ao_bias*3.0, delta)*(1.0-smoothstep(range*0.5,range,abs(delta)));
  }
  return 1.0 - min(0.65, sum * 0.125 * SI.ao_strength);
}

#endif

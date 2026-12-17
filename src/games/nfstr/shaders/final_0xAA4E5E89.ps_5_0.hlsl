#include "enhanced_optics.hlsl"
Texture2D<float4> sceneTexture : register(t0);
SamplerState sceneSampler : register(s0);

float LumaSDR(float3 c) { return dot(c,float3(0.299,0.587,0.114)); }
float3 Morphological(float2 uv,float2 px,float3 c) {
  float m=LumaSDR(c);
  float l=LumaSDR(sceneTexture.SampleLevel(sceneSampler,saturate(uv-float2(px.x,0)),0).rgb);
  float r=LumaSDR(sceneTexture.SampleLevel(sceneSampler,saturate(uv+float2(px.x,0)),0).rgb);
  float u=LumaSDR(sceneTexture.SampleLevel(sceneSampler,saturate(uv-float2(0,px.y)),0).rgb);
  float d=LumaSDR(sceneTexture.SampleLevel(sceneSampler,saturate(uv+float2(0,px.y)),0).rgb);
  float gx=max(abs(l-m),abs(r-m)),gy=max(abs(u-m),abs(d-m));
  float edge=max(gx,gy);
  if(edge<SI.aa_edge_threshold) return c;
  float2 across=gx>gy?float2(px.x,0):float2(0,px.y);
  float2 along=gx>gy?float2(0,px.y):float2(px.x,0);
  across *= (gx>gy ? (abs(l-m)>abs(r-m)?-1:1) : (abs(u-m)>abs(d-m)?-1:1));
  float span=0;
  [loop] for(int i=1;i<=16;i++){
    if(i>SI.aa_search)break;
    float2 q=saturate(uv+along*i);
    float a=LumaSDR(sceneTexture.SampleLevel(sceneSampler,q,0).rgb);
    float b=LumaSDR(sceneTexture.SampleLevel(sceneSampler,saturate(q+across),0).rgb);
    if(abs(a-b)<SI.aa_edge_threshold)break;
    span+=1;
  }
  [loop] for(int j=1;j<=16;j++){
    if(j>SI.aa_search)break;
    float2 q=saturate(uv-along*j);
    float a=LumaSDR(sceneTexture.SampleLevel(sceneSampler,q,0).rgb);
    float b=LumaSDR(sceneTexture.SampleLevel(sceneSampler,saturate(q+across),0).rgb);
    if(abs(a-b)<SI.aa_edge_threshold)break;
    span+=1;
  }
  float weight=0.15+0.20*saturate(span/8.0);
  return lerp(c,sceneTexture.SampleLevel(sceneSampler,saturate(uv+across),0).rgb,weight);
}
float4 main(float4 position : SV_Position) : SV_Target0 {
  uint w,h;sceneTexture.GetDimensions(w,h);
  float2 px=1.0/max(float2(w,h),1.0);
  float2 uv=position.xy*px;
  float4 c=sceneTexture.SampleLevel(sceneSampler,uv,0);
  float3 original=c.rgb;
  if(SI.aa_mode>=0.5 && SI.aa_mode<1.5) c.rgb=EnhancedFXAA(sceneTexture,sceneSampler,uv,c);
  else if(SI.aa_mode>=1.5)c.rgb=Morphological(uv,px,c.rgb);
  float2 radial=(uv-0.5)*2.0;
  float len=length(radial);
  if(SI.ca_pixels>0.001){
    float2 delta=radial/max(len,0.0001)*pow(saturate(len),SI.ca_power)*smoothstep(0.45,0.95,len)*min(SI.ca_pixels,2.0)*px;
    c.r+=sceneTexture.SampleLevel(sceneSampler,saturate(uv+delta),0).r-original.r;
    c.b+=sceneTexture.SampleLevel(sceneSampler,saturate(uv-delta),0).b-original.b;
  }
  return float4(saturate(c.rgb),c.a);
}

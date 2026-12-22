#include "../shared.h"

// [deprecated("AHHH")]
// float3 Tonemap_Do(float3 colorUntonemapped, float3 colorTonemapped) {
//   //output pink
//   return float3(1, 0, 1);
// }
/////////////////////////////////////////////////////////////////////////////////////////
float GetLuminance(float3 x) {
  return dot(x, float3(0.2126390059f, 0.7151686788f, 0.0721923154f));
}
float3 ClampByMaxChannel(float3 x, float p) {
  float m = max(max(x.x, x.y), x.z);
  if (m > p) x *= p / m;
  return x;
}
float DivideSafe(float numerator, float denominator, float defaultValue) {
  return renodx::math::DivideSafe(numerator, denominator, defaultValue);
}
float3 DivideSafe(float3 numerator, float3 denominator, float3 defaultValue) {
  return renodx::math::DivideSafe(numerator, denominator, defaultValue);
}
bool FloatEqual(float a, float b, float epsilon) {
  return abs(a - b) < epsilon;
}
/////////////////////////////////////////////////////////////////////////////////////////
float Neutwo(float x) {
  float numerator = x;
  float denominator_squared = mad(x, x, 1.0);
  return numerator * rsqrt(denominator_squared);
}

float Neutwo(float x, float peak) {
  float p = peak;

  float numerator = p * x;
  float denominator_squared = mad(x, x, p * p);
  return numerator * rsqrt(denominator_squared);
}
float3 Neutwo(float3 x, float peak) {
  float p = peak;

  float3 numerator = p * x;
  float3 denominator_squared = mad(x, x, p * p);
  return numerator * rsqrt(denominator_squared);
}

float3 Neupow(float3 x, float peak, float power) {
  float p = peak;
  float3 numerator = p * x;
  float3 denominator_pow = pow(x, power) + pow(p, power);
  return numerator / pow(denominator_pow, rcp(power));
}
float Neupow(float x, float peak, float power) {
  float p = peak;
  float numerator = p * x;
  float denominator_pow = pow(x, power) + pow(p, power);
  return numerator / pow(denominator_pow, rcp(power));
}

float Neutwo(float x, float peak, float clip) {
  float p = peak;
  float c = clip;
  float cc = c * c;
  float pp = p * p;
  float xx = x * x;

  float numerator = c * p * x;
  float denominator_squared = mad(xx, (cc - pp), cc * pp);

  return numerator * rsqrt(denominator_squared);
}
float3 Neutwo(float3 x, float peak, float clip) {
  float p = peak;
  float c = clip;
  float cc = c * c;
  float pp = p * p;
  float3 xx = x * x;

  float3 numerator = c * p * x;
  float3 denominator_squared = mad(xx, (cc - pp), cc * pp);

  return numerator * rsqrt(denominator_squared);
}

float3 Neupow(float3 x, float peak, float clip, float power) {
  float p = peak;
  float c = clip;
  float cc = pow(c, power);
  float pp = pow(p, power);
  float3 xx = pow(x, power);

  float3 numerator = c * p * x;
  float3 denominator_pow = xx * ((cc - pp)) + (cc * pp);
  return numerator / pow(denominator_pow, rcp(power));
}
float Neupow(float x, float peak, float clip, float power) {
  float p = peak;
  float c = clip;
  float cc = pow(c, power);
  float pp = pow(p, power);
  float xx = pow(x, power);

  float numerator = c * p * x;
  float denominator_pow = xx * ((cc - pp)) + (cc * pp);
  return numerator / pow(denominator_pow, rcp(power));
}
/////////////////////////////////////////////////////////////////////////////////////////
float3 Reinhard(float3 x, float peak) {
  return x / ((x / peak) + 1);
}
float3 ReinhardPiecewiseForUpper(float3 x, float peak) {
  return renodx::tonemap::ReinhardPiecewiseExtended(x, 1.5, peak, 1);
}
/////////////////////////////////////////////////////////////////////////////////////////
float3 ExponentialRolloff(float3 x, float peak, float shoulder) {
  return renodx::tonemap::ExponentialRollOff(x, peak, shoulder);
}
float3 ExponentialRolloff(float3 x, float peak, float shoulder, float clip) {
  return renodx::tonemap::ExponentialRollOff(x, peak, shoulder, clip);
}
/////////////////////////////////////////////////////////////////////////////////////////
float3 UCS_Encode(float3 x) {
  return renodx::color::ictcp::from::BT709(x);
}
float3 UCS_Decode(float3 x) {
  return renodx::color::bt709::from::ICtCp(x);
}
// From Luma
float3 RestoreHueAndChrominanceUcsInternal(float3 targetUcs, float3 sourceUcs, float currentChrominance, float hueStrength, float chrominanceStrength, float minChromaRatio = 0.f)
{
  if (targetUcs.x == 0) return targetUcs;

  if (hueStrength != 0.0)
  {
    const float chrominancePre = currentChrominance;
    targetUcs.yz = lerp(targetUcs.yz, sourceUcs.yz, hueStrength);
    const float chrominancePost = length(targetUcs.yz);
    float chrominanceRatio = DivideSafe(chrominancePre, chrominancePost, 1);
    targetUcs.yz *= chrominanceRatio;
  }

  if (chrominanceStrength != 0.0)
  {
    const float sourceChrominance = length(sourceUcs.yz);
    float targetChrominanceRatio = DivideSafe(sourceChrominance, currentChrominance, 1);
    targetChrominanceRatio = clamp(targetChrominanceRatio, minChromaRatio, 99999999);
    targetUcs.yz *= lerp(1.0, targetChrominanceRatio, chrominanceStrength);
  }

  return targetUcs;
}

float3 RestoreHueAndChrominanceUcs(float3 targetUcs, float3 sourceUcs, float hueStrength, float chrominanceStrength, float minChromaRatio = 0.f)
{
  return RestoreHueAndChrominanceUcsInternal(targetUcs, sourceUcs, length(targetUcs.yz), hueStrength, chrominanceStrength, minChromaRatio);
}
float3 RestoreHueAndChrominance(float3 targetUcs, float3 sourceUcs, float currentChrominance, float hueStrength, float chrominanceStrength, float minChromaRatio = 0.f) {
  return RestoreHueAndChrominanceUcsInternal(targetUcs, sourceUcs, currentChrominance, hueStrength, chrominanceStrength, minChromaRatio);
}
/////////////////////////////////////////////////////////////////////////////////////////
float InverseLerp(float a, float b, float v) {
  return (v - a) / (b - a);
}
// From Luma
float GetChrominance(float3 color)
{
  float maxVal = max(color.x, max(color.y, color.z));
  float minVal = min(color.x, min(color.y, color.z));
  float chrominance = (maxVal - minVal) / maxVal;
  return (maxVal == 0.0) ? 0.0 : chrominance;
}
float3 SetChrominance(float3 color, float chrominance)
{
  float maxVal = max(color.x, max(color.y, color.z));
  float minVal = min(color.x, min(color.y, color.z));
  float midVal = lerp(minVal, maxVal, 0.5);
  return lerp(midVal, color, chrominance);
}
float GetMidValue(float3 x)
{
  return x.x + x.y + x.z - (min(x.x, min(x.y, x.z)) + max(x.x, max(x.y, x.z)));
}
float3 CorrectPerChannelTonemapHiglightsDesaturation2(float3 color, float peakBrightness, float desaturationExponent = 2.0, float highlightsOnly = 2)
{
  float sourceChrominance = GetChrominance(color);

  float maxBrightness = max(color.x, max(color.y, color.z));
  float midBrightness = GetMidValue(color);
	float minBrightness = min(color.x, min(color.y, color.z));
	float brightnessRatio = saturate(maxBrightness / peakBrightness);

  brightnessRatio = lerp(brightnessRatio, sqrt(brightnessRatio), sqrt(saturate(InverseLerp(minBrightness, maxBrightness, midBrightness))));
  brightnessRatio = pow(brightnessRatio, highlightsOnly); // skewed towards highlights only

  float chrominancePow = lerp(1.0, 1.0 / desaturationExponent, brightnessRatio);
  
  float targetChrominance = sourceChrominance > 1.0 ? pow(sourceChrominance, chrominancePow) : (1.0 - pow(1.0 - sourceChrominance, chrominancePow));
  float chrominanceRatio = DivideSafe(targetChrominance, sourceChrominance, 1);

  return renodx::color::correct::Luminance(SetChrominance(color, chrominanceRatio), color, 1);
}
/////////////////////////////////////////////////////////////////////////////////////////
// From Luma
float3 RestorePostProcess(float3 nonPostProcessedTargetColor, float3 nonPostProcessedSourceColor, float3 postProcessedSourceColor, float hueRestoration = 0.0)
{
  // static bool BT2020 = false;
  static const float DefaultGamma = 2.0f;
  static const float MaxShadowsColor = pow(1.f / 3.f, DefaultGamma); // The lower this value, the more "accurate" is the restoration (math wise), but also more error prone (e.g. division by zero). If the color range is wider than the original one, the higher this value is, the further it will extend, due to working by offset near black (and thus generating negative rgb values).

	// if (BT2020)
	// {
  //   nonPostProcessedTargetColor = renodx::color::bt2020::from::BT709(nonPostProcessedTargetColor);
  //   nonPostProcessedSourceColor = renodx::color::bt2020::from::BT709(nonPostProcessedSourceColor);
  //   postProcessedSourceColor = renodx::color::bt2020::from::BT709(postProcessedSourceColor);
	// }

	const float3 postProcessColorRatio = DivideSafe(postProcessedSourceColor, nonPostProcessedSourceColor, 1);
	const float3 postProcessColorOffset = postProcessedSourceColor - nonPostProcessedSourceColor;
	const float3 postProcessedRatioColor = nonPostProcessedTargetColor * postProcessColorRatio;
	const float3 postProcessedOffsetColor = nonPostProcessedTargetColor + postProcessColorOffset;
	float3 newPostProcessedColor = lerp(postProcessedOffsetColor, postProcessedRatioColor, max(saturate(abs(nonPostProcessedTargetColor / MaxShadowsColor)), saturate(abs(nonPostProcessedSourceColor / MaxShadowsColor))));

  if (hueRestoration > 0) {
    newPostProcessedColor = UCS_Encode(newPostProcessedColor);
    postProcessedSourceColor = UCS_Encode(postProcessedSourceColor);
    newPostProcessedColor = RestoreHueAndChrominanceUcs(newPostProcessedColor, postProcessedSourceColor, hueRestoration, 0.0, 0.0);
    newPostProcessedColor = UCS_Decode(newPostProcessedColor);
  }
	// if (BT2020) newPostProcessedColor = renodx::color::bt709::from::BT2020(newPostProcessedColor);

	return newPostProcessedColor;
}
/////////////////////////////////////////////////////////////////////////////////////////
// From Luma
// float3 PerceptualLerp(float3 colorA, float3 colorB, float alpha)
// {
// 
// 	float luminanceA = GetLuminance(colorA.rgb);
// 	float luminanceB = GetLuminance(colorB.rgb);
// 	float gammaLuminanceA = sqrt(max(luminanceA, 0.f));
// 	float gammaLuminanceB = sqrt(max(luminanceB, 0.f));
// 
//  float t = alpha;
// 
// 	float targetLuminance = lerp(gammaLuminanceA, gammaLuminanceB, t); 
//     targetLuminance *= targetLuminance;
// 
// 	float3 colorLerped = lerp(colorA, colorB, t);
// 	float sourceLuminance = GetLuminance(colorLerped.rgb);
// 	if (sourceLuminance != 0.f) colorLerped.rgb *= max(targetLuminance / sourceLuminance, 0.f);
// 	return colorLerped;
// }
float3 PerceptualLerp1(float3 colorA, float3 colorB, float alpha, float luminanceScale)
{

	float luminanceA = GetLuminance(colorA.rgb);
	float luminanceB = GetLuminance(colorB.rgb);
	float gammaLuminanceA = sqrt(max(luminanceA, 0.f));
	float gammaLuminanceB = sqrt(max(luminanceB, 0.f));

  float t = alpha * saturate(luminanceB * luminanceScale);

	float targetLuminance = lerp(gammaLuminanceA, gammaLuminanceB, t); 
    targetLuminance *= targetLuminance;

	float3 colorLerped = lerp(colorA, colorB, t);
	float sourceLuminance = GetLuminance(colorLerped.rgb);
	if (sourceLuminance != 0.f) colorLerped.rgb *= max(targetLuminance / sourceLuminance, 0.f);
	return colorLerped;
}
/////////////////////////////////////////////////////////////////////////////////////////
// From Luma
float3 EmulateShadowOffset(float3 Color, float3 Offset, bool LinearInOut = true, bool SmoothOutLargeOffsets = true)
{
  static const float MidGray = 0.18;

	float range = LinearInOut ? 3.0 : 2.0; 
  float center = LinearInOut ? MidGray : 0.5; 
  float3 alpha = saturate(Color / abs(Offset * range));

	if (!LinearInOut)	alpha = Offset >= 0.0 ? sqrt(alpha) : alpha;

	if (SmoothOutLargeOffsets) alpha = lerp(alpha, 1.0, saturate((abs(Offset) - center) * range));

	Color += Offset * alpha;
	return Color;
}
/////////////////////////////////////////////////////////////////////////////////////////
void Bloom_User(inout float3 color) {
  color = max(color - SI.bloom_threshold, 0.0);
  color = lerp(GetLuminance(color).xxx, color, SI.bloom_saturation);
  color = max(color, 0.0) * SI.bloom;
}
float3 HDRTonemap(float3 x, float p) {
  // return renodx::tonemap::ReinhardExtended(x, 20 * SI.c_expmax, p, 0);
  return Neupow(x, p, 1.4 * SI.whiteclip);
  // return renodx::tonemap::HermiteSplineLuminanceRolloff(x, p, 120 * 2 * SI.c_expmax);
}

#ifdef COMMON_TONEMAP
struct TonemapInfo {
  float3 color; //main color
  float p;      // tonemap peak
  bool hasLUT;
};
static TonemapInfo tmi = { float3(0, 0, 0), 0, false };

void T_Color(float3 color) {
  tmi.color = color;
  tmi.color = max(0, tmi.color);

  tmi.color *= exp2(SI.exposure);
  tmi.p = 1.0;
}

//https://www.desmos.com/calculator/rdeg97jorv
// WTH!!!!!! ITS JUST REINHARD W/ 1.6231 PEAK!!!!!!!!!!!!!!!
void T_Rolloff() {
  float3 x = tmi.color;

  // Original rational SDR curve from the decompiled variants.
  float3 nativeCurve = saturate((x * (0.985521019 * x + 0.058662001)) /
                        (x * (0.774596989 * x + 0.0482814983) + 1.24270999));
  if (SI.tone_mode >= 0.5 && SI.tone_mode < 1.5) {
    // Luminance-preserving neutral shoulder, with no quadratic shadow toe.
    float y = GetLuminance(x);
    float mapped = y / (1.0 + max(SI.tone_highlight, 0.0) * y);
    tmi.color = saturate(x * (mapped / max(y, 0.000001)));
  } else {
    tmi.color = nativeCurve;
    if (SI.tone_mode < 0.5) {
      float3 shoulder = saturate(x / (1.0 + x));
      float amount = clamp(SI.tone_highlight - 1.0, -1.0, 1.0);
      tmi.color = saturate(lerp(nativeCurve, shoulder, amount));
    }
  }
}

void T_Gamma() {
  float3 x = tmi.color;
  x = pow(max(x, 0.0), 0.5 / max(SI.tone_mode >= 1.5 ? 1.0 : SI.tone_gamma, 0.01));
  tmi.color = x;
}

void T_LUT(Texture3D<float4> lut_t, SamplerState lut_s) {
  tmi.hasLUT = true;

  if (!SI.lut) return;

  float3 x = saturate(tmi.color);
  tmi.color = lerp(tmi.color, lut_t.Sample(lut_s, x).xyz, SI.tone_mode >= 1.5 ? 1.0 : SI.lut_strength);
}

void T_Vignette(float2 v1) {
  if (!SI.vignette) return;
  float4 r0,r1,r2;
  r0.xyz = tmi.color;

  r1.xy = -radialBlurCenter.xy + v1.xy;
  r1.xy = vignetteParams.xy * r1.xy;

  r0.w = dot(r1.xy, r1.xy);
  r0.w = pow(r0.w, vignetteParams.z);
  r0.w = vignetteColor.w * r0.w;
  r1.x = saturate(r0.w);

  r1.yzw = float3(-1,-1,-1) + vignetteColor.xyz;
  r1.xyz = r1.xxx * r1.yzw + float3(1, 1, 1);
  if (!SI.vignette) r1.xyz = 1;
  
  r2.xyz = vignetteColorAdditiveRight.xyz + -vignetteColorAdditiveLeft.xyz;
  r2.xyz = v1.xxx * r2.xyz + vignetteColorAdditiveLeft.xyz;
  r2.xyz = r2.xyz * r0.www;
  r0.xyz = r0.xyz * r1.xyz + r2.xyz;

  tmi.color = lerp(tmi.color, r0.xyz, SI.vignette_strength);
  tmi.color = max(0, tmi.color);
}

void T_ColorMatrix() {
  if (!SI.colormat) return;

    // SPECIAL RETURN: Black out
  if (all(colorMatrix0 == float4(0, 0, 0, 0)) && all(colorMatrix1 == float4(0, 0, 0, 0)) && all(colorMatrix2 == float4(0, 0, 0, 0)))
  {
    tmi.color = 0;
    return;
  }

  float3 x = tmi.color;

  float4 c = float4(saturate(tmi.color), 1);
  float3 graded = max(0, float3(dot(c, colorMatrix0), dot(c, colorMatrix1), dot(c, colorMatrix2)));
  float l = GetLuminance(graded);
  float3 adjusted = lerp(graded, l.xxx, SI.colormat_desat * (1-saturate(l)));
  tmi.color = lerp(x, adjusted, SI.tone_mode >= 1.5 ? 1.0 : saturate(SI.tone_matrix));
}

// Independent procedural atmosphere grade; no Rivals game LUT or texture is embedded.
float3 MountainMorningInspired(float3 c) {
  c = saturate(c);
  float y = dot(c, float3(0.2126, 0.7152, 0.0722));
  float shaped = saturate(y + 0.14 * (y - 0.5) * 4.0 * y * (1.0 - y));
  float3 grade = c * (shaped / max(y, 0.0001));
  float3 tint = lerp(float3(0.91, 0.97, 1.045), float3(1.035, 1.015, 0.965), smoothstep(0.20, 0.78, y));
  grade *= tint;
  float chroma = dot(grade, float3(0.2126, 0.7152, 0.0722));
  float greenDominance = smoothstep(0.015, 0.25, c.g - max(c.r, c.b));
  grade = lerp(chroma.xxx, grade, 0.91 - 0.13 * greenDominance);
  return saturate(grade);
}
float4 T_GetFinalColor() {
  float3 x = tmi.color;

//   // x = renodx::color::srgb::Decode(x);
//   x *= x;
// 
//   // Saturation Makeup
//   x = SetChrominance(x, 1.029);
//   x = max(0, x);
// 
//   // x = renodx::color::srgb::Encode(x);
//   x = sqrt(x);

  if (SI.tone_mode >= 1.5) return float4(saturate(x), 0);
  x = lerp(GetLuminance(x).xxx, x, SI.saturation);
  x = (x - 0.5) * SI.contrast + 0.5;
  // Gentle shadow toe after native LUT and matrix, without lifting absolute black.
  float lum = saturate(GetLuminance(x));
  x += SI.tone_toe * max(x, 0.0) * (1.0 - lum) * (1.0 - lum);
  x += SI.tone_shadow * (1.0 - lum) * (1.0 - lum) * smoothstep(0.0, 0.08, lum);
  x += (SI.tone_mid - 1.0) * x * (1.0 - saturate(x));
  x += SI.tone_black * (1.0 - saturate(x));
  x *= float3(1 + 0.15 * SI.tint, 1, 1 - 0.15 * SI.tint);
  if (SI.mountain_morning > 0.0) x = lerp(x, MountainMorningInspired(x), saturate(SI.mountain_morning));
  return float4(saturate(x), 0);
}
#endif

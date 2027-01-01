#ifndef SRC_TEMPLATE_SHARED_H_
#define SRC_TEMPLATE_SHARED_H_

// Must be 32bit aligned
// Should be 4x32
struct ShaderInjectData {
  float peak_white_nits;
  float diffuse_white_nits;
  float graphics_white_nits;
  float gamma_correction;
  float peak_test;
  float swap_chain_encoding;
  float motionblur_strict;
  float motionblur_amount;
  float whiteclip;
  float bloom;
  float ui;
  float vignette;
  float lut;
  float colormat;
  float colormat_desat;
  float mb_mode;
  float mb_samples;
  float mb_length;
  float mb_rejection;
  float exposure;
  float saturation;
  float contrast;
  float dof;
  float dof_focus;
  float dof_range;
  float peripheral_blur;
  float peripheral_radius;
  float peripheral_falloff;
  float lut_strength;
  float tint;
  float ao_strength;
  float ao_radius;
  float ao_bias;
  float ao_range;
  float ao_reverse;
  float grain;
  float vignette_strength;
  float mb_cap;
  float bloom_radius; float bloom_softness; float bloom_saturation;
  float bloom_threshold; float ca_pixels; float ca_power; float ao_debug;
  float fxaa_strength; float fxaa_threshold; float fxaa_subpixel; float fxaa_padding;
  float tone_mode; float tone_gamma; float tone_shadow; float tone_black;
  float tone_mid; float tone_highlight; float tone_matrix; float tone_toe;
  float aa_mode; float aa_edge_threshold; float aa_search; float ao_normal_weight;
};

#define SI shader_injection
// #define HDR_ENABLED LumaSettings.DisplayMode == 1
// #define HDR_PEAK PeakWhiteNits / GamePaperWhiteNits
#define HDR_PEAK 1.0
#define HDR_INTSCALING SI.diffuse_white_nits / SI.graphics_white_nits
#define HDR_STOPS log2(HDR_MAXEXPECTED / HDR_PEAK)

#ifndef __cplusplus
#if ((__SHADER_TARGET_MAJOR == 5 && __SHADER_TARGET_MINOR >= 1) || __SHADER_TARGET_MAJOR >= 6)
cbuffer shader_injection : register(b13, space50) {
#elif (__SHADER_TARGET_MAJOR < 5) || ((__SHADER_TARGET_MAJOR == 5) && (__SHADER_TARGET_MINOR < 1))
cbuffer shader_injection : register(b13) {
#endif
  ShaderInjectData shader_injection : packoffset(c0);
}

#include "../../shaders/renodx.hlsl"

#endif

#endif  // SRC_TEMPLATE_SHARED_H_

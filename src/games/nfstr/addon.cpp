/*
 * Copyright (C) 2024 Carlos Lopez
 * SPDX-License-Identifier: MIT
 */

// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// Safe commit to build: e2a99f5047ad5dae92e132e4aa372486098c141a
// bruh

#include <cmath>
#define ImTextureID ImU64

#define RENODX_MODS_SWAPCHAIN_VERSION 2
#define DEBUG_LEVEL_0

#include <deps/imgui/imgui.h>
#include <include/reshade.hpp>

#include <embed/shaders.h>

#include "../../mods/shader.hpp"
#include "../../utils/settings.hpp"
#include "./shared.h"

const std::string build_date = __DATE__;
const std::string build_time = __TIME__;

namespace {

renodx::mods::shader::CustomShaders custom_shaders = {
    // __ALL_CUSTOM_SHADERS
    CustomShaderEntry(0xAA4E5E89), // experimental final scene copy

    CustomShaderEntry(0x160E4B90), //motion blur 0 (bi-direction)
    CustomShaderEntry(0x3D042F2C), //motion blur 1


    //t
    CustomShaderEntry(0x1D7716CE),
    CustomShaderEntry(0x1E299BCF),
    CustomShaderEntry(0x28548974),
    CustomShaderEntry(0x2CAEE74B),
    CustomShaderEntry(0x35F6FD22),
    CustomShaderEntry(0x372984C3),
    CustomShaderEntry(0x4305EDDB),
    CustomShaderEntry(0x4BE033C0),
    CustomShaderEntry(0x4E06F55E),
    CustomShaderEntry(0x5990D246),
    CustomShaderEntry(0x6F969889),
    CustomShaderEntry(0x71BC4FF7),
    CustomShaderEntry(0x7C4FA777),
    CustomShaderEntry(0x886C53B9),
    CustomShaderEntry(0x887175CD),
    CustomShaderEntry(0x8B358556),
    CustomShaderEntry(0x8C3C0250),
    CustomShaderEntry(0x939DC473),
    CustomShaderEntry(0x9BCAF0BA),
    CustomShaderEntry(0xAF213DF3),
    CustomShaderEntry(0xB97A718F),
    CustomShaderEntry(0xBE4AF207),
    CustomShaderEntry(0xCB584BC7),
    CustomShaderEntry(0xD586C942),
    CustomShaderEntry(0xFD87CC59),
    
    //ui

};

ShaderInjectData shader_injection = {};

renodx::utils::settings::Settings settings = {
    new renodx::utils::settings::Setting{
        .key = "aa_mode", .binding = &shader_injection.aa_mode,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 0.0f, .label = "Final Scene AA", .section = "Anti-aliasing",
        .min = 0.0f, .max = 2.0f, .labels = {"Off", "FXAA", "Morphological Experimental"},
    },
    new renodx::utils::settings::Setting{
        .key = "aa_edge_threshold", .binding = &shader_injection.aa_edge_threshold,
        .default_value = 0.10f, .label = "Morphological Threshold", .section = "Anti-aliasing", .min = 0.02f, .max = 0.3f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "aa_search", .binding = &shader_injection.aa_search,
        .default_value = 8.0f, .label = "Morphological Search Pixels", .section = "Anti-aliasing", .min = 2.0f, .max = 16.0f, .format = "%.0f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_normal_weight", .binding = &shader_injection.ao_normal_weight,
        .default_value = 0.75f, .label = "AO Surface Rejection", .section = "Experimental AO", .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "mb_mode", .binding = &shader_injection.mb_mode,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 1.0f, .label = "Motion Blur Mode", .section = "Enhanced",
        .tooltip = "0: uploaded RenoDX kernel; 1: experimental camera vector blur; 2: off", .min = 0.0f, .max = 2.0f,
        .labels = {"RenoDX", "Camera Vector", "Off"},
    },
    new renodx::utils::settings::Setting{
        .key = "mb_samples", .binding = &shader_injection.mb_samples,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 0.0f, .label = "Motion Blur Quality", .section = "Enhanced",
        .tooltip = "0: 16 taps; 1: 24 taps", .min = 0.0f, .max = 1.0f,
        .labels = {"16 taps", "24 taps"},
    },
    new renodx::utils::settings::Setting{
        .key = "mb_length", .binding = &shader_injection.mb_length,
        .default_value = 0.65f, .label = "Motion Blur Length", .section = "Enhanced",
        .tooltip = "Camera vector multiplier", .min = 0.0f, .max = 1.5f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "mb_rejection", .binding = &shader_injection.mb_rejection,
        .default_value = 0.003f, .label = "Depth Rejection", .section = "Enhanced",
        .tooltip = "Raw depth tolerance; zero disables rejection", .min = 0.0f, .max = 0.03f,
        .format = "%.5f",
    },
    new renodx::utils::settings::Setting{
        .key = "exposure", .binding = &shader_injection.exposure,
        .default_value = 0.10f, .label = "Exposure EV", .section = "Enhanced",
        .tooltip = "Exposure compensation before tonemap", .min = -2.0f, .max = 2.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "saturation", .binding = &shader_injection.saturation,
        .default_value = 0.98f, .label = "Saturation", .section = "Enhanced",
        .tooltip = "Scene saturation", .min = 0.0f, .max = 2.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "contrast", .binding = &shader_injection.contrast,
        .default_value = 0.92f, .label = "Contrast", .section = "Enhanced",
        .tooltip = "Scene contrast", .min = 0.5f, .max = 1.5f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "dof", .binding = &shader_injection.dof,
        .default_value = 1.0f, .label = "Depth of Field Strength", .section = "Enhanced",
        .tooltip = "Strength of the game's native depth-aware DOF blur.", .min = 0.0f, .max = 1.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "dof_focus", .binding = &shader_injection.dof_focus,
        .default_value = 0.0f, .label = "DOF Focus Bias", .section = "Enhanced",
        .tooltip = "Shifts the native depth-of-field focus threshold. Use small adjustments to tune distant scenery.", .min = -0.25f, .max = 0.25f,
        .format = "%.3f",
    },
    new renodx::utils::settings::Setting{
        .key = "dof_range", .binding = &shader_injection.dof_range,
        .default_value = 1.0f, .label = "DOF Focus Range", .section = "Enhanced",
        .tooltip = "Controls how quickly the native depth-of-field blur ramps in around the focus threshold.", .min = 0.25f, .max = 4.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "peripheral_blur", .binding = &shader_injection.peripheral_blur,
        .default_value = 0.0f, .label = "Peripheral Lens Blur", .section = "Enhanced",
        .tooltip = "Blends the game's native blurred scene toward the outer edges while keeping the center clear.", .min = 0.0f, .max = 1.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "peripheral_radius", .binding = &shader_injection.peripheral_radius,
        .default_value = 0.72f, .label = "Peripheral Blur Radius", .section = "Enhanced",
        .tooltip = "Distance from the image center where peripheral blur begins. Larger values keep more of the image sharp.", .min = 0.35f, .max = 1.35f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "peripheral_falloff", .binding = &shader_injection.peripheral_falloff,
        .default_value = 1.75f, .label = "Peripheral Blur Falloff", .section = "Enhanced",
        .tooltip = "Controls how gradually peripheral blur builds toward the corners.", .min = 0.5f, .max = 4.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "lut_strength", .binding = &shader_injection.lut_strength,
        .default_value = 0.80f, .label = "LUT Strength", .section = "Enhanced",
        .tooltip = "Native LUT blend", .min = 0.0f, .max = 1.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tint", .binding = &shader_injection.tint,
        .default_value = 0.0f, .label = "Warm / Cool", .section = "Enhanced",
        .tooltip = "Red-blue balance", .min = -1.0f, .max = 1.0f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_strength", .binding = &shader_injection.ao_strength,
        .default_value = 0.0f, .label = "Experimental AO Strength", .section = "Experimental AO", .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_radius", .binding = &shader_injection.ao_radius,
        .default_value = 5.0f, .label = "AO Radius (depth texels)", .section = "Experimental AO", .min = 1.0f, .max = 16.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_bias", .binding = &shader_injection.ao_bias,
        .default_value = 0.0002f, .label = "AO Raw Depth Bias", .section = "Experimental AO", .min = 1e-05f, .max = 0.01f, .format = "%.5f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_range", .binding = &shader_injection.ao_range,
        .default_value = 0.015f, .label = "AO Raw Depth Range", .section = "Experimental AO", .min = 0.001f, .max = 0.1f, .format = "%.5f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_reverse", .binding = &shader_injection.ao_reverse,
        .default_value = 0.0f, .label = "AO Reverse Depth", .section = "Experimental AO", .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "grain", .binding = &shader_injection.grain,
        .default_value = 1.0f, .label = "Film Grain", .section = "Enhanced", .min = 0.0f, .max = 2.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "vignette_strength", .binding = &shader_injection.vignette_strength,
        .default_value = 1.0f, .label = "Vignette Strength", .section = "Enhanced", .min = 0.0f, .max = 2.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "mb_cap", .binding = &shader_injection.mb_cap,
        .default_value = 64.0f, .label = "MB Maximum Pixels", .section = "Enhanced", .min = 8.0f, .max = 128.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "mb_strict", .binding = &shader_injection.motionblur_strict,
        .default_value = 1.0f, .label = "Legacy Depth Scale", .section = "Enhanced", .min = 0.9f, .max = 1.0f, .format = "%.5f",
    },
    new renodx::utils::settings::Setting{
        .key = "bloom_radius", .binding = &shader_injection.bloom_radius,
        .default_value = 1.50f, .label = "Bloom Radius", .section = "Bloom", .min = 0.0f, .max = 12.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "bloom_softness", .binding = &shader_injection.bloom_softness,
        .default_value = 0.25f, .label = "Bloom Softness", .section = "Bloom", .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "bloom_saturation", .binding = &shader_injection.bloom_saturation,
        .default_value = 1.0f, .label = "Bloom Saturation", .section = "Bloom", .min = 0.0f, .max = 2.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "bloom_threshold", .binding = &shader_injection.bloom_threshold,
        .default_value = 0.05f, .label = "Bloom Texture Threshold", .section = "Bloom", .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "ca_pixels", .binding = &shader_injection.ca_pixels,
        .default_value = 0.0f, .label = "Chromatic Aberration Pixels", .section = "Chromatic Aberration", .min = 0.0f, .max = 8.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "ca_power", .binding = &shader_injection.ca_power,
        .default_value = 2.80f, .label = "Radial Falloff", .section = "Chromatic Aberration", .min = 1.0f, .max = 4.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "ao_debug", .binding = &shader_injection.ao_debug,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 0.0f, .label = "Depth / AO Debug", .section = "Experimental AO",
        .min = 0.0f, .max = 3.0f, .labels = {"Off", "Raw depth", "Relative depth", "AO mask"},
    },
    new renodx::utils::settings::Setting{
        .key = "fxaa_strength", .binding = &shader_injection.fxaa_strength,
        .default_value = 0.0f, .label = "FXAA Strength", .section = "Anti-aliasing",
        .tooltip = "Experimental scene-only FXAA-style filter before tonemap and HUD. Zero disables.", .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "fxaa_threshold", .binding = &shader_injection.fxaa_threshold,
        .default_value = 0.125f, .label = "Edge Threshold", .section = "Anti-aliasing",
        .min = 0.03f, .max = 0.33f, .format = "%.3f",
    },
    new renodx::utils::settings::Setting{
        .key = "fxaa_subpixel", .binding = &shader_injection.fxaa_subpixel,
        .default_value = 0.50f, .label = "Subpixel Smoothing", .section = "Anti-aliasing",
        .min = 0.0f, .max = 1.0f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_mode", .binding = &shader_injection.tone_mode,
        .value_type = renodx::utils::settings::SettingValueType::INTEGER,
        .default_value = 0.0f, .label = "Tone Curve", .section = "SDR Tonemapping",
        .min = 0.0f, .max = 2.0f, .labels = {"Current SDR", "Neutral SDR", "Native Curve Reference"},
    },
    new renodx::utils::settings::Setting{
        .key = "tone_gamma", .binding = &shader_injection.tone_gamma,
        .default_value = 1.00f, .label = "Gamma", .section = "SDR Tonemapping",
        .min = 0.50f, .max = 2.00f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_shadow", .binding = &shader_injection.tone_shadow,
        .default_value = 0.00f, .label = "Shadow Lift", .section = "SDR Tonemapping",
        .min = -0.20f, .max = 0.30f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_black", .binding = &shader_injection.tone_black,
        .default_value = 0.00f, .label = "Black Level", .section = "SDR Tonemapping",
        .min = -0.10f, .max = 0.10f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_mid", .binding = &shader_injection.tone_mid,
        .default_value = 1.00f, .label = "Midtone Brightness", .section = "SDR Tonemapping",
        .min = 0.50f, .max = 1.50f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_highlight", .binding = &shader_injection.tone_highlight,
        .default_value = 1.00f, .label = "Highlight Compression", .section = "SDR Tonemapping",
        .min = 0.00f, .max = 2.00f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_matrix", .binding = &shader_injection.tone_matrix,
        .default_value = 1.00f, .label = "Color Matrix Strength", .section = "SDR Tonemapping",
        .min = 0.00f, .max = 1.00f, .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "tone_toe", .binding = &shader_injection.tone_toe,
        .default_value = 0.12f, .label = "Legacy Shadow Compensation", .section = "SDR Tonemapping",
        .min = 0.00f, .max = 0.50f, .format = "%.2f",
    },
    // Extra //////////////////////////////////////////////////////////////////////////////////////
    new renodx::utils::settings::Setting{
        .key = "motionblur_amount",
        .binding = &shader_injection.motionblur_amount,
        .default_value = -0.01f,
        .label = "Motion Blur: Forced Amount",
        .section = "Extra",
        .tooltip = "After strictness mask, this is the scaler on length.\n\nThis amount is forced, overriding the original,\nin order to enable blur on some levels that incorrectly disables it.\nSet negative to use original.",
        .min = -0.01f,
        .max = 1.f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "bloom",
        .binding = &shader_injection.bloom,
        .default_value = 1.f,
        .label = "Bloom Intensity",
        .section = "Bloom",
        .tooltip = "Bloom multiplier.",
        .min = 0.f,
        .max = 2.f,
        .format = "%.2f",
    },
    new renodx::utils::settings::Setting{
        .key = "vignette",
        .binding = &shader_injection.vignette,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Vignette",
        .section = "Extra",
        .tooltip = "Toggle Vignette effect.",
    },
    new renodx::utils::settings::Setting{
        .key = "colormat_desat",
        .binding = &shader_injection.colormat_desat,
        .default_value = 0.f,
        .label = "Neutral Shadows",
        .section = "Extra",
        .tooltip = "High pass the chrominance gain by Color Matrix's per-channel shadows lowering.",
        .min = 0.f,
        .max = 1.f,
        .format = "%.2f",
    },

    new renodx::utils::settings::Setting{
        .key = "lut",
        .binding = &shader_injection.lut,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "LUT (Debug)",
        .section = "Extra",
        .tooltip = "Toggle tint color grade via LUT.",
    },
    new renodx::utils::settings::Setting{
        .key = "colormat",
        .binding = &shader_injection.colormat,
        .value_type = renodx::utils::settings::SettingValueType::BOOLEAN,
        .default_value = 1.f,
        .label = "Color Matrix (Debug)",
        .section = "Extra",
        .tooltip = "Color matrix based grading, used to adjust contrast and lower shadow (acting like a rolloff's toe).",
    },

};

bool initialized = false;

}  // namespace

extern "C" __declspec(dllexport) constexpr const char* NAME = "The Run Enhanced";
extern "C" __declspec(dllexport) constexpr const char* DESCRIPTION = "The Run Enhanced (SDR experiment)";

BOOL APIENTRY DllMain(HMODULE h_module, DWORD fdw_reason, LPVOID lpv_reserved) {
  switch (fdw_reason) {
    case DLL_PROCESS_ATTACH:
      if (!reshade::register_addon(h_module)) return FALSE;

      if (!initialized) {
        // Shaders cb
        renodx::mods::shader::expected_constant_buffer_space = 50;
        renodx::mods::shader::expected_constant_buffer_index = 13;

        initialized = true;
      }
      break;
    case DLL_PROCESS_DETACH:
      reshade::unregister_addon(h_module);
      break;
  }
  renodx::utils::settings::Use(fdw_reason, &settings, nullptr);
  renodx::mods::shader::Use(fdw_reason, custom_shaders, &shader_injection);

  return TRUE;
}

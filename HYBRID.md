# Rivals Hybrid 0.25 EXP — native DLAA and atmosphere workshop

Replace both the Hybrid addon and dinput8.dll together. Keep a backup of the game's INI and your current addon. Use ReShade full-addon support and your NVIDIA runtime as before.

* DLAA only: no DLSS super-resolution experiment. 20-second delayed NGX initialization retained. DLAA input/output are equal. Use 100% in-game scale and native AA Off, native motion blur enabled, addon Vector or Off.
* Experimental native camera bridge: existing Unleashed signature-verified WorldRenderer::draw + CalcVelocityScale hooks and RenderView matrices. Unjittered FP32 camera reprojection instead of shutter-scaled RG8 when eligible. No per-object vectors. Legacy zero-jitter RG8 fallback remains. Observe native evaluation count before enabling the opt-in 8-phase Halton camera jitter, and test at 0.5/1 amplitude. Camera cuts, frame gaps, changed polarity and resize reset history; invalid native inputs skip jittered evaluation. Geometry projection timing, jitter sign and NGX runtime behavior need in-game verification. Disable native jitter if HUD/AR or scene instability occurs.
* Native LUTs: Unleashed's 20 shipped Redview County photo filters become gameplay-selectable, read from your own installed game. Each tonemapper + atmosphere combination has independent persistent lighting, native bloom/light/grain/vignette and AgX/GT7 trims, haze, lens softness, and separate LUT blend. Default preserves your existing lighting configuration; Rockport is a separate editable custom preset. Photo Mode LUT selection retains precedence. Hybrid common grade is integrated into the native AgX/GT7 combine, including the optional 25-tap soft bloom. Detached scene depth enables haze/AO even when Frostbite binds the same depth as DSV. Sun flare can be suppressed via the verified VEM boolean; intensity is not mapped. These are color filters, not actual weather/time-of-day changes. Native light/bloom gains require AgX/GT7.
* Optional achromatic radial lens softness (0–4 px, neutral default) uses two symmetric peripheral samples in the existing validated pre-HUD Vector/Off pass; inner-radius control protects the center.
* Existing 8/16 VMB, native rejection, AO, haze, CA and Unleashed resampling are retained. DLAA alpha is not used for VMB rejection: the original input's native mask is sampled instead.

CI compiles both Windows binaries and tests the embedded motion compute and post-process shaders; runtime still requires testing.

The ReShade menu now has three sections: DLAA, Vector Motion Blur, and Grading & atmosphere. Select AgX/GT7 and an atmosphere to use independent grade, lens, bloom, haze and AO settings. Existing unsuffixed grade settings are the migration baseline.

## Previous import notes
# Hybrid 0.17 EXP — GitHub build import

Source: original bundle commit 6eea052badc0b64137ed9f3ef566655fde0d7870. The standalone archive history cannot be pushed through the GitHub API as a raw pack; this import preserves the remote main ancestry. The Unleashed code is byte-preserved in the numbered ZIP parts (documentation screenshot assets omitted, no build inputs omitted). The Windows workflow verifies and extracts the archive before compilation. The addon source is directly editable.

0.16 EXP graphics revision: session-only tone override (Photo Mode takes priority), VBAO radius and power multipliers. Test AgX bloom at 0 vs 2; VBAO radius at 0.5 vs 2. No DLSS or temporal fix in this revision. Prior setup below.

Rivals Hybrid 0.15 EXP — Windows x64 source, untested

From a clean AC-Probe-repo checkout matching the supplied snapshot, run git switch -c rivals-unleashed-hybrid BEFORE copying the archive contents (including .github) into the checkout. Stage only unleashed, rivals-enhanced, HYBRID.md and .github/workflows/rivals-enhanced.yml. Commit and push this branch to trigger the Windows build. Do not merge to main. Dependencies fetched online; NVIDIA SDK and runtime terms apply.

Back up your installation. With ReShade full addon support, use the built dinput8.dll and 00-NFSRivals-Enhanced.addon64 together in the game directory, not a second Unleashed ASI. Supply the matching NVIDIA SDK retail nvngx_dlss.dll separately. Keep existing INI backup; set AntiAliasing = none for this test, 100% scale. Select AgX or GT7 and enable game motion blur, addon Vector, preview disabled. Test offline driving. New grade controls are session-only. Check first NGX success in ReShade.log and rising evaluation count. Depth polarity is provisional. Still zero jitter; still requires native blur draw and compatible inputs. If unstable revert both binaries and INI. To restore native AA disable experimental DLAA and reselect SMAA T2x. No runtime or compilation validation performed.

# HPR Enhanced v0.4.4 FOV EXP

Based on v0.4.3. Replace HPREnhancedHunter.addon64 with this build; keep existing INI, DLAA and ReShade 6.7.3 (full addon support).

## Session-only FOV experiment
Open Home > HPR Enhanced > Camera FOV (experimental projection). Start parked, disable VMB, native motion blur and AO temporarily (Native SSAO mode, strength 0). Enable experimental FOV and try 125%. Close overlay and compare. Checkbox is off after every restart; 100% is identity. Disable checkbox to stop modifying future uploads; restart the game if any persistent visual artifacts appear. Restore native / Clean DLAA defaults and Ctrl+F12 disable the FOV experiment.

This is a render-side perspective change, NOT a validated engine camera hook. ReShade 6.7.3 map/unmap callbacks intercept full D3D11 dynamic constant-buffer WRITE_DISCARD uploads; only seven sizes and two row locations observed in your captures are accepted, with orthogonality, scale ratio and depth-row guards. The two X/Y projection rows (including translation terms) are multiplied by 100/slider. No changes to executable memory, depth row, camera objects or other settings. No post-process crop/zoom. The slider is tangent scale rather than a literal angle multiplier. Existing velocity/reprojection, culling, AO and other matrices are not adjusted; artifacts, missing geometry, mismatched effects or no visual change are possible. Matching a layout does not prove it is the main camera. CPU reads of mapped GPU upload memory may cause overhead; only a short candidate range is inspected.

GUI reports eligible uploads and patched uploads. If patched stays zero at >100%, the game may use a different upload path (UpdateSubresource, partial maps, deferred contexts, etc.) or the matrix may fail validation. If positive but FOV unchanged, the game may overwrite/use another matrix. Send Hunter.log and screenshots at 100% and 125%; no need to capture while driving. Existing read-only camera capture is retained. Steering is unchanged.

## Verification
Windows x64 addon cross-compiled and linked with Clang/lld-link. CPU test passed on 20 supplied full-resolution vertex buffers from both captures: 100% unchanged, 125% scales only two rows; 20 negative inputs (shadow-map and pixel constant buffers) rejected unchanged. Existing four DXBC patch checksum/instruction boundary tests passed. These tests do not exercise a running D3D11 game or the new callback path; runtime behavior and frame time are unverified.

## Previous v0.4.3 features (retained)
# HPR Enhanced v0.4.3 EXP — Contact HBAO + car proxy rejection

Close the game. Back up your existing HPREnhancedHunter.addon64 and HPR_ShaderHunter/Enhanced.ini. Replace the addon only; keep ReShade 6.7.3 full-addon support and NFS_DLAA. No INI is bundled. Existing controls and camera diagnostics remain.

## Vector Motion Blur
New Rejection Mode in Home > HPR Enhanced > Vector Motion Blur:
- Global: original v0.4.2 depth/velocity weighting and optional edge shortening (the old 0% slider was not a complete bypass).
- Car proxy (default for new setting): global rejection bypassed. Only samples in an adjustable chase-car screen-space/depth proxy are rejected. Protected center pixels blend back toward unblurred color, and the surrounding blur excludes masked samples.
- Off: no depth/velocity or car-mask rejection; still bounds-checks sample UV and computes center motion normally.

The proxy is NOT a verified vehicle/object ID or segmentation mask. It can include scenery, miss the car, or fail with other cameras. Default ellipse center x=50%, y=72% from top, half-width 18%, half-height 22%; depth tolerance 100% compares depth to the central seed. Use magenta mask preview with VMB enabled and native sharpening/CA disabled; adjust mask center and extent to fit the chase-car body. Set depth tolerance 0 for ellipse-only diagnosis; otherwise increase tolerance if the car is only partially covered. Turn preview off before driving. For other camera views select Off or Global. Native motion blur is independent; set it to 0% while testing VMB protection. New INI controls persist.

## Contact HBAO (from v0.4.2)
HBAO now uses independent 0.60 world-unit radius at 100%, distance limit 40 world units at 100%, near-distance fade, normal facing relative to eye ray, and no inherited native fog fade. Native filtering remains; uses exact native AO pass signature and the same normal/depth/projection data. Native SSAO remains available. Try Performance (24 horizon probes), strength/radius/distance 100%, then adjust. Existing HBAO settings carry over, so reset 200% values manually for initial comparison. This is an experimental HBAO-inspired implementation, not NVIDIA HBAO+ SDK. No guaranteed material-specific AO; depth/normal data and native composition still constrain results.

## Camera
Two supplied captures contain full-HD geometry plus native AO and TAA constants. AO projection scales suggest vertical FOV ~57.6 and ~71.8 degrees respectively (perspective assumption). FOV and steering modification remain unimplemented. Read-only camera probe retained.

## Validation
Cross-compiled and linked Windows x64 addon with Clang/lld-link. Host logic test including defaults and camera filters passed. All four existing DXBC patches passed original/modified checksum and instruction boundary validation against supplied shaders. New HLSL is compiled by D3DCompiler at runtime and has not been validated in-game or with a local HLSL compiler. No measured GPU cost. No original game assets distributed. Source, optional CAS shader, and Windows build script included.

## 0.4.6 TAA Soft EXP

Based on the last user-confirmed DLAA-working 0.4.4 pipeline; the 0.4.5 Mountain Morning variant and primary-device restriction are not included in this build. The separate final sharpening toggle remains off by default. For native TAA (without the external DLAA addon), enable **Remove TAA sharpening (native TAA only)** in HPR Enhanced or set `[Native] TAASoftFilter=1`. Off by default to preserve the DLAA path. The patch only matches the exact 8080-byte TAA PS F2E3D082: remove negative lobes in history cubic reconstruction, clamp and normalize the nine runtime current-frame weights, preserve depth/velocity, history clipping, blend and alpha. No game bytecode is shipped. Log `Native patch applied CRC=F2E3D082` confirms replacement draw. Revert by unchecking; use `TAASoftFilter=0` with DLAA. Experimental, not runtime-tested.

## 0.4.7 Detail & Mountain EXP

Restores Mountain Morning (0–100%) and adds mild luminance-only compensated detail (0–100%, start 25–35%) in the existing pre-HUD final composite. No primary-device filter, extra resource slot, new temporal patch, or shader variant switch. The same 80-byte controls ABI is retained; its fixed blur-cap value is packed with two integer slider values, and the shader decodes the original 48px cap. Both new sliders default to zero; the new MountainMorning047 INI key avoids activating stale settings on startup. Native sharpening and native CA must be OFF. With external DLAA leave TAASoftFilter OFF; with native TAA enable it as desired. New sliders do not alter TAA feedback. Runtime coexistence still needs verification.

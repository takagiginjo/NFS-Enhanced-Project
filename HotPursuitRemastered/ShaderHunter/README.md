# Hot Pursuit Remastered Enhanced — Shader Hunter 0.1 EXP

Diagnostic-only x64 D3D11 ReShade addon, minimal API 18 ABI (ReShade 6.7.3 full addon support recommended). No original game or DLAA files replaced. Offline/single-player testing only.

## Installation
Close game; keep existing DLAA setup. Copy HPREnhancedHunter.addon64 beside active ReShade DLL or configured addon directory. Do not overwrite competing DLAA DLLs. Use a writable ordinary Windows path. Confirm Hunter.log and addon load in ReShade. Disable other ReShade effects and shader togglers during captures. Watch-Hunter.ps1 optionally tails the log.

## Controls (game focused)
- Ctrl+F8: capture next frame (up to 20,000 direct draw/dispatch calls).
- Ctrl+F7: cycle small PS + CS / all PS / CS only. Small means <=12 vertices/indices, one instance; heuristic, not proof of fullscreen pass.
- Ctrl+F9 / F10: previous / next candidate, restores previous shader.
- Ctrl+F11: toggle selected shader suppression; expires after eight seconds while frames present, or focus loss.
- Ctrl+F6: mark suspect.
- Ctrl+F12: restore suppression on next present. If game hangs, close and remove addon.

Inspect road markings, foliage, guardrails, car edges for sharpening and wheel wells, under-car shadows and tunnels for AO. Combined passes may break entire image; restore immediately. Repeat with DLAA off using its documented method if needed (preserve first capture folder). Zip HPR_ShaderHunter and include notes on marked shaders and DLAA version.

## Output
Hunter.log, Capture_N_calls.csv (render order, stage, dimensions, opaque RT/DS handles), Capture_N_shaders.csv, Shaders/PS_<CRC32>_<FNV64>.bin and CS equivalents, Suspects.txt. Logs/capture names may overwrite on restart. Compute rows may reflect preceding graphics state. No texture or constant buffer contents.

## Limitations
Diagnostic only, no CAS/GTAO/VMB yet. Direct draw/indexed/dispatch only; indirect draws, internal NGX passes may be missed. D3D11 separate shader objects only. Shader bytecode limit 4 MiB each, 8192 unique shaders, 32768 handle slots, 256 contexts. Startup dump and capture can stutter. Suppression skips draws, not a shader replacement; may produce stale/black output. Not tested in game or native Windows runtime. ReShade headers: https://github.com/crosire/reshade/tree/v6.7.3/include

Build: Build.ps1 (clang/lld-link). Host-only CPU logic test: clang -std=c11 -fdeclspec -Wno-ignored-attributes src/test_hunter.c -o test_hunter && ./test_hunter.

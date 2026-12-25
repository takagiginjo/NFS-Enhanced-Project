# Need for Speed Enhanced

## Introduction

A collection of individual Frostbite and other NFS graphics mods focusing on vehicle-aware motion blur and optional temporal anti-aliasing/lens effects.

| Supported game | Graphics enhancements |
| --- | --- |
| [The Run](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/the-run-vmb2) | Vector motion blur, independent CA/defocus; experimental AO and lens work. |
| [Rivals](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/rivals-unleashed-hybrid) | Unleashed Hybrid: 8/16 VMB, native DLAA, AgX/GT7 tone mapping, atmosphere filters, bloom, haze, vignette, CA and lens softness. |
| [Need for Speed (2015)](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/nfs2015-probe) | Experimental DLAA, velocity reconstruction, lens and grading experiments; reflection/sky artifacts still under investigation. |
| [Payback](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/payback-enhanced-vmb2) | Camera/object VMB, adaptive rejection, independent defocus. |
| [Heat](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/heat-enhanced-vmb2) | Velocity-based shutter and adaptive rejection. |
| [Hot Pursuit Remastered](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/hpr-adaptive-vmb2) | VMB with fence/thin-geometry protection experiments, DLAA and lens/sharpening controls on related builds. |

Features vary by branch and build; successful compilation does not imply in-game validation. Experimental effects may need adjustment or fallback to native rendering.

## How to install

1. Back up your existing mod files and configuration. Close the game.
2. Download the package for your exact game and branch from [Releases](../../releases) or a successful [Actions build](../../actions). Extract the archive; do not install probe/debug artifacts.
3. Install [ReShade 6.8 with full add-on support](https://github.com/crosire/reshade/releases/tag/v6.8.0), where the selected package requires it. Only use add-ons where permitted (offline/single-player recommended).
4. Follow the game's package instructions for the exact directory. Remove previous versions of the same addon; preserve any required companion folders and DLLs. Only install the game-specific binary.
5. Launch and open the ReShade overlay (Home by default). Verify that the mod's panel appears before enabling effects.

An RTX GPU and a compatible separately obtained NVIDIA runtime are required for DLSS/DLAA, where offered; they are not requirements for standalone effects unless the selected build specifically says so.

Rivals Hybrid is a matched package: install its ReShade addon with the matching `dinput8.dll` OR `RivalsUnleashed.asi` with a compatible ASI loader, not both. See [Hybrid instructions](https://github.com/takagiginjo/NFS-Enhanced-Project/blob/rivals-unleashed-hybrid/HYBRID.md). For other titles, keep only the intended title's addon beside its executable.

## Menus and sliders

Motion blur: shutter, intensity, quality and rejection. DLAA/DLSS where offered. Lens/grade: CA, defocus, bloom, vignette and atmosphere where available. Rivals splits DLAA, VMB and Grading & atmosphere into separate sections. Start with neutral lens settings and the lower sample preset where offered.

## Acknowledgements

Thanks to the original Need for Speed Rivals Unleashed project and contributors; its source/license notices are preserved in the Hybrid branch. See the [Shader References](https://github.com/takagiginjo/Shader-References) repository for cross-game VMB lineage.

Thanks to [crosire and the ReShade contributors](https://github.com/crosire/reshade) and the maintainers of the underlying SDKs. Custom rendering and testing by the Enhanced project, with AI-assisted development. All upstream credits and license notices remain applicable. Unofficial community mods.

---

## Previous build notes

## Historical build notes

### Need for Speed Heat — Vector Motion Blur v0.11

Modern centered velocity-based motion blur. Experimental DX11 replacement of both native motion blur variants, with a native-style renderer for comparison. Live intensity, length (25–400%), samples (4–64) and anti-ghosting controls. Enable/variant changes require restart. Payback port remains pending.

Install the matching add-on from [Actions](https://github.com/takagiginjo/NFS-Heat-Payback-MotionBlur/actions) beside the game with ReShade 6.8 full add-on support. Remove earlier versions. See the [Vector Motion Blur reference library](https://github.com/takagiginjo/Shader-References) for lineage. Extreme blur lengths may expose artifacts; v0.11 requires gameplay validation.

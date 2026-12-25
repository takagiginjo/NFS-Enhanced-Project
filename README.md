# Need for Speed Enhanced

PC graphics mods for Need for Speed. **Choose a game below** to open its source branch. These are separate builds, not a single installer. Experimental branches may differ from published packages.

## Supported games and development builds

| Game | Graphics enhancements |
| --- | --- |
| [The Run](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/the-run-vmb2) | Vector motion blur follows camera and vehicle movement. Lens experiments add defocus and edge color separation. |
| [Rivals](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/rivals-unleashed-hybrid) | Combines adaptive blur with tone mapping, haze and lens controls. Temporal filtering and bloom remain experimental. |
| [Need for Speed (2015)](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/nfs2015-probe) | Experimental DLAA and motion reconstruction for night driving. Watch for trails on reflections and artifacts against the sky. |
| [Payback](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/payback-enhanced-vmb2) | Camera and object motion blur with adaptive rejection to reduce trails behind vehicles. Defocus softens the image separately. |
| [Heat](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/heat-enhanced-vmb2) | Replaces native motion blur with a velocity-based shutter. Compare blur length and rejection during high-speed turns. |
| [Hot Pursuit Remastered](https://github.com/takagiginjo/NFS-Enhanced-Project/tree/experiment/hpr-adaptive-vmb2) | Adaptive vector blur targets streaking on thin roadside details such as fences. Related builds include DLAA and sharpening adjustments. |

## Choosing a build

Check the selected branch for requirements, then open [Actions](https://github.com/takagiginjo/NFS-Enhanced-Project/actions) and match the workflow and branch to your game. A successful run may have a downloadable artifact. Do not mix files from different titles.

**Vector motion blur** uses motion vectors to blur moving objects independently of camera movement. Rejection limits how much neighboring surfaces bleed into each other. Where available, start with **Performance (8 samples)** and compare **Quality (16 samples)** on the same scene.

To compare builds, drive the same route and watch the car outline, fences and reflections. The older Heat notes below describe that version only.

---

## Historical build notes

### Need for Speed Heat — Vector Motion Blur v0.11

Modern centered velocity-based motion blur. Experimental DX11 replacement of both native motion blur variants, with a native-style renderer for comparison. Live intensity, length (25–400%), samples (4–64) and anti-ghosting controls. Enable/variant changes require restart. Payback port remains pending.

Install the matching add-on from [Actions](https://github.com/takagiginjo/NFS-Heat-Payback-MotionBlur/actions) beside the game with ReShade 6.8 full add-on support. Remove earlier versions. See the [Vector Motion Blur reference library](https://github.com/takagiginjo/Shader-References) for lineage. Extreme blur lengths may expose artifacts; v0.11 requires gameplay validation.

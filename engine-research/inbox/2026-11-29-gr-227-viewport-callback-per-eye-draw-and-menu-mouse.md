# /gr 2026-11-29: 227 has a sanctioned per-eye Draw seam (the viewport's callback object), and it also carries menu mouse

From: /gr full pass, 2026-11-29 (in /lanes:fullscan). Read online through the GitHub API, nothing built, run or copied.
Source: kwstasg/Unreal-Revived (no licence file: study only), `D3D12Drv/UD3D12RenderDevice.cpp` and `.h`, built
against the same OldUnreal v227k_15 SDK as UGVR (its `PERMISSIONS.md` pins release commit 2ea5408e and the same SDK
zip). For: dossier section 3 (how stereo is driven) and the board rows "menus sit inside the eye rect and mouse X is
scaled" and the vtable-patch risk on `UGameEngine::Draw`.

## The finding

- **A 227 `UViewport` holds a protected `FViewportCallback* OutputDev`, and every frame's Draw goes through it.**
  Unreal Revived reads and replaces it with a tiny accessor subclass (`class FViewportOutputAccessor : public
  UViewport { static FViewportCallback*& Get(UViewport* V) { return V->*(&FViewportOutputAccessor::OutputDev); } };`),
  installs its own `FViewportCallback` subclass that keeps the original, and forwards every method
  (`ViewportDestroyed`, `Draw(UBOOL Blit)`, `InputEvent`, `Key`, `Click`, `MouseDelta`, `MousePosition`,
  `edSetClickLocation`, `GetCursor`, `GetWindowName`). It does this once, at the end of the render device's `Init`.
  `[reported 2026-11-29, read in source]`
- **Its `Draw` override is a per-eye loop over the original `Draw`**: per eye it sets `Viewport->Actor->FovAngle`
  to a culling superset of that eye's OpenXR fov (max of the horizontal tangent and vertical tangent / aspect,
  clamped 5..170 deg), records which eye is drawing, swaps in that eye's scene buffers, calls `Original->Draw(Blit)`,
  then restores FovAngle. The camera itself is turned in script (a 227 `PlayerInteraction.PlayerCalcView` that reads
  the eye pose back through a renderer console command), not in C++. `[reported, read in source]`
- **The same object receives the menu mouse.** Its `Click` and `MousePosition` overrides call a coordinate remap
  (`MapMenuCoordinates`, which undoes a letterbox scale and offset) before forwarding. `[reported, read in source]`

## Why it matters here

- This is the same job UGVR does by patching the stock `UGameEngine` vtable slot 39, but through an object the engine
  already calls through, with no vtable write and no dependence on the slot index. Installing it from
  `ugvr_engine_attach` instead of the render device should work the same, since it needs only the `UViewport*`
  `[hypothesis]`. Check first that `FViewportCallback` and `UViewport::OutputDev` are in the 227k_15 SDK headers in
  the staging copy (Revived compiles against them, so they should be) `[hypothesis]`.
- **For the menu row:** the stock path scales mouse X by rect/window width today (dossier section 3). A
  `MousePosition` / `Click` override is the one place that sees every menu mouse event before UWindow does, so a
  remap there fixes all menus at once `[hypothesis]`. Mind what UWindow actually reads: OldUnreal's UT D3D11Drv
  (below) finds the UWindow cursor by reading `Root.MouseWindow` and the cursor's hot-spot properties through
  reflection, which says some UWindow code reads `Viewport->WindowsMouseX/Y` directly `[reported, read in source]`.
- **Second public reference, same idea at the renderer:** OldUnreal's UT99VulkanDrv `D3D11Drv` (VR added 2026-07-15,
  commit 921b4e09; shipped as experimental in UT 469f RC5) is a render-device-only stereo with a head-locked "virtual
  screen"; its author states on OldUnreal/UnrealTournamentPatches#2086 that "Render no control for engine camera
  position, so 6DOF impossible implement without heavy alter engine". Revived's Draw-callback loop is the answer to
  exactly that limit. `[reported 2026-11-29]`

Credit: Kostas Giannakakis (kwstasg), Unreal Revived; Buggie / SeriousBuggie (OldUnreal) for D3D11Drv VR.

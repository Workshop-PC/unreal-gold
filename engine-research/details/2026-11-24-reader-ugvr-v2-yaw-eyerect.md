# 2026-11-24 reader: UGVR v2, adding bYawOnly and a per-eye picture shape (bEyeRect)

Static work plus an MSVC build in staging. Nothing was launched or deployed.
Folder: `~/github-backups/staging/unreal-gold/ugvr-native-v2/`
- UGVR.cpp, ugvr_axes.h, ugvr_rect.h
- selftest.cpp, selftest_v2.cpp, build.cmd
- UGVR.dll (sha256 begins `350d4b8f6a76be04`), selftest.exe, selftest_v2.exe

v2 starts from the project copy `dev-archive/ugvr-native/UGVR.cpp` (b009). That copy has no data members, reads its settings
with GConfig, and asserts sizeof(UVRGameEngine) == sizeof(UGameEngine). The two new settings follow the same rule:
file-scope globals read with GConfig.
- [compile-verified 2026-11-24] All 77 imports resolve in the shipped System64 DLLs. Exports: `autoclassUVRGameEngine`, `GPackage`.
- [verified-numerically 2026-11-24, n=25] selftest: 15/15 checks pass. selftest_v2: 10/10 checks pass.

## 1. bYawOnly (default True)
- The hook builds the body rotation as R_body = (Pitch 0, game Yaw, Roll 0), then applies R_body * E_eye.
  View pitch and roll therefore come from the headset only. [verified-numerically: game pitch 25 deg and roll 3 deg are
  dropped; head pitch 10 deg and game yaw are kept]
- What this means for aiming. [measured: Engine/Classes]
  - Mouse pitch still accumulates into `ViewRotation.Pitch` (PlayerPawn.uc UpdateRotation, about line 3639).
  - Shots use ViewRotation: `GetAxes(PawnOwner.ViewRotation, X, Y, Z)` in Weapon.uc 635/650 (TraceFire/ProjectileFire),
    and AdjustAim at line 198.
  - The first-person weapon mesh is placed with `SetLocation(Owner.Location + CalcDrawOffset(), Pawn(Owner).ViewRotation)`
    (Inventory.uc 147, 265-267).
  - So with bYawOnly, both the gun model and the shots follow the invisible mouse pitch, not the head.
  - Stop-gap (ini only): set `User.ini [Engine.Input] MouseY=Axis aMouseY Speed=0.0`, so ViewRotation.Pitch stays where
    it is. Shots then go level. [inferred-static]
- How to make shots follow the head later. Do it natively in `UVRGameEngine::Draw`, on the game thread right after
  `ugvr_views`; a script interaction has no head pose, so it would need the native side anyway. [inferred-static]
  1. Keep a body yaw: `BodyYaw = ViewRotation.Yaw - LastHeadYawWritten`. Mouse turning still works, because UpdateRotation
     adds aTurn to ViewRotation.Yaw every tick.
  2. Compute the head (centre-eye) rotation H = R_body * E_head through `OrthoRotation`.
  3. Write `P->ViewRotation = (H.Pitch, H.Yaw, 0)` before the first eye's Super::Draw. Remember `LastHeadYawWritten = H.Yaw - BodyYaw`.
  4. In the hook, build R_body from BodyYaw, not from the Rot that CalcPlayerView returned. That Rot would now already
     contain the head.
  - Result: this frame's RenderOverlays places the gun along the gaze. The next tick's Fire uses the gaze, one frame late.
    Mouse pitch is overwritten every frame.
  - Controller aim later goes in the same place, using a controller pose instead of the head.

## 2. Per-eye picture shape (bEyeRect, default True)
**What I measured**
- [measured] `URender::CreateMasterFrame` copies `Viewport->SizeX/SizeY` (+0xb8/+0xbc) into `Frame->X/Y`
  (Render.dll 0x18002896e; the offsets are static_asserted).
- [measured] UE1 projects with tan(vertical half) = tan(horizontal half) * Y/X. So an eye picture must have the shape
  h/w = tV/tH, where tV = max(tan U, tan(-D)) and tH = max(tan(-L), tan R).
- [measured: ICBIN source]
  - `SetSceneNode(Frame)` sets the D3D viewport to (XB, YB, FX, FY), times ResolutionScale, and sets the device SizeX/Y to the frame size.
  - Lock does not compare the device size with Viewport->SizeX. It only rebuilds when AA, ResolutionScale or the buffer count change.
  - Unlock(Blit) runs the ResScale pass, which draws the whole screen target onto the backbuffer.
  - So a smaller Frame renders into the top-left sub-rect of the same 1280x720 target. No bigger buffer is needed, and
    nothing is reallocated.
- [measured] `UWindowsViewport::Lock` (WinViewport.cpp about 1791) only checks SizeX/SizeY are non-zero.
  227k's own `FRenderToTexState` (Render.h) swaps Viewport SizeX/SizeY in the same way.

**What v2 does**
- For each eye it computes the largest top-left rect with h/w = tV/tH inside BX x BY (`ugvr_rect.h`).
- It calls `ugvr_eye_rect(eye, 0, 0, w, h)`, then `ugvr_eye_next(eye, rendered)`.
  - Rendered fov = {±atan tH, ±atan(tH*h/w)}, taken from the integer rect.
- It sets Viewport->SizeX/Y = w/h, calls Super::Draw, and restores the size.
- If the proxy does not export `ugvr_eye_rect`, v2 falls back to the full backbuffer, exactly like v1.

**What the proxy must do**
- Add the export `void ugvr_eye_rect(int eye, int x, int y, int w, int h)`.
- At that eye's Present1, copy the box (x, y, x+w, y+h) of the backbuffer to (0, 0) of the eye's swapchain image
  (CopySubresourceRegion; the format is R16G16B16A16_FLOAT).
- Submit `subImage.imageRect = {{0,0},{w,h}}` with the fov from ugvr_eye_next.
- The swapchain image (1280x1400) must be at least w x h.

**Sizes**
- [verified-numerically] Example fov (L -0.942, R 0.698, U 0.768, D -0.890 rad; not the real Quest 3 numbers, which are
  unknown until located): tH 1.375, tV 1.235.
  - 1280x720 window: 802x720 per eye.
  - 1024x1024 window: 1024x919.
- A taller window gives more pixels. [inferred-static] WinDrv does not clamp WindowedViewportX/Y itself; Windows'
  max-track size allows a client of about screen height. On a 1080p desktop, `WindowedViewportX=1280` and
  `WindowedViewportY=1024` should open (it may run under the taskbar, which is harmless). That gives about 1140x1024 per
  eye for this fov. `StartupBorderless` uses the desktop size, so it does not help.
- ResolutionScale > 1 only supersamples. The backbuffer, and so the capture, stays at window size.
- Eyes larger than the window need a fork of ICBIN, or the proxy creating a larger target. That is the next step, not now.

**Side effects** [inferred-static]
- Viewport-relative layout is computed in the eye rect, so the HUD and UWindow menus are laid out there.
- Mouse clicks in menus are offset while stereo is on.
- The flat window shows the eye in its top-left, with stale pixels around it.

## Ini additions for v2 (same section as v1)
```
[UGVR.VRGameEngine]
bYawOnly=True
bEyeRect=True
```

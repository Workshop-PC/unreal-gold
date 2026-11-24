# 2026-11-24 reader: SDK, true-stereo hook design, renderer choice, ini facts

Static reading only. The game was never launched, attached to, or written to. Staging folder: `~/github-backups/staging/unreal-gold/`.
Tags: [measured] = read from the shipped binaries or SDK source; [compile-verified] = MSVC build plus static_assert;
[inferred-static] = reasoning from measured facts; [hypothesis] = not checked.

## 1. SDK that matches the installed build

- Installed build: `Version: 227 Subversion: 11`, compiled Aug 15 2026 (Unreal.log). PE TimeDateStamp of Engine.dll is
  0x6a805234 (2026-08-15 11:49 UTC). Engine, Core, Render, ICBINDx11Drv and XOpenGLDrv were all linked between 11:48 and
  11:49 that day, with MSVC linker 14.51. [measured]
- Source: GitHub `OldUnreal/Unreal-testing`, release tag **v227k_15** (published 2026-08-16), tag commit
  `2ea5408e2aa7c955eb087a6f8d2fcce318747d2f`, asset `OldUnreal-UnrealPatch227k-SDK-Windows.zip`
  (sha256 `68a2fe383d426e2ed54197bafffaa0047757d4b32960d63bd0ce82eb7d84e913`). Every file in it is dated 2026-08-15. [measured]
  The "227k_15" tag reports itself as "Subversion 11". `OldUnreal/Unreal-PubSrc` holds UnrealScript only and was last
  pushed in 2024, so it is not the one to use.
- Download: `staging/unreal-gold/dl-sdk-227k_15/`. The zip is there, and so is `sdk/`, the zip unpacked without `ExternalNew/vcpkg`.
  It holds the headers and x64 import libs for Core, Engine, Render and Editor, and **full source** for ICBINDx11Drv,
  XOpenGLDrv, D3D9Drv, OpenGLDrv, WinDrv and Launch. It also has every .uc class (Engine, UnrealShare, UnrealI, UPak). The
  Engine and Render .cpp files are not included. [measured]
- Match check: `vrprobe/VRProbe.dll` is a native UGameEngine subclass. It builds with MSVC 14.44 against the SDK libs.
  All 70 of its Core/Engine imports resolve in the shipped DLLs. 20 static_asserts pin the header layout to offsets read
  from the shipped Engine.dll disassembly (Viewport->Actor 0x60, Console 0x68, Canvas 0x88, RenDev 0x98; Engine->Client
  0x78, Render 0x80, Audio 0x88; FSceneNode Coords 0x40, X 0xe8, XB 0xf0, FX 0x114; PlayerPawn FovAngle 0x4e8,
  FlashScale 0xa60, LocalInteractions 0x978, myHUD 0x948, CameraRegion 0xac0; Client ScreenFlashes 0x74).
  [compile-verified 2026-11-24]

## 2. How a frame is drawn (UGameEngine::Draw, Engine.dll 0x1801c5a80) [measured]

The listing is in `work/UGameEngine_Draw.asm`. Vtable slots were resolved against Render.dll, WinDrv.dll and Engine.dll exports.
1. `Actor->CalcPlayerView(Loc, Rot)` (0x18017b3e0). Each PlayerInteraction with bPlayerCalcView gets PlayerCalcView first,
   and the first one to return true wins. Otherwise `PlayerPawn.PlayerCalcView` runs (ViewRotation, EyeHeight, WalkBob).
   Then GetPointRegion. The result is copied to `_ClientCameraLocation/_ClientCameraRotation`.
2. FlashScale/FlashFog come from the PlayerPawn, but only if `Client->ScreenFlashes`. Then `Viewport->Lock(...)` runs.
3. `Render->CreateMasterFrame(Viewport, Loc, Rot, NULL)` (slot 0x108) builds Frame->Coords from Loc/Rot.
4. `Audio->Update(CameraRegion, Frame->Coords)`, `Render->PreRender`, and Canvas/Console PreRender. The script PreRender
   events go to interactions, then the PlayerPawn, then the HUD overlays.
5. The frame rect is clipped to the canvas, then `FSceneNode::ComputeRenderSize`, then `Render->DrawWorld(Frame)` (slot
   0x130) if `Console->GetDrawWorld()`. Then the rect is restored.
6. HUD scale, then script PostRender (interactions / PlayerPawn -> HUD -> RenderOverlays draws the 1st-person weapon via
   Canvas.DrawActor with this same Frame), then Console->PostRender, Audio->PostRender, and Canvas Reset.
7. `Render->PostRender(Frame)`, then `Viewport->Unlock(Blit)` (which presents), then `Render->FinishMasterFrame()`.

FOV is read from `Viewport->Actor->FovAngle` in two places. ComputeRenderSize reads it as Proj.Z = FX2/tan(FOV/2), and the
same Proj.Z is used for Y. The renderer reads it again on every SetSceneNode (ICBINDx11Drv `SetSceneNode`:
`m_RProjZ = tan(Actor->FovAngle/2)`; vertical extent = aspect*m_RProjZ). So the projection is always symmetric, horizontal-FOV
based, and vertical tan = horizontal tan * Y/X. [measured]

**The last step that decides the picture:** the Loc/Rot passed to CreateMasterFrame. These come right after
CalcPlayerView, so anything written to the actor before that is overwritten by script. FovAngle must also hold the per-eye
value from CreateMasterFrame until the HUD/PostRender of that eye has finished. [measured order; inferred-static conclusion]

## 3. Recommended stereo design

**(a) A native `UVRGameEngine : UGameEngine` that overrides Draw, plus a fork of ICBINDx11Drv under a new package
name (for example `UGVRDx11Drv`) that owns the OpenXR D3D11 session.** [inferred-static]
- Draw re-implements step 1 once. Then, for eye 0 and eye 1, it runs steps 2-7 with
  `EyeLoc = Loc + RotMatrix(Rot)*(head+eye offset in UU)` and `EyeRot = Rot * eye orientation`. Per-eye FovAngle is set
  as described below and restored afterwards. Audio is updated once, from the centre. HitData calls (the editor) and frames
  with no XR pose fall back to `Super::Draw`.
- The eye size is set the way 227k's own render-to-texture does it: swap `Viewport->SizeX/SizeY` while the eye renders
  (`FRenderToTexState`, Render.h). [measured that the engine does this itself]
- Capture point: eye 0 is unlocked with `Unlock(0)`. In stock ICBIN, Blit=0 skips the resolve and Present, so the image
  stays in `m_ScreenBuffTex`. The fork resolves the MSAA, runs its existing final gamma pass into the XR swapchain image
  instead of `m_BackBuffRT`, and releases the image. Eye 1 can then `Unlock(1)` to mirror itself to the flat window. [measured
  ICBIN Unlock; design inferred]
- Why not (b), a wrapper device: it would have to reach into ICBIN's private textures anyway, and the source is right there.
  Why not (c), script interactions: they can change the single camera, but only `Canvas.DrawPortal` can add renders. That
  gives side-by-side portals with an int FOV and no weapon overlay. It is OK as a quick no-C++ sanity test, not as the product.
- Room-scale and hands: the head pose already enters only in Draw (render-side). Later gameplay movement goes into a
  PlayerInteraction PlayerTick. For weapon hands: set the weapon's draw location/rotation from the controller pose before
  PostRender/RenderOverlays.

**Off-centre (asymmetric) projection without changing the projection code:** render a symmetric superset.
Let tH = max(tan(-angleLeft), tan(angleRight)) and tV = max(tan(angleUp), tan(-angleDown)). Set FovAngle = 2*atan(tH) and
make the eye target aspect Y/X = tV/tH. Then either submit `fov = {-atan tH, atan tH, atan tV, -atan tV}`, or crop with
`imageRect` to the real asymmetric fov. Each eye must render with its own OpenXR view orientation. Putting off-axis terms
into ICBIN's Proj matrix instead would desync Render.dll's culling and its screen-space items (coronas, FSceneNode::Project
uses the FX15 centre). [inferred-static]

Coordinates: UE1 is X forward, Y right, Z up, with 65536 units = 360 deg. OpenXR is x right, y up, -z forward.
UE = (-z, x, y) * UUperMetre. A guess for UUperMetre is about 45-50; calibrate live. [hypothesis]

## 4. Renderer and toolchain
- ICBINDx11Drv is the best fit. Its source ships in the SDK, and it was built at the same minute as the shipped DLL. It uses
  `D3D11CreateDevice(nullptr adapter)`, which is fine with a single GTX 1660 Super. OpenXR XR_KHR_D3D11_enable matches it, and so
  does the hard-reset code. Watch for two things: `bUseMultiThreadedDevice`/`bUseDeferredRendering` (default 1) mean
  `m_RenderContext` may be a deferred context, so do the copies on it or turn both off for VR. The default screen format
  is RGBA16 (`UseRGBA16`). [measured]
  Class: `ICBINDx11Drv.ICBINDx11RenderDevice` (from ICBINDx11Drv.int).
- XOpenGLDrv (the current renderer) would need XR_KHR_opengl_enable. Its post-process is only a present shader. [measured]
- Neither renderer has bloom or motion blur. [measured: ICBIN PostFX = MSAAResolve + ResScaling only]
- Compilers: MSVC 14.44 (VS Build Tools 2022) in `D:\VSBuildTools`, run through `vcvars64.bat`; vswhere is not on PATH but
  this is harmless. clang-cl is under VC\Tools\Llvm. llvm-mingw is also installed, but its GNU ABI cannot link to the
  MSVC-built engine. Use MSVC. Required defines: `WIN32 WIN64 _WINDOWS UNICODE _UNICODE` (without `_WINDOWS`, UnThread.h
  pulls in pthread.h). OpenXR loader 1.1.65 headers/lib from `staging/hard-reset/dl-openxr/loader`. `xrprobe/xrprobe.dll`
  (D3D11 session path) builds. [compile-verified 2026-11-24]
- A native-only package needs no .u file: render-device DLLs ship without one, and the probe exports `autoclassUVRProbeGameEngine`.
  [measured]. Engine ini: `[Engine.Engine] GameEngine=<Pkg>.VRGameEngine`. Note: a subclass reads its config from its own
  section, so `[Engine.GameEngine]` (ServerPackages, ServerActors, CacheSizeMegs) must be copied to `[<Pkg>.VRGameEngine]`.
  [hypothesis, UE1 config rule]

## 5. Ini and cheat facts
- Windowed 1280x720 is already set in Unreal.ini: `[WinDrv.WindowsClient] StartupFullscreen=False WindowedViewportX=1280
  WindowedViewportY=720 StartupBorderless=False`. The renderer is set by `[Engine.Engine] GameRenderDevice=` and
  `WindowedRenderDevice=` (both XOpenGLDrv now). Unreal.ini was changed at 23:40, after the last logged run at 23:39, which was
  still 1024x768 fullscreen. `Unreal.ini.broken-stub` is a separate 203-byte file. [measured]
- The intro is `[URL] LocalMap=Unreal.unr` (the flyby). Skip it with a map on the command line (`Unreal.exe Vortex2.unr`,
  NyLeve.unr is next) or by changing LocalMap. Both maps exist in MAPS. [measured maps; command-line form hypothesis]
- VR comfort switches:
  - `[WinDrv.WindowsClient] ScreenFlashes=False` gates the damage/pickup flash in Draw. [measured]
  - `User.ini [Engine.PlayerPawn] bNoFlash=True` zeroes InstantFlash/Fog. [measured]
  - `Bob=0` turns off WalkBob and weapon bob. [measured WalkBob in PlayerCalcView]
  - View shake (roll + ShakeVert in ViewShake/EyeHeight) has no switch; zero Rot.Roll in VRGameEngine::Draw. [measured]
  - VSync: XOpenGL `UseVSync=Adaptive`; ICBIN `UseVSync`. Turn it off under OpenXR.
- Cheats: in standalone play `AdminAccessManager.CanExecuteCheat` always returns true. No bCheatsEnabled is needed, and
  `bNoCheating=True` only limits SetDesiredFOV online. [measured]. Console: `god`, `allammo`, `fly`/`walk`, `ghost`,
  `summon <Pkg.Class>` (the default package is UnrealI). There is no "loaded" cheat. All weapons:
  `summon UnrealShare.AutoMag`, `UnrealShare.Stinger`, `UnrealShare.ASMD`, `UnrealShare.Eightball`, `FlakCannon`,
  `Razorjack`, `GESBioRifle`, `Rifle`, `Minigun`, `QuadShot`, `UPak.CARifle`, `UPak.GrenadeLauncher`, `UPak.RocketLauncher`,
  then `allammo`.

## 6. Open risks
- Script PreRender/PostRender would run twice per frame. Any weapon that clears a flag in RenderOverlays (muzzle flash)
  may show it in only one eye. [hypothesis, check live]
- MSAA + RGBA16 + deferred context: the copy format and the timing of the copy. [inferred-static]

## Files (all under ~/github-backups/staging/unreal-gold/)
dl-sdk-227k_15/ (zip + sdk/), release-notes-v227k_15.md, work/ (UGameEngine_Draw.asm, *.exports.txt, 227ReleaseNotes.txt),
tools/ (iat.py, vt.py, impcheck.py), vrprobe/ (VRProbe.cpp, build.cmd, VRProbe.dll), xrprobe/ (xrprobe.cpp, build.cmd, xrprobe.dll).

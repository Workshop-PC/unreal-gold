# unreal-gold: engine dossier

Every claim carries a tag saying how well it is known: [verified-live YYYY-MM-DD, n=K], [measured YYYY-MM-DD],
[verified-numerically YYYY-MM-DD, n=K], [compile-verified YYYY-MM-DD], [inferred-static], [reported],
[hypothesis], [disproved YYYY-MM-DD]. Untagged means [hypothesis].

## 1. What it is

- Unreal Gold (Unreal + Return to Na Pali), OldUnreal patch **227k** (log: `Version: 227 Subversion: 11`, compiled
  Aug 15 2026), non-Steam copy in `C:\Workshop games\Unreal Gold`. 64-bit game in `System64\Unreal.exe`.
  [measured 2026-11-24]
- Matching SDK: GitHub `OldUnreal/Unreal-testing` release tag **v227k_15** (commit 2ea5408e), asset
  `OldUnreal-UnrealPatch227k-SDK-Windows.zip`: headers + x64 import libs for Core/Engine/Render, full source of
  ICBINDx11Drv, XOpenGLDrv, D3D9Drv, WinDrv, all .uc classes. Same build day as the installed DLLs (MSVC 14.51).
  Unpacked copy: staging `unreal-gold/dl-sdk-227k_15/`. A native UGameEngine subclass compiled against it resolves all
  its imports in the shipped DLLs, with 20 layout static_asserts. [measured + compile-verified 2026-11-24, reader]
- Toolchain: MSVC Build Tools 2022 (14.44) at `D:\VSBuildTools` (vcvars64.bat) for native engine packages (the engine
  is MSVC C++; llvm-mingw's GNU ABI cannot link to it). llvm-mingw clang is fine for the plain-C/COM d3d11 proxy.
  Defines for SDK builds: `WIN32 WIN64 _WINDOWS UNICODE _UNICODE`. [compile-verified 2026-11-24]
- Launch: `System64\Unreal.exe <Map>.unr` goes straight into play (e.g. `NyLeve.unr`, ~8 s). [verified-live 2026-11-24, n=4]

## 2. How it is built

- Renderer for VR: **ICBINDx11Drv** (D3D11), `Unreal.ini [Engine.Engine] GameRenderDevice=ICBINDx11Drv.ICBINDx11RenderDevice`
  (shipped default XOpenGLDrv). It calls `D3D11CreateDevice` (only d3d11 import), reaches DXGI through the device,
  makes a 1280x720 swapchain with `CreateSwapChainForHwnd`: format 10 (R16G16B16A16_FLOAT), 2 buffers, FLIP_DISCARD,
  and presents with **`IDXGISwapChain1::Present1`** (vtable 22), sync 0, flags 0x200 — never Present (slot 8).
  [verified-live 2026-11-24, b006/b007]
- A frame (`UGameEngine::Draw`, Engine.dll 0x1801c5a80): CalcPlayerView (interactions, then script PlayerCalcView) ->
  Viewport Lock -> `Render->CreateMasterFrame(Viewport, Loc, Rot)` (URender vtable 0x108) -> audio, PreRender ->
  `Render->DrawWorld` (0x130) -> script PostRender (HUD; RenderOverlays draws the 1st-person weapon with the same
  frame) -> Render PostRender -> `Viewport->Unlock(Blit)` (presents) -> FinishMasterFrame. [measured 2026-11-24, reader]
- **The last step that decides the camera:** the Loc/Rot handed to CreateMasterFrame. FovAngle
  (`Viewport->Actor->FovAngle`) is read by ComputeRenderSize and by the renderer at every SetSceneNode: the projection
  is always symmetric, horizontal-FOV based, vertical tan = horizontal tan x Y/X. [measured 2026-11-24, reader]
- Axes: UE1 X forward, Y right, Z up (left-handed), 65536 = 360 degrees. OpenXR x right, y up, -z forward.

## 3. Where things are

- Our files (build store `builds/unreal-gold`): `System64\d3d11.dll` (ugvr proxy, source `dev-archive/ugvr`),
  `System64\ugvr\` (ugvr.ini, openxr_loader.dll, ugvr.log). Engine half (stage 1, being built): `System64\UGVR.dll`.
- The ugvr proxy: OpenXR session on its own D3D11 device and thread (ported from hard-reset hrvr), eye pictures handed
  over through keyed-mutex shared textures; `runtime_json` in ugvr.ini points this game alone at the OpenXR
  Simulator. Stage 0 (flat picture in both eyes) runs at 60 FPS in the simulator. [verified-live 2026-11-24, b007]
- Bridge to the engine half (plain C exports of our d3d11.dll): `ugvr_views` (eye views, positions relative to a
  recentre point) and `ugvr_eye_next` (the next Present1 is this eye's picture; eye 0's real present is skipped).
  [compile-verified 2026-11-24]
- The OpenXR Simulator's LOCAL space puts the head at y = 1.7 m (head L(-0.032 1.700 0.000) at rest).
  [measured 2026-11-24, b007]

## 4. Settings and switches

- Window: `Unreal.ini [WinDrv.WindowsClient] StartupFullscreen=False, WindowedViewportX=1280, WindowedViewportY=720`.
  Measured client 1280x720, screen stays 1920x1080. [verified-live 2026-11-24]
- VR effects off: `User.ini [Engine.PlayerPawn] Bob=0` (view + weapon bob), `bNoFlash=True`; `Unreal.ini
  ScreenFlashes=False`. Held (console `get Engine.PlayerPawn Bob` = 0). View shake has no switch (zero Roll in the
  stereo hook). Unreal 1 has no motion blur, DoF, grain or bloom. [verified-live 2026-11-24]
- **UE1 writes its ini files back on exit**: edit them only while the game is closed. [inferred from UE1 behaviour;
  the edits made while closed held, n=3]
- Console: Tilde is unbound; **Tab** opens the typing line; console commands work there. Cheats need no setting in
  single player: `god`, `allammo`, `fly`, `ghost`, `summon <Pkg.Class>`. All weapons: summon UnrealShare
  AutoMag/Stinger/ASMD/Eightball, UnrealI FlakCannon/Razorjack/GESBioRifle/Rifle/Minigun/QuadShot, UPak
  CARifle/GrenadeLauncher/RocketLauncher, walk over them, `allammo`. [verified-live 2026-11-24]
- After a crash the game opens "Unreal Recovery Mode" before anything else; "Run Unreal" continues
  (route `recovery-run-normally.json`). [verified-live 2026-11-24]

## 5. Dead ends

- b005: the proxy asked `dxgi.dll` for `D3D11CreateDevice` (rename slip) -> every device creation E_FAIL, game appError.
  Not a design dead end; fixed in b006. [verified-live 2026-11-24]

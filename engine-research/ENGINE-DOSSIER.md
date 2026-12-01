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
  `System64\ugvr\` (ugvr.ini, openxr_loader.dll, ugvr.log), `System64\UGVR.dll` (engine half, MSVC, source
  `dev-archive/ugvr-native`; settings in `Unreal.ini [UGVR.VRGameEngine]`: bStereo, UUPerMetre=50, bNoRoll,
  bYawOnly, bEyeRect). The engine class stays `Engine.GameEngine`.
- The ugvr proxy: OpenXR session on its own D3D11 device and thread (ported from hard-reset hrvr), eye pictures handed
  over through keyed-mutex shared textures; `runtime_json` in ugvr.ini points this game alone at the OpenXR
  Simulator. Stage 0 (flat picture in both eyes) runs at 60 FPS in the simulator. [verified-live 2026-11-24, b007]
- **True stereo (stage 1) [verified-live 2026-11-24, b010/b011, OpenXR Simulator]:** the proxy LoadLibrary's UGVR.dll
  at the game's first Present1 and calls `ugvr_engine_attach`, which patches the stock UGameEngine vtable slot 39
  (`Draw`, checked against the export and `??_7UGameEngine@@6BUObject@@@`) and URender slot 33 (`CreateMasterFrame`,
  checked against the Render.dll export). Each frame the hooked Draw runs the stock Draw once per eye: FovAngle =
  symmetric superset of the eye fov; Viewport SizeX/Y swapped to the eye rect (713x720 for the Quest 3 profile); the
  CreateMasterFrame hook moves Loc/Rot to the eye (game yaw only + head orientation; eye offset x UUPerMetre). Each
  eye's Draw ends in Present1, where the proxy copies that rect into the eye's shared texture (eye 0's real present is
  skipped) and submits imageRect + the fov actually rendered. Measured: both eye images fresh every XR frame;
  far-wall disparity right-vs-left -3..-7 px (corr 0.93-0.99); head yaw, pitch and roll followed with correct signs;
  ~2.5% of game frames skip a busy eye texture.
- Bridge exports of our d3d11.dll (plain C): `ugvr_views` (positions relative to a recentre point), `ugvr_eye_next`,
  `ugvr_eye_rect`, `ugvr_jl_camera` (BeG0nE camera point).
- With bEyeRect on, menus are laid out inside the eye rect and the menu reads mouse X scaled by rect/window width
  (Confirm Quit's Yes at window x 0.29; route `quit-from-menu-vr.json`). [verified-live 2026-11-24, b011]
- The first-person weapon is placed from ViewRotation (mouse pitch, not the head) and sits very close to the eyes:
  strong disparity (> 200 px). Shots also follow ViewRotation. Both belong to the hands-on-weapons goal.
  [measured 2026-11-24: picture + reader's script reading]
- The OpenXR Simulator's LOCAL space puts the head at y = 1.7 m (head L(-0.032 1.700 0.000) at rest).
  [measured 2026-11-24, b007]

- **Room-scale v4 (b012) [verified-live 2026-12-01, n=2, OpenXR Simulator]:** walking the head moves the PlayerPawn
  with collision (run 2: keys went only to the simulator, the game got none, and the pawn followed the head about 10 m
  down NyLeve's start corridor to its end wall). At the wall the view stops: the head 0.2-0.4 m further in left the
  left-eye picture unchanged (mean |diff| 1.7-4.1 against a still-scene floor of 3.7-6.5), and stepping the head back
  0.15-0.18 m moved it at once (9.8-15.3), the residual used up before the pawn moves back. Unreal.log in both runs:
  0 "head jumped" lines, 1 anchor reset at the start (pawn FemaleOne). v4 logs no pawn location or residual, so the
  stop is measured from pictures; `dev-archive/tools/roomscale_check.py` sums up the log after Quit.
- **The first-person weapon vanishes at a wall because the camera runs ahead of the pawn**
  [measured 2026-12-01, n=2]: pressed against the wall with the residual at its 0.15 m limit, the gun was gone in both
  runs; stepping the head back 0.15 m (residual used up, pawn unmoved) brought it back in the same spot. The stock
  weapon is placed from `Owner.Location + CalcDrawOffset()` with no depth clear (227 `Weapon.RenderOverlays`,
  [reported 2026-11-29, /gr]), so a camera 0.15 m ahead of the pawn ends up past the gun. Whether world depth also
  hides it with the residual at 0 is the test with `RoomMaxResidual=0.0` (steps in the reader's note of 2026-12-01,
  folded here: hold mouse pitch at 0, gun out, walk into a plain wall, compare 0.15 and 0.0 after a relaunch).
- **A sanctioned per-eye seam exists in 227** [reported 2026-11-29, /gr, read in kwstasg/Unreal-Revived, study only,
  no licence]: the viewport's protected `FViewportCallback* OutputDev`; Unreal Revived replaces it once at the end of
  the render device's Init, loops the original `Draw` once per eye (FovAngle set per eye), and remaps menu `Click` /
  `MousePosition` through the same object. An alternative to our UGameEngine vtable patch, and a route for the
  menus-in-the-eye-rect row.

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

- **UGameEngine subclass as `GameEngine=` (UGVR.VRGameEngine, b008/b009):** the game crashed every time in
  `UGameEngine::LoadMap` during Init (Engine.dll +0x1cf516, `this->GLevel` null) before any of our code ran. The
  vtable matched the shipped one slot by slot. Cause [inferred-static, reader]: a native-only class with no .u file has
  no linked script property chain, so the garbage collection inside LoadMap cannot see the engine's GLevel reference
  and clears it. Data members also trip `sizeof(*this)==GetPropertiesSize()`. Use the attach model (vtable patch of the
  stock engine). A stub UGVR.u subclass was not tried. [disproved 2026-11-24, n=2]
- The OpenXR Simulator's `validate_stereo` screenshot timed out (5 s and 20 s) with this game running; disparity was
  measured from the preview window instead (`dev-archive/tools/disparity.py`). [verified-live 2026-11-24]

- b005: the proxy asked `dxgi.dll` for `D3D11CreateDevice` (rename slip) -> every device creation E_FAIL, game appError.
  Not a design dead end; fixed in b006. [verified-live 2026-11-24]

- **A first ugvr launch can fail at ICBINDx11 SetupDevice with 0x08d4bf08** [measured 2026-11-24 by Gold Digger, n=1]:
  `D3D11CreateDevice(flags 0x21)` returned E_FAIL nine times, and the next launch two minutes later, unchanged,
  started. Read the `D3D11CreateDevice(...) ->` line in ugvr.log first; the "GetLastError 127" in Unreal.log is left
  over from an earlier lookup (the proxy had found all 51 exports). Not seen in the 13 launches since.

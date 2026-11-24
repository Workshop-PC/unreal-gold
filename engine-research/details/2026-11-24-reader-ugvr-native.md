# 2026-11-24 reader: UGVR.dll (native UVRGameEngine), first stereo build

Static work and an MSVC build in staging only. Nothing was launched or deployed.
Files are in `~/github-backups/staging/unreal-gold/ugvr-native/`: UGVR.cpp, ugvr_axes.h, selftest.cpp, build.cmd, UGVR.dll, selftest.exe.
UGVR.dll sha256 begins `cd9d09d9c5f21fa4`.

## What it does
- `UVRGameEngine : UGameEngine` is native-only: no .u file. Exports: `autoclassUVRGameEngine`, `GPackage`. [compile-verified 2026-11-24]
- `Draw` falls back to `UGameEngine::Draw` when any of these is true: HitData is set, `bStereo` is off, there is no Actor,
  the bridge is missing, the hook is missing, or `ugvr_views` does not return 1.
- Otherwise, for each eye:
  - FovAngle = 2*atan(tH) in degrees, where tH = max(tan(-L), tan(R)).
  - `ugvr_eye_next(eye, &rendered)`, where rendered = the located pose plus fov {-atan tH, atan tH, atan(tH*SizeY/SizeX), -atan(...)}.
  - Arm the hook, then `UGameEngine::Draw(Viewport, 1, NULL, NULL)`, then restore FovAngle.
- After both eyes: `ugvr_eye_next(-1, NULL)`.
- The hook replaces vtable slot 0x108/8 = 33 of `Engine->Render`. Before patching, the slot is checked against the
  Render.dll export `?CreateMasterFrame@URender@@...`. If they differ it scans the first 96 slots, and if there is still no
  match it refuses to patch and logs that. Install runs in Init (after Super::Init) or at the first Draw; Exit restores the slot.
  It rewrites only the first CreateMasterFrame for the drawing viewport per armed eye, so portals and mirrors are untouched.
- ABI: [measured + compile-verified] FVector is 16 bytes (alignas 16) and FRotator is 12. On x64 MSVC both are passed
  by hidden pointer to a callee-owned copy. The Draw call site (0x1801c5d79) passes r8 = &Loc copy and r9 = &Rot copy.
  The hook is therefore a plain function taking (URenderBase*, UViewport*, FVector*, FRotator*, FScreenBounds*). It calls
  the original with pointers to its own copies. No member-pointer casts are used.
- Bridge: `GetModuleHandleW(L"d3d11.dll")` + `GetProcAddress("ugvr_views"/"ugvr_eye_next")`, retried about every 120 Draws.
  `struct UgvrView { float pos[3]; float quat[4] /*x y z w*/; float fov[4] /*L R U D*/; }` is 44 bytes (static_assert).
- Log lines start with `UGVR:`. They cover: init values; bridge found or missing; hook installed with slot and old/new
  address (or why not); views fresh/no views (on change); and the first eye frame (FovAngle, tanH/tanV, size, pos).
- All 131 imports resolve in the shipped System64 DLLs. The runtime DLL set is the same as Engine.dll's (VCRUNTIME140,
  VCRUNTIME140_1, ucrt). 20 layout static_asserts from the earlier note pass. [compile-verified 2026-11-24]

## Axis conversion (selftest.exe: 15/15 checks pass) [verified-numerically 2026-11-24, n=15]
1. OpenXR is right-handed (x right, y up, -z fwd). UE1 is X fwd, Y right, Z up, which is left-handed. Vector map: ue = M*xr = (-z, x, y), det M = -1.
2. A rotation maps as R_ue = M R_xr M^T. That is a proper rotation, so no hand-flipped angle signs are needed: rotate the XR
   forward (0,0,-1), right (1,0,0) and up (0,1,0) by the quat, then map each with M. This gives the eye's f/r/u in game-view axes.
3. `S = GMath.UnitCoords / R_game` gives the world forward/right/up of the game view (UnMath.h 3105, checked by hand: XAxis = Rot.Vector()).
4. Final axes = S * (f, r, u). `FCoords(0, F, Rt, Up).OrthoRotation()` (UnMath.h 3580, the inverse of 3.) gives the final FRotator.
   Loc' = Loc + S * (M*pos) * UUPerMetre.
5. Checked signs: head yaw right gives UE Yaw +; pitch up gives Pitch +; right ear down gives Roll +; eye +x moves along the
   game's right; head forward/up gives +X/+Z. The composite R_game*E matches its basis exactly.

## Ini (give to the live session; do not edit from here)
```
[Engine.Engine]
GameEngine=UGVR.VRGameEngine

[UGVR.VRGameEngine]
bStereo=True
UUPerMetre=50.0
bNoRoll=True
CacheSizeMegs=256
UseSound=True
bServerSaveInventory=False
ServerActors=IpDrv.UdpBeacon
ServerActors=IpServer.UdpServerQuery
ServerActors=UBrowser.UBrowserUplink
ServerActors=UWebAdmin.WebAdminManager
ServerPackages=Female1skins
ServerPackages=Female2skins
ServerPackages=Male1skins
ServerPackages=Male2skins
ServerPackages=Male3skins
ServerPackages=SkTrooperskins
ServerPackages=UnrealIntegrity
```
The copied keys are every non-comment line of `[Engine.GameEngine]` in the shipped System64\Unreal.ini; Default.ini has
the same lines. Keep `[Engine.GameEngine]` as it is. UGVR.dll goes in System64 next to Engine.dll.

## Unsure
- [hypothesis] Whether the subclass inherits the `[Engine.GameEngine]` values anyway. Copying them is harmless.
  `[Engine.Engine]` driver keys (GameRenderDevice...) are read through GConfig "Engine.Engine" in UnEngineWin.h, so they
  are not copied.
- [hypothesis] Native-only config properties declared in StaticConstructor load from `[UGVR.VRGameEngine]`. That is how
  XOpenGLDrv/ICBIN declare theirs; the first `UGVR: VRGameEngine init (...)` log line shows the values that were read.
- [inferred-static] Each eye's Super::Draw repeats CalcPlayerView, the audio update, and script Pre/PostRender (HUD,
  weapon). Watch for a muzzle flash that shows in one eye only.
- [inferred-static] R_game includes mouse pitch, and head pitch is added on top. A later `bYawOnly` (zero R_game.Pitch)
  is likely wanted. The weapon follows the game view, not the head.
- [inferred-static] Eye 0 and eye 1 both call Present1 with Blit=1. With PrecacheOnFlip, the engine's Precache runs after
  eye 0 and clears the flag.

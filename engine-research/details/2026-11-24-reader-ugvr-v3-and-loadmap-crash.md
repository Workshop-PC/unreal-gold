# UGVR v3 (attach model + bYawOnly + bEyeRect + jitter camera) and why the subclass died in LoadMap

From: static reader lane, 2026-11-24. Drop file for the curator; nothing in the curated notes was edited.

## v3 build

- Where: ~/github-backups/staging/unreal-gold/ugvr-native-v3/ (UGVR.cpp, ugvr_axes.h, ugvr_rect.h, selftest.cpp, selftest_v2.cpp, build.cmd)
- Base: the project's dev-archive/ugvr-native/UGVR.cpp (b010 attach model: globals, GConfig, section [UGVR.VRGameEngine], ugvr_engine_attach, vtable slots 39 Draw and 33 CreateMasterFrame). Not changed in the base:
  - the attach checks
  - the vtable patching
  - the logging style
- Added:
  - `bYawOnly` (default True). Body rotation = game Yaw only. The headset supplies all pitch and roll. When it is off, the old `bNoRoll` still applies.
  - `bEyeRect` (default True). Takes effect only when d3d11.dll exports `ugvr_eye_rect`. Per eye it:
    - picks the largest top-left rect with h/w = tanV/tanH of the superset fov;
    - sets Viewport->SizeX/SizeY (+0xb8/+0xbc) to that rect for the Draw, then restores them;
    - calls `ugvr_eye_rect(eye,0,0,w,h)` before `ugvr_eye_next`;
    - submits the fov actually rendered: ±atan tH, ±atan(tH·h/w).
  - Optional `ugvr_jl_camera(yaw,pitch,roll,x,y,z)`. A missing export means the call is skipped.
    - It is called in HookCreateMasterFrame for eye 0 only, after ApplyEye.
    - It gets the final eye-0 rotation in degrees (FRotator units × 360/65536) and the location in game units.
- Ini, in [UGVR.VRGameEngine]: `bYawOnly=True` and `bEyeRect=True`. Both are the defaults, so the lines are only needed to turn them off.
- [MEASURED] Checks:
  - BUILD-OK.
  - SELFTEST OK and SELFTEST V2 OK.
  - 11 imports, all present in the shipped System64 DLLs.
  - The only export is `ugvr_engine_attach`.
  - No login name in the DLL or the .map.
  - UGVR.dll sha256 f0827da9de6b172d2fdeba8d9b5a7f4310f551a60a54e17b0ebf0a71fdce1849.

## LoadMap crash (b009: native-only UVRGameEngine subclass, no data members)

Fault: Engine.dll+0x1cf516, in UGameEngine::LoadMap, null read at +0xe0.

- [MEASURED] The object is the engine, not a level and not the GameInfo.
  - At 0x1801cf4f0, `rsi = [rsp+0x60]`. LoadMap stores its `this` (rcx at entry) in that slot at 0x1801ce109.
  - The faulting code is `mov rcx,[rsi+0xe0]` / `mov rax,[rcx]`.
  - The MSVC layout dump (/d1reportSingleClassLayoutUGameEngine on the 227k_15 SDK) puts `GLevel` at offset 0xe0. The neighbours are Audio 0x88 and GEntry 0xe8.
  - So `GLevel` was NULL.
- [MEASURED] What runs just before the fault (not loading Entry):
  1. LoadMap compares GLevel's package name with FURL::DefaultEntryMap (`_wcsicmp`). If it is not Entry:
     - it calls this->vfunc 0x100(0);
     - it walks the level actors;
     - it calls `UObject::CollectGarbage(0x4000000 /*RF_Native*/, GLog)` at 0x1801cf4ea (IAT 0x1802fe278).
  2. It calls `Audio->vfunc 0x188`.
  3. It dereferences GLevel, and crashes there.
  GLevel had been valid moments earlier: it is set from StaticLoadObject at 0x1801ce659 and was used at 0x1801cf35e. So it went NULL inside that CollectGarbage.
- [MEASURED] In 227k, `UGameEngine::Serialize` (0x1801d0840) does not serialize GLevel, GEntry or GPendingLevel by hand. It calls UEngine::Serialize and then the TravelData entries, nothing else.
  - GLevel, GEntry, GPendingLevel and NetDriver are script properties: Engine/Classes/GameEngine.uc lines 25-28, `var const Level GLevel;` and so on.
  - So the garbage collector reaches the loaded level only through the engine class's UProperty reference chain.
- [INFERRED] Most likely cause:
  - A native-only class (registered only through `autoclass`, with no .u) never gets a property chain linked from GameEngine's script properties. Its Children are empty, and its PropertyLink/RefLink do not include the inherited `GLevel`/`GEntry` object properties.
  - GC therefore sees no reference from the engine to the level. It purges the level and clears the reference, which is what leaves GLevel NULL. The next `GLevel->` crashes.
  - A UGameEngine instance does not have this problem, because its class came from Engine.u.
  - This also fits the b008 assert `sizeof(*this)==GetClass()->GetPropertiesSize()`. The class's script-side size was GameEngine's, not the C++ subclass's.
- [INFERRED] To the dossier question "does a native-only class lack defaults that LoadMap reads?": yes, but that is not what killed it.
  - The class has no script defaults block and its own config section. So ServerActors/ServerPackages/bServerSaveInventory were empty or zero.
  - That does not matter in single player, and LoadMap does not crash on it.
  - The fatal part is the missing reference chain for GC, not missing default values.
- [GUESS] Two other ways the subclass could have worked:
  - Ship a tiny UGVR.u with `class VRGameEngine extends GameEngine native transient;` so the class is linked like a script class.
  - Keep the instance a real UGameEngine and patch its vtable, which is what b010 does.
  b010 avoids the whole problem and is confirmed working live (coordinator report: true stereo in the simulator). So for the dossier's dead-end entry: "UGameEngine subclass as GameEngine= : dead end. Native-only class has no linked script property chain, so GC drops GLevel at the first non-Entry LoadMap; use the attach model".

Not checked, to stay honest:
- I did not read Core's CollectGarbage to see the exact purge-and-null mechanism.
- I did not look at how UClass::Link treats native-only classes in 227k.

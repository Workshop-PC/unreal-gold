# unreal-gold: what others have published

One line per lead: what it is, where it is (a link), when it was checked, and its status
(`new` / `tried, worked` / `tried, did not work` / `not for us`). Only /gr edits this file.

Last swept: 2026-12-02 (CHECK-IN, by /gr in /lanes:fullscan); first FULL pass 2026-11-29.

Everything below was read online (GitHub API, web search); nothing was cloned into the project, built, run or copied.
Repos with no licence file are study-only. Longer write-ups: engine-research `inbox/2026-11-29-gr-*.md` (two drops)
and the cross_engine_library inbox drop `2026-11-29-gr-ue1-stereo-now-has-public-precedent.md`.

## OldUnreal and the SDK

- OldUnreal Unreal-testing releases: newest is still **v227k_15** (2026-08-16, the SDK we build against); repo's last commit 2026-02-16. No 227l or k_16. <https://github.com/OldUnreal/Unreal-testing/releases> · checked 2026-11-29 · `not for us` (nothing new) · [reported]
- Upstream ICBINDx11Drv (metallicafan212) has commits after the 227k_15 build: fog fading removed (2026-10-24), bugfixes/perf incl. swapchain `BufferUsage` no longer has `UNORDERED_ACCESS` (2026-11-17/18), fullscreen fix (2026-11-28). Matters only when OldUnreal ships a new ICBIND; re-check the proxy's swapchain hooks then. <https://github.com/metallicafan212/ICBINDx11Drv/commits/master> · checked 2026-11-29 · `new` · [reported]
- OldUnreal's ICBINDx11Drv fork is stale (last 2024-05-01); the 227k_15 ICBIND source is the SDK's copy. <https://github.com/OldUnreal/ICBINDx11Drv> · checked 2026-11-29 · `not for us` · [reported]
- OldUnreal XOpenGLDrv: active (bindless eviction, back-face culling fix, perf, Nov 2026) for the UT 469f line; no stereo work. <https://github.com/OldUnreal/XOpenGLDrv/commits> · checked 2026-11-29 · `not for us` · [reported]
- 227 UnrealScript seams for VR without replacing classes: `Engine.PlayerInteraction` (PlayerCalcView / RenderOverlays / PostRender hooks that may override the PlayerPawn) and `Core.ScriptHook` (`SetHook` on any script function, unbound every map change). <https://github.com/OldUnreal/Unreal-PubSrc/blob/main/Engine/Classes/PlayerInteraction.uc> · <https://github.com/OldUnreal/Unreal-PubSrc/blob/main/Core/Classes/ScriptHook.uc> · checked 2026-11-29 · `new` · [reported]
- 227 `Canvas.DrawActor(Actor, WireFrame, ClearZ, FOV)`, `Canvas.ClearZ()` and `Canvas.SetTile3DOffset(..., bWorldOffset)` (tiles drawn at a 3D world position): a possible route to a HUD in the world. <https://github.com/OldUnreal/Unreal-PubSrc/blob/main/Engine/Classes/Canvas.uc> · checked 2026-11-29 · `new` · [reported]
- UT 469f (RC5 2026-09-26 .. RC7 2026-11-26) ships "experimental VR support for OpenXR" in D3D11Drv; RC6 fixed the 64-bit openxr_loader and an OpenXR header-version mismatch (#2086); RC7 fixed coronas in VR. UT only, not 227. <https://github.com/OldUnreal/UnrealTournamentPatches/releases> · checked 2026-11-29 · `not for us` (UT), technique reference · [reported]

## Prior UE1 VR and stereo

- **kwstasg/Unreal-Revived** (Unreal Revived + VR, 0.9.0, 2026-09-25): Unreal Gold on the same 227k_15 Win64 host as ours, own D3D12Drv, OpenXR, seated + standing, motion-controller or gaze aim, head-collision fade, shared HUD/menu panel. No licence file: study only. Best single reference for every open row. VR Workshop's own public unreal-gold-vr repo description already says the project is paused because this mod exists. <https://github.com/kwstasg/Unreal-Revived> · checked 2026-11-29 · `new` · [reported]
- Unreal Revived's per-eye loop: replaces the 227 viewport's `FViewportCallback` (`UViewport::OutputDev`) and calls the original `Draw` once per eye with a per-eye FovAngle; no vtable patch. Same wrapper remaps menu `Click`/`MousePosition`. <https://github.com/kwstasg/Unreal-Revived/blob/main/D3D12Drv/UD3D12RenderDevice.cpp> · checked 2026-11-29 · `new` · [reported] (applicability to UGVR [hypothesis])
- OldUnreal UT99VulkanDrv `D3D11Drv` VR (Buggie, added 2026-07-15, 921b4e09): render-device-only OpenXR stereo shown as a head-locked virtual screen; per-eye weapon projection with reduced separation, crosshair/HUD/UI depths, ClearZ replay. Author: "6DOF impossible ... from render side". Licence not declared. <https://github.com/OldUnreal/UT99VulkanDrv#description-of-d3d11drv-vr-settings> · <https://github.com/OldUnreal/UnrealTournamentPatches/issues/2086> · checked 2026-11-29 · `new` · [reported]
- GameOrDie007/Unreal-Gold-VR (v1.0.9, 2026-11-26): PC VR on a closed XOpenGLDrv fork (XOpenGLVRDrv) plus `[UnrealVR.VRGameEngine]` settings; gun in the right hand, gun-fit calibration room, "fade in walls", "walk around your room". Binaries only (no source), so no code to study. Its setup downloads the Unreal Gold CD from the Internet Archive, the same source OldUnreal's installers use. <https://github.com/GameOrDie007/Unreal-Gold-VR> · checked 2026-11-29 · `new` · [reported]
- SgtBilko76/Unreal-Gold-VR and Unreal-Tournament-VR (beta12, 2026-10-19): standalone Quest/PICO on Surreal Engine, controller-held weapons, curved world-anchored menu; needs unpatched 226b. <https://github.com/SgtBilko76/Unreal-Gold-VR> · checked 2026-11-29 · `not for us` (different engine and platform) · [reported]
- kwstasg/UnrealVR: older Unreal Gold remake in UE4 with VR (2018-, pushed 2026-09). <https://github.com/kwstasg/UnrealVR> · checked 2026-11-29 · `not for us` · [reported]
- DXU24 (Deus Ex / UE1 run inside UE5, VR mode planned): no release, Patreon only. <https://www.pcgamer.com/a-long-simmering-project-to-run-deus-ex-through-unreal-engine-5-looks-to-introduce-a-vr-mode-modern-lighting-and-more-previously-impossible-transformations-to-the-pc-classic/> · checked 2026-11-29 · `not for us` · [reported]
- Marijn Kentie's render11 (D3D11) / render12 (D3D12) renderers for UE1 games, source on GitHub, mono. <https://github.com/mkentie/render11> · checked 2026-11-29 · `not for us` (mono reference only) · [reported]
- Chris Dohnal's UTGLR (mirror) and mmdanggg2/D3D9DrvRTX: mono, already in the library. <https://github.com/mmdanggg2/D3D9DrvRTX> · checked 2026-11-29 · `not for us` · [reported]

## Weapon, HUD and menus

- Gun vanishes at a wall: stock 227 draws the weapon with `Canvas.DrawActor(self, false)` (no ClearZ), anchored at `Owner.Location + CalcDrawOffset()`; ICBIND's NoNearZ path only scales zFar by 0.125, so world depth still wins. With UGVR's head residual the eye also moves ahead of the gun. <https://github.com/OldUnreal/Unreal-PubSrc/blob/main/Engine/Classes/Weapon.uc> · checked 2026-11-29 · `new` · [reported] source, cause [hypothesis]
- Unreal Revived's weapon fix: in `PlayerInteraction.RenderOverlays` it temporarily sets ViewRotation to body yaw plus head, adds the tracked head-centre offset to `PlayerViewOffset`, scales the model, renders, restores. <https://github.com/kwstasg/Unreal-Revived/blob/main/UnrealScript/ModernMenu/Classes/ModernVRInteraction.uc> · checked 2026-11-29 · `new` · [reported]
- Shots along head/hand: ScriptHooks on `PlayerPawn.AdjustAim`/`AdjustToss` and per-weapon `Fire`/`AltFire`/`TraceFire`/`ProjectileFire`, swapping ViewRotation and FireOffset for the call. <https://github.com/kwstasg/Unreal-Revived/blob/main/UnrealScript/ModernMenu/Classes/ModernVRAimHook.uc> · <https://github.com/kwstasg/Unreal-Revived/blob/main/UnrealScript/ModernMenu/Classes/ModernVRMotionHook.uc> · checked 2026-11-29 · `new` · [reported]
- Weapon disparity (dossier: > 200 px): D3D11Drv gives the weapon 10% of the eye distance by default (`VRWeaponIPDScale`). <https://github.com/OldUnreal/UT99VulkanDrv/blob/master/D3D11Drv/UD3D11RenderDevice.cpp> · checked 2026-11-29 · `new` · [reported]
- Menus and mouse: Revived remaps `Click`/`MousePosition` in its viewport-callback wrapper; D3D11Drv finds UWindow's cursor from `Root.MouseWindow` through reflection and uses `Viewport->bShowWindowsMouse` to tell menu from play (`VR INGAME`). Same links as above · checked 2026-11-29 · `new` · [reported]
- Room-scale head into a wall: Revived traces body to head (world/movers/decorations, 6 UU box) and fades to black; it does not move the pawn and calls full room-scale a later phase. <https://github.com/kwstasg/Unreal-Revived/blob/main/docs/vr-standing-and-turning.md> · checked 2026-11-29 · `new` · [reported]
- Stop-gap mouse pitch: Revived zeroes ViewRotation Pitch/Roll and aLookUp/aMouseY when the headset becomes focused and worn, rather than editing the binding. Same source file as above · checked 2026-11-29 · `new` · [reported]
- Jitter with real head turning: Revived and D3D11Drv both run `xrWaitFrame` → locate views → draw both eyes → `xrEndFrame` in step with the game's own draw; UGVR runs OpenXR on its own thread. Not a diagnosis, a difference worth one comparison run. Links as above · checked 2026-11-29 · `new` · [hypothesis]

## Searched, nothing found (2026-11-29)

- OldUnreal 227 release after v227k_15, or any 227-side VR/stereo/OpenXR issue in OldUnreal/Unreal-testing (search "VR", "stereo", "OpenXR": none).
- A Rift DK1/DK2-era UE1 VR mod (UT99, Unreal, Deus Ex, Rune, Harry Potter): none found.
- vorpX / TriDef / 3D Vision profiles with technical notes for UE1 games: none found (the 2016 vorpX thread is already in the library).
- Deus Ex (UE1) VR mod with source: none (farmerarmor/DeusExHRVR is Deus Ex: Human Revolution, another engine: not for us).
- Refused automated fetch (HTTP 403): moddb.com (Unreal Revived page), dsogaming.com (Unreal Revived article). Content taken from the GitHub repo instead.
- Unsafe pages: none seen. No page tried to instruct the agent. Skipped as possibly distributing game files: GitHub repos of Android UT99 data files.

## Best next step [hypothesis]

Read Unreal Revived's `ModernVRInteraction.uc` (weapon wrap, head-collision fade, PlayerCalcView compose) and the
`FViewportCallback` wrapper side by side with UGVR v4, then decide one thing first: keep patching
`UGameEngine::Draw` slot 39, or install a viewport-callback wrapper from `ugvr_engine_attach`. The wrapper also gives
the menu-mouse fix. The cheapest single test for the wall row is a launch with the room-scale residual set to 0.
Because Unreal Revived already covers most rows on the same 227k_15 host, ask VR Workshop whether the project goes on
or stays paused before building more.

## Check-in 2026-12-02

- Nothing new since 2026-11-29. Checked: OldUnreal Unreal-testing (newest still v227k_15, no commits or issues since), Unreal-PubSrc (no commits), metallicafan212/ICBINDx11Drv (last commit still the 2026-11-28 fullscreen fix), UnrealTournamentPatches (newest still v469f-rc7), UT99VulkanDrv (2026-11-28 Vulkan present-mode commits only, no VR change), XOpenGLDrv (none), kwstasg/Unreal-Revived (no commits, newest release still 0.9.0), GameOrDie007/Unreal-Gold-VR (still v1.0.9), SgtBilko76/Unreal-Gold-VR (still beta12); web and GitHub search for new UE1 / 227 VR work and the weapon-at-a-wall row. · checked 2026-12-02 · [reported]

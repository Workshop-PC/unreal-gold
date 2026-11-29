# /gr 2026-11-29: what public 227 VR work does about the gun, the shots and the head in a wall

From: /gr full pass, 2026-11-29 (in /lanes:fullscan). Read online through the GitHub API, nothing built, run or copied.
Sources: OldUnreal/Unreal-PubSrc (227 UnrealScript, public), kwstasg/Unreal-Revived (no licence file: study only,
same v227k_15 host as ours), OldUnreal/UT99VulkanDrv `D3D11Drv` (UT 469, VR since 2026-07-15),
metallicafan212/ICBINDx11Drv (upstream of our renderer). For the board rows: hands on weapons, first-person weapon
disappears against a wall, room-scale (head into a wall), stop-gap mouse pitch.

## 1. Why the gun vanishes at a wall (the open row)

- **The stock weapon is drawn with no depth clear and is anchored to the pawn, not the eye.** 227's
  `Weapon.RenderOverlays` ends with `SetLocation(Owner.Location + CalcDrawOffset(), newRot); Canvas.DrawActor(self,
  false);` (no `ClearZ` argument; `Canvas.DrawActor(Actor, optional WireFrame, optional ClearZ, optional FOV)` and
  `Canvas.ClearZ()` exist), and `Inventory.RenderOverlays` does the same. `[reported 2026-11-29, Unreal-PubSrc]`
- **ICBIND's weapon path does not protect it either.** The render device sees `GUglyHackFlags & HACKFLAGS_NoNearZ`
  for the overlay and switches to a "near-range hack" projection that only multiplies zFar by 0.125 and sets a
  "skip near clipping" flag for the mesh shader (`SetProjectionStateNoCheck`, `UnTriangles.cpp`). That is not a
  depth range that puts the gun in front of the world, so world depth still occludes it. `[reported, read in source]`
- **So in VR, two things combine** `[hypothesis]`: (a) the room-scale residual and the eye offset move the camera
  forward of `Owner.Location` while the gun stays where `CalcDrawOffset` puts it, so the gun ends up at, behind or
  inside the near plane; (b) a wall nearer than the gun's vertices wins the depth test. Cheap test: does the gun come
  back if `RoomMaxResidual` is 0 and the head is held still?
- **Fixes others shipped:**
  - Unreal Revived wraps the weapon render in its `PlayerInteraction.RenderOverlays`: it saves `ViewRotation`,
    `Weapon.PlayerViewOffset` and `DrawScale`, sets ViewRotation to body yaw composed with the head, **adds the tracked
    head-centre translation to `PlayerViewOffset`** ("CalcDrawOffset anchors the first-person weapon at
    Owner.Location ... so the model follows leaning without applying per-eye IPD to the weapon itself"), scales the
    model up for headset depth, calls `PlayerOwner.RenderOverlays(Canvas)`, and restores everything. The renderer gets
    `BEGINVRWEAPONPASS` / `ENDVRWEAPONPASS` console commands around it to tag weapon polygons for their own
    composition. `[reported, read in source]`
  - OldUnreal's UT D3D11Drv gives NoNearZ polygons their own per-eye projection with **reduced separation:
    `VRWeaponIPDScale`, 1.0 = 10% of the eye distance by default**, and records every `ClearZ` so it can replay them
    per eye, plus `VRClearZBeforeHud=True`. Its README says the reduction exists "as the weapon model is rendered
    extremely close" - the same >200 px disparity the dossier measured. `[reported]`
  - UGVR-side equivalent `[hypothesis]`: either offset the gun by the same head residual it adds to the camera, or
    issue `RenDev->ClearZ(Frame)` once after the world and before script PostRender (the stock Draw order in dossier
    section 2 makes that the URender `DrawWorld` return). The ClearZ route alone fixes (b) but not (a).

## 2. Hands on weapons: gun and shots follow head or hand, not mouse pitch

- 227 has two script seams for this without replacing any class: `Engine.PlayerInteraction` (events `PlayerTick`,
  `PreRender`, `PostRender`, `RenderOverlays`, `PlayerCalcView`, `KeyEvent` ..., return true to override the
  PlayerPawn's own) and `Core.ScriptHook` (`SetHook(Function, Callback)`, "all hooks will be unbound EVERY mapchange,
  even upon Load game"). `[reported, Unreal-PubSrc]`
- Unreal Revived uses them: ScriptHooks on `PlayerPawn.AdjustAim` / `AdjustToss` (stock logic, but with the
  head-composed rotation) and on each weapon class's `Fire`, `AltFire`, `ProjectileFire`, `TraceFire`, `PostRender`,
  where it sets `ViewRotation` to the hand or gaze aim and moves `FireOffset` to the muzzle for the call, then
  restores both. Shots are cancelled when a trace from body to muzzle is blocked. State-local functions that
  227's script `FindFunction` cannot find are resolved through a renderer console command. `[reported]`
- Same pattern as BL1GOTYVR's "write, draw, restore" on UE3 (cross_engine_library UE1-3 page), here on UE1.

## 3. Room-scale: the head into a wall

- **Unreal Revived does not move the pawn.** It sweeps a trace from the untracked camera (body) to the tracked head
  centre (`Trace(..., HeadCenter, Anchor, True, Extent, True, 0, 86)`: world, movers and decorations only), then a
  second one with a 6 UU x body-scale box, and fades the view to black by distance (`VRHEADCOLLISION <0..1>`).
  "Physical walking does not move the gameplay collision body through the level"; full room-scale is listed as a
  separate unsolved phase. Owner-validated on a Rift CV1 on walls, corners, low ceilings and a door. `[reported]`
- **Game Or Die's Unreal Gold VR (closed source, binaries only)** lists "fade in walls" and "walk around your room"
  as options, and notes that online "walking around your room moves your player through the game's own movement ...
  it follows a moment behind your head" - the same family of answer as UGVR v4's RoomMove. Its settings live in
  `[UnrealVR.VRGameEngine]`, which suggests a working GameEngine subclass on 227k (our dossier section 5 records the
  native-only subclass dying in LoadMap; "a stub UGVR.u subclass was not tried"). `[reported, README only]`
- So the v4 design (move the pawn with collision, clamp the residual) and the fade are complementary: the clamp stops
  the view going through, the fade covers the last centimetres and thin walls `[hypothesis]`.

## 4. Mouse pitch in VR

Unreal Revived zeroes `ViewRotation.Pitch`, `Roll`, `aLookUp` and `aMouseY` once when the headset becomes focused and
worn (and again after load, remount, recenter), instead of an ini binding. `[reported]`

Credit: Kostas Giannakakis (kwstasg), Unreal Revived; Buggie (OldUnreal), D3D11Drv VR; Metallicafan212, ICBINDx11Drv;
Marco (OldUnreal), ScriptHook; Game Or Die, Unreal Gold VR.

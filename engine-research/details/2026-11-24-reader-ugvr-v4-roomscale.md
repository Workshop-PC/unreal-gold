# UGVR v4 draft: room-scale (walking in the room moves the PlayerPawn, with collision)

From: static reader lane, 2026-11-24. This is a drop file for the curator. I did not edit any curated note. Nothing was deployed or launched.

## Files

- Folder: ~/github-backups/staging/unreal-gold/ugvr-native-v4/ (v3 plus `ugvr_room.h`, `selftest_v4.cpp`, and the room-scale code in UGVR.cpp).
- [MEASURED] Build results:
  - BUILD-OK. SELFTEST, SELFTEST V2 and SELFTEST V4 all pass (v4 is 17 checks).
  - The DLL has the same 11 imports as v3, all present in the shipped System64 DLLs. It exports only `ugvr_engine_attach`. No login name appears in the DLL or the .map.
  - UGVR.dll sha256 b138e15713aa50a69dc4a8f2d11222703ce59698ae19e52300c8340f8ffd12ab.
- Default OFF. Ini settings in [UGVR.VRGameEngine]:

  | Setting | Default | Meaning |
  |---|---|---|
  | `bRoomScale` | False | Turns room-scale on. |
  | `RoomMaxResidual` | 0.15 | Metres. |
  | `RoomMaxStep` | 0.5 | Metres per frame. A larger head jump counts as a recentre and the pawn does not move. |
  | `bRoomStepUp` | True | Tries one step-up when walking into a vertical face. |

  With bRoomScale off, the camera maths is the same as v3.

## Design

The anchor is the point in tracking space that the pawn's centre currently stands for. The loop runs once per frame in HookDraw, before eye 0, on the game thread:

1. Take the head position: the mean of the two eye positions, horizontal part only (xr x and z).
2. Compute the offset (head − anchor). Turn it into a body-relative forward/right move (UE forward = −z_xr, right = x_xr). Then turn that into world units using the body yaw `P->ViewRotation.Yaw` and `UUPerMetre`.
3. Move the pawn with collision (RoomMove, below).
4. Measure what the pawn really moved, convert it back to body-relative metres, and advance the anchor by that amount.
5. Clamp the residual (head − anchor) to `RoomMaxResidual`. If you walk into a wall, the camera goes at most 15 cm past the stopped pawn's centre and then stops. It does not go through the wall. The pawn's collision radius is about 17 game units, roughly 0.34 m at 50 UU/m.
6. In ApplyEye (CreateMasterFrame), each eye's camera offset becomes (eye pos − anchor), so only the residual plus the IPD half remains. Vertical is still a pure camera offset. It is clamped so the eye stays at least 6 game units above the bottom of the collision cylinder: `up ≥ −(EyeHeight + CollisionHeight − 6)/UUPerMetre`.

When the anchor resets, and what happens then:

| Event | Behaviour |
|---|---|
| New pawn, or new `XLevel` (map change) | Anchor resets to the current head. |
| Head jumps more than `RoomMaxStep` in one frame (runtime recentre, tracking loss) | Anchor shifts by the same jump. The pawn does not teleport and the residual is kept. |

When the pawn is moved at all:

- Pawn moves only when all of these hold:
  - `Level->NetMode` is NM_Standalone or NM_ListenServer.
  - `Health > 0`.
  - No `ViewTarget` and not `bBehindView`.
  - Physics is Walking, Falling, Swimming or Flying.
- Otherwise the pawn is left alone and only the residual clamp runs, for example during cutscenes (PHYS_None or interpolating), when dead, or on a net client.

### RoomMove: which engine call and why

[MEASURED] `ULevel::MoveActor` is virtual. The 227k signature is `UBOOL MoveActor(AActor*, FVector Delta, FRotator NewRotation, FCheckResult& Hit, UBOOL Test=0, UBOOL IgnorePawns=0, UBOOL bIgnoreBases=0, UBOOL bNoFail=0)`.

- It sits in vtable slot 0x150: `??_7ULevel@@6BUObject@@@` +0x150 → 0x1801d7b80 `?MoveActor@ULevel@@UEAAHPEAVAActor@@VFVector@@VFRotator@@AEAUFCheckResult@@HHHH@Z`.
- `FarMoveActor(AActor*, FVector Dest, UBOOL Test=0, UBOOL bNoCheck=0, FRotator* =NULL)` is at +0x158 (0x1801d5e80).
- The v4 DLL calls exactly `*0x150` and `*0x158`, so the slots match the SDK headers. Because the calls are virtual, no new imports were needed.
- static_asserts in the DLL check three offsets against the shipped Engine.dll:
  - `XLevel` +0x130 and `Rotation` +0x2e0, taken from moveSmooth's own call.
  - `Physics` +0x422, taken from `AActor::setPhysics` (0x180228469 compares it, 0x1802284b0 writes it).

[MEASURED] `AActor::moveSmooth(FVector)` is exported (0x18021bb70). In 227k it does the following, and nothing else (no step-up and no Physics check):

1. MoveActor(this, Delta, Rotation, Hit).
2. If Hit.Time < 1: slide along `Delta − N(Delta·N)` times (1 − Time), and only if the slide does not point backwards, then MoveActor again.
3. If it still hits: `eventHitWall` (FindFunctionChecked(NAME 309 = HitWall)), then `TwoWallAdjust`, then a third MoveActor.

v4 rebuilds that sequence itself with MoveActor, so it can leave out the HitWall script event and add one step-up:

- For PHYS_Walking, when the hit normal has |Z| < 0.2:
  1. Move up `MaxStepHeight` (25 by default, Pawn.uc).
  2. Move by the rest of the delta.
  3. Move down `MaxStepHeight + 2`.
  4. Keep the result only if it lands on a walkable floor (normal Z ≥ 0.7). Otherwise go back to the saved spot with `FarMoveActor(P, Save, 0, bNoCheck=1)`.
- Then one horizontal slide along the wall.
- `APawn::stepUp` is exported but private, so it was not used.

Options rejected:

- [INFERRED] Setting `Velocity` or `Acceleration`. `APawn::physWalking` recomputes velocity every tick from Acceleration, friction and GroundSpeed (calcVelocity). The distance travelled would be neither exact nor predictable, and it would lag a frame. You would also need to stop exactly when the head stops.
- [INFERRED] `FarMoveActor` on its own: it is a teleport with only an encroachment test, and it does not sweep, so the pawn could tunnel through thin walls.
- `moveSmooth` itself would be acceptable. It was not used because it fires HitWall into script on every wall touch while you lean into a wall.

### Physics and replication

- [INFERRED] PHYS_Walking:
  - Moving the pawn off a ledge leaves it hovering by up to its step height.
  - The next `physWalking` tick runs its floor check: it steps down, or calls setPhysics(PHYS_Falling).
  - Stepping up raises Location.Z between ticks. PlayerPawn's eye-height smoothing (EyeHeight vs OldZ) then smooths that step the same way it smooths stairs.
- [INFERRED] PHYS_Falling: a horizontal MoveActor with collision is harmless, like air control without the limit. You can turn this off by removing Falling from the allowed list if it feels wrong.
- [INFERRED] Replication:
  - Single player and the listen-server host are authoritative, so moving Location directly is fine.
  - On NM_Client the server would correct the position (ClientAdjustPosition) and you would rubber-band, so v4 skips clients.
  - Proper net support would need the head delta sent through ServerMove, which is a script-side job.
- [INFERRED] MoveActor fires `Touch`/`UnTouch`/`Bump` into script, so walking onto pickups and triggers works. Those events run inside UGameEngine::Draw, before the stock Draw and before Lock. If an actor is destroyed there, it leaves a NULL in `Actors[]`, which the renderer already skips. That is a risk, not a measurement. If it ever bites, move RoomScaleStep into a hook on UGameEngine::Tick, before the original Tick, using the last frame's pose.
- The game does not see room-scale motion as Velocity. So there are no footstep sounds or walk animation from room-scale moves, and AI that leads its aim will not lead on them.

### Body yaw, recentre and bYawOnly

- Use room-scale with `bYawOnly=True`, the default. v4 logs a warning if bRoomScale is on and bYawOnly is off.
  - The pawn move always uses the yaw-only basis (`ViewRotation.Yaw`).
  - With bYawOnly off, the residual camera offset in ApplyEye would turn with the game's pitch.
- Body yaw is still the mouse or stick turn. The headset's yaw comes on top of it and does not turn the pawn.
  - Turning with the mouse rotates the room around the pawn. Because the residual is near zero, that is the same as turning around your own head, which is what you want.
  - W/S keys still move along the body yaw, not the head direction.
  - [GUESS] Next step: optionally steer movement by the head yaw, which needs input hooking.
- Recentre: a runtime recentre makes the LOCAL-space head position jump. That is caught by `RoomMaxStep` and only the anchor shifts.
  - [GUESS] A cleaner way: the proxy exports a recentre counter and UGVR resets the anchor whenever it changes.

### Vertical: head height, EyeHeight and crouch

- The camera height is CalcPlayerView's `Location.Z + EyeHeight`, plus the head's vertical offset from the LOCAL origin (startup head height), times UUPerMetre. It is clamped at the floor as described above.
- Collision is never moved vertically. Ducking in the room lowers the camera but not the collision cylinder.
- [MEASURED, SDK] 227k PlayerPawn has real crouching: `bIsCrouching`, `RealCrouchInfo`, `CrouchHeightPct`, `SupportsRealCrouching()`. It is driven by the `bDuck` input button (PlayerPawn.uc 769-772, 1018-1019).
- [GUESS] Physical crouch would need a write `P->bDuck = 1` while the head is more than about 0.35 m below the calibrated standing height. That write must happen before PlayerInput/PlayerTick, i.e. in a hook on UGameEngine::Tick, because input refreshes bDuck. Not drafted.

## Mouse pitch stop-gap: exact shipped line

- [MEASURED] `C:\Workshop games\Unreal Gold\System64\User.ini` line 105 under `[Engine.Input]` (LF line endings) reads exactly `MouseY=Axis aMouseY Speed=6.0`. DefUser.ini has the same line at 105, in System64 and in System. Line 104 is `MouseX=Axis aMouseX Speed=6.0`.
- The stop-gap line is `MouseY=Axis aMouseY Speed=0`. Leaving it empty (`MouseY=`) also works.
- Why the game needs it: User.ini has `bAlwaysMouseLook=True` (line 280), so SmoothMouseY feeds aLookUp (PlayerPawn.uc ~2941-2953). If mouse look were off, mouse Y would drive aForward instead, so be careful if someone flips it.
- Other pitch inputs in the shipped User.ini that are still live:
  - `PageDown=LookDown` (line 58), `Delete=LookUp` (line 65), `End=CenterView` (line 59).
  - `JoyV=Axis aLookUp speed=-3` (line 203).
  - `bLookUpStairs=False` and `bSnapToLevel=False` are already off.
- Rendering ignores the game's pitch with bYawOnly, but weapon aim still follows ViewRotation.Pitch. That is why the binding has to go.

## Not checked

- Nothing here ran live. The step-up and slide behaviour, the Touch-during-Draw risk and the PHYS_Falling feel all need a headset run.
- UUPerMetre = 50 is still the uncalibrated default.

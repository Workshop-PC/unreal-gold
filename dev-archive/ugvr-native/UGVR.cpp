// UGVR.cpp v4 -- UGVR.dll, the engine half of true stereo (reader 2026-11-24; reworked live the same day).
// v4 = v3 plus room-scale, default OFF (bRoomScale=False), staging draft, compile-verified only:
//   Once per frame, before eye 0 and on the game thread, the head's horizontal offset from a tracking-space
//   "anchor" is turned into a world move of the PlayerPawn. That move goes through ULevel::MoveActor (virtual, collision
//   checked, the same call AActor::moveSmooth makes), with one step-up try (walking) and one slide along the wall.
//   The anchor then advances by what the pawn really moved. Only the blocked part stays as the camera offset
//   (residual, clamped to RoomMaxResidual metres). Vertical is never moved: it stays a camera offset, with a floor
//   clamp. Only in NM_Standalone/NM_ListenServer, live pawn, no ViewTarget, not behind view, and physics
//   Walking/Falling/Swimming/Flying. Otherwise the pawn is left alone and the residual clamp still applies.
//   Maths: ugvr_room.h (selftest_v4.cpp). Design notes: inbox 2026-11-24-reader-ugvr-v4-roomscale.md.
// v3 = the project's b010 attach model plus v2's two settings (reader, staging only, compile-verified):
//   - bYawOnly (default True): the render rotation is the game Yaw only (Pitch = Roll = 0), then the head is applied.
//   - bEyeRect (default True): each eye renders into the largest top-left sub-rect of the backbuffer with the eye's
//     shape (h / w = tV / tH). Viewport->SizeX/SizeY are swapped around the stock Draw, the same trick as 227k's
//     FRenderToTexState (Render.h). The rect goes to the proxy through the optional export
//     ugvr_eye_rect(eye, x, y, w, h), called before ugvr_eye_next. If the export is missing: full backbuffer, as b010.
//
// NO ENGINE SUBCLASS (b010). Builds b008/b009 made this a UGameEngine subclass (GameEngine=UGVR.VRGameEngine): the
// game then crashed every time inside UGameEngine::LoadMap during Init (Engine.dll +0x1cf516, null at +0xe0), before
// any of our code ran. The vtable matched the shipped one slot for slot, so the native-only class itself is the
// suspect (no script defaults). Now the stock Engine.GameEngine stays; the d3d11.dll proxy LoadLibrary's this DLL at
// the game's first Present1 and calls ugvr_engine_attach(), which patches UGameEngine's Draw slot (vtable 39, shared
// by every UGameEngine) and URender's CreateMasterFrame slot (33).
//
// Per frame, when the d3d11.dll proxy reports fresh OpenXR views:
//   for eye 0, 1:
//     - FovAngle = symmetric superset of that eye's fov
//     - ugvr_eye_next(eye, &renderedView)
//     - arm the CreateMasterFrame hook
//     - UGameEngine::Draw(Viewport, 1). This ends in Present1; the proxy captures the eye there and skips the
//       real present for eye 0.
//     - restore FovAngle
//   then ugvr_eye_next(-1, NULL).
// The CreateMasterFrame hook (URender vtable slot 0x108, measured in Render.dll 227k_15) rewrites the camera that
// UGameEngine::Draw got from CalcPlayerView. That is the last game-side camera step (see the inbox note
// 2026-11-24-reader-stereo-design.md).
//   final rotation = R_game * E_eye
//   location       = Loc + R_game * (eyePos * UUPerMetre)
//
// ABI note (x64 MSVC): FVector is 16 bytes (alignas(VECTOR_ALIGNMENT), UnMath.h 538) and FRotator 12. A by-value
// parameter whose size is not 1, 2, 4 or 8 bytes is passed as a pointer
// to a temporary copy, and the callee owns that copy. Measured at the call site in UGameEngine::Draw (0x1801c5d79):
//   rdx = Viewport, r8 = &copy of Loc, r9 = &copy of Rot, [rsp+0x20] = Bounds.
// So the hook is a plain function taking (this, Viewport*, FVector*, FRotator*, FScreenBounds*). It calls the
// original the same way, with pointers to its own copies. No member-function-pointer casts are needed.
#include <windows.h>
#include <math.h>
#include <stddef.h>
#include "Engine.h"
#include "UnRender.h"
#include "ugvr_axes.h"
#include "ugvr_rect.h"
#include "ugvr_room.h"

#ifndef UGVR_API
#define UGVR_API __declspec(dllexport)
#endif

// ---- bridge to the d3d11.dll proxy (plain C, resolved at run time) ----
struct UgvrView { float pos[3]; float quat[4]; float fov[4]; };   // == XrEyeView in dev-archive/ugvr/src/ugvr.h
typedef int  (*PFN_ugvr_views)(UgvrView out[2]);
typedef void (*PFN_ugvr_eye_next)(int eye, const UgvrView* rendered);
typedef void (*PFN_ugvr_eye_rect)(int eye, int x, int y, int w, int h);   // optional (v3): backbuffer rect of this eye
static PFN_ugvr_views    GViews   = NULL;
static PFN_ugvr_eye_next GEyeNext = NULL;
static PFN_ugvr_eye_rect GEyeRect = NULL;
typedef void (*PFN_ugvr_jl_camera)(float yaw_deg, float pitch_deg, float roll_deg, float x, float y, float z);   // optional (v3): BeG0nE jitter recorder camera point
static PFN_ugvr_jl_camera GJlCamera = NULL;

static UBOOL ResolveBridge()
{
	if (GViews && GEyeNext)
		return 1;
	static INT Tries = 0;
	if ((Tries++ % 120) != 0)          // retry about every 2 s at 60 fps
		return 0;
	HMODULE h = GetModuleHandleW(L"d3d11.dll");
	if (!h)
		return 0;
	PFN_ugvr_views    v = (PFN_ugvr_views)GetProcAddress(h, "ugvr_views");
	PFN_ugvr_eye_next n = (PFN_ugvr_eye_next)GetProcAddress(h, "ugvr_eye_next");
	if (v && n)
	{
		GViews = v; GEyeNext = n;
		GEyeRect  = (PFN_ugvr_eye_rect)GetProcAddress(h, "ugvr_eye_rect");
		GJlCamera = (PFN_ugvr_jl_camera)GetProcAddress(h, "ugvr_jl_camera");
		GLog->Logf(TEXT("UGVR: bridge found in d3d11.dll (ugvr_views=%p ugvr_eye_next=%p ugvr_eye_rect=%p%ls ugvr_jl_camera=%p%ls)"),
			(void*)v, (void*)n, (void*)GEyeRect, GEyeRect ? TEXT("") : TEXT(" -> eye rect off, full backbuffer"),
			(void*)GJlCamera, GJlCamera ? TEXT("") : TEXT(" -> no jitter camera point"));
		return 1;
	}
	if (Tries == 1)
		GLog->Logf(TEXT("UGVR: d3d11.dll has no ugvr_views/ugvr_eye_next; behaving like UGameEngine"));
	return 0;
}

// ---- the stock engine's Draw, hooked ----
typedef void (*PFN_Draw)(UGameEngine* This, UViewport* Viewport, UBOOL Blit, BYTE* HitData, INT* HitSize);
static PFN_Draw      GOrigDraw = NULL;
static void**        GDrawSlot = NULL;
static const char*   DRAW_EXPORT = "?Draw@UGameEngine@@UEAAXPEAVUViewport@@HPEAEPEAH@Z";
static const char*   GAMEENGINE_VTABLE_EXPORT = "??_7UGameEngine@@6BUObject@@@";
enum { DRAW_SLOT_MEASURED = 39, VTABLE_SEARCH_SLOTS = 96 };   // 39: measured against the shipped Engine.dll (vtcmp, 2026-11-24)

// Settings, section [UGVR.VRGameEngine] in Unreal.ini (read in Init).
static UBOOL bStereo    = 1;      // 1 = each eye drawn on its own every frame
static FLOAT UUPerMetre = 50.f;   // game units per metre of head movement (calibrate live)
static UBOOL bNoRoll    = 1;      // 1 = drop the game's own view roll (view shake) before the head is applied
static UBOOL bYawOnly   = 1;      // 1 = drop the game's Pitch and Roll too: view pitch/roll from the headset only
static UBOOL bEyeRect   = 1;      // 1 = render each eye in a sub-rect of the eye's shape (needs ugvr_eye_rect)
static UBOOL bRoomScale      = 0;     // v4: 1 = walking in the room moves the PlayerPawn (with collision)
static FLOAT RoomMaxResidual = 0.15f; // v4: metres the camera may stay ahead of a blocked pawn
static FLOAT RoomMaxStep     = 0.5f;  // v4: head jump per frame above this (metres) = recentre/tracking loss, no move
static UBOOL bRoomStepUp     = 1;     // v4: try one MaxStepHeight step-up when walking into a vertical face
static const TCHAR* CFG_SECTION = TEXT("UGVR.VRGameEngine");

static void ReadSettings()
{
	GConfig->GetBool (CFG_SECTION, TEXT("bStereo"),    bStereo);
	GConfig->GetFloat(CFG_SECTION, TEXT("UUPerMetre"), UUPerMetre);
	GConfig->GetBool (CFG_SECTION, TEXT("bNoRoll"),    bNoRoll);
	GConfig->GetBool (CFG_SECTION, TEXT("bYawOnly"),   bYawOnly);
	GConfig->GetBool (CFG_SECTION, TEXT("bEyeRect"),   bEyeRect);
	GConfig->GetBool (CFG_SECTION, TEXT("bRoomScale"),      bRoomScale);
	GConfig->GetFloat(CFG_SECTION, TEXT("RoomMaxResidual"), RoomMaxResidual);
	GConfig->GetFloat(CFG_SECTION, TEXT("RoomMaxStep"),     RoomMaxStep);
	GConfig->GetBool (CFG_SECTION, TEXT("bRoomStepUp"),     bRoomStepUp);
}

// ---- CreateMasterFrame hook state ----
typedef FSceneNode* (*PFN_CreateMasterFrame)(URenderBase* This, UViewport* Viewport, FVector* Location, FRotator* Rotation, FScreenBounds* Bounds);
static PFN_CreateMasterFrame GOrigCMF  = NULL;
static void**                GHookSlot = NULL;
static UGameEngine*          GEngineVR = NULL;

// ---- v4 room-scale state (game thread only) ----
static struct FRoomState
{
	UgvrRoom     R;          // anchor in tracking space; R.valid = 0 until the first frame
	APlayerPawn* Pawn;       // pawn the anchor belongs to (new pawn or level = reset)
	ULevel*      Level;
	FLOAT        MinUpM;     // lowest head height offset (metres) that keeps the eye above the cylinder bottom
} GRoom = { { 0, 0, 0, 0, 0 }, NULL, NULL, -1e9f };
static struct FEyeState
{
	UBOOL      Armed;      // rewrite the next CreateMasterFrame for Viewport
	UViewport* Viewport;
	INT        Eye;
	UgvrView   View;
} GEye = { 0, NULL, -1 };

static const char* CMF_EXPORT = "?CreateMasterFrame@URender@@UEAAPEAUFSceneNode@@PEAVUViewport@@VFVector@@VFRotator@@PEAUFScreenBounds@@@Z";
enum { CMF_SLOT_MEASURED = 0x108 / 8 };   // 33

// Render rotation = R_body * E_eye. R_body = game rotation, Yaw only if bYawOnly (Roll also dropped if bNoRoll).
static void ApplyEye(FVector& Loc, FRotator& Rot, const UgvrView& V, FLOAT UUPerMetre, UBOOL bNoRoll)
{
	FRotator R = Rot;
	if (bYawOnly)
	{
		R.Pitch = 0;
		R.Roll  = 0;
	}
	else if (bNoRoll)
		R.Roll = 0;
	const FCoords S = GMath.UnitCoords / R;        // world vectors of the game view: XAxis fwd, YAxis right, ZAxis up
	UgvrV3 f, r, u;
	ugvr_eye_basis_ue(V.quat, f, r, u);            // eye basis relative to the game view, UE axes
	const FVector F  = S.XAxis * (FLOAT)f.x + S.YAxis * (FLOAT)f.y + S.ZAxis * (FLOAT)f.z;
	const FVector Rt = S.XAxis * (FLOAT)r.x + S.YAxis * (FLOAT)r.y + S.ZAxis * (FLOAT)r.z;
	const FVector Up = S.XAxis * (FLOAT)u.x + S.YAxis * (FLOAT)u.y + S.ZAxis * (FLOAT)u.z;
	Rot = FCoords(FVector(0, 0, 0), F, Rt, Up).OrthoRotation();   // inverse of UnitCoords / R (UnMath.h)
	float Pos[3] = { V.pos[0], V.pos[1], V.pos[2] };
	if (bRoomScale && GRoom.R.valid)
	{
		Pos[0] -= (float)GRoom.R.ax;                // only the residual stays as camera offset
		Pos[2] -= (float)GRoom.R.az;
		if (Pos[1] < GRoom.MinUpM)
			Pos[1] = GRoom.MinUpM;
	}
	const UgvrV3 p = ugvr_eye_pos_ue(Pos);
	Loc += (S.XAxis * (FLOAT)p.x + S.YAxis * (FLOAT)p.y + S.ZAxis * (FLOAT)p.z) * UUPerMetre;
}

static FSceneNode* HookCreateMasterFrame(URenderBase* This, UViewport* Viewport, FVector* Location, FRotator* Rotation, FScreenBounds* Bounds)
{
	if (GEye.Armed && Viewport == GEye.Viewport && GEngineVR)
	{
		GEye.Armed = 0;                             // only the first master frame of this eye's Draw (not portals)
		FVector  L = *Location;
		FRotator R = *Rotation;
		ApplyEye(L, R, GEye.View, UUPerMetre, bNoRoll);
		if (GJlCamera && GEye.Eye == 0)             // BeG0nE camera point: final eye-0 view, degrees and game units
		{
			const FLOAT K = 360.f / 65536.f;
			GJlCamera((FLOAT)R.Yaw * K, (FLOAT)R.Pitch * K, (FLOAT)R.Roll * K, L.X, L.Y, L.Z);
		}
		return GOrigCMF(This, Viewport, &L, &R, Bounds);
	}
	return GOrigCMF(This, Viewport, Location, Rotation, Bounds);
}


static UBOOL InstallHook(URenderBase* Render)
{
	if (GOrigCMF)
		return 1;
	if (!Render)
		return 0;
	static UBOOL Failed = 0;
	if (Failed)
		return 0;
	HMODULE hRender = GetModuleHandleW(L"Render.dll");
	void* Expected = hRender ? (void*)GetProcAddress(hRender, CMF_EXPORT) : NULL;
	void** VTable = *(void***)Render;
	INT Slot = -1;
	if (Expected && VTable[CMF_SLOT_MEASURED] == Expected)
		Slot = CMF_SLOT_MEASURED;
	else if (Expected)
		for (INT i = 0; i < 96; i++)
			if (VTable[i] == Expected) { Slot = i; break; }
	if (Slot < 0)
	{
		Failed = 1;
		GLog->Logf(TEXT("UGVR: CreateMasterFrame hook NOT installed (Render class %ls; URender::CreateMasterFrame export %ls)"),
			Render->GetClass()->GetName(), Expected ? TEXT("not found in its vtable") : TEXT("missing"));
		return 0;
	}
	DWORD Old = 0;
	if (!VirtualProtect(&VTable[Slot], sizeof(void*), PAGE_READWRITE, &Old))
	{
		Failed = 1;
		GLog->Logf(TEXT("UGVR: VirtualProtect failed (%u); hook NOT installed"), (unsigned)GetLastError());
		return 0;
	}
	GOrigCMF     = (PFN_CreateMasterFrame)VTable[Slot];
	VTable[Slot] = (void*)&HookCreateMasterFrame;
	VirtualProtect(&VTable[Slot], sizeof(void*), Old, &Old);
	GHookSlot = &VTable[Slot];
	GLog->Logf(TEXT("UGVR: CreateMasterFrame hook installed: %ls vtable %p slot %i (+0x%X), old %p, new %p"),
		Render->GetClass()->GetName(), (void*)VTable, Slot, Slot * 8, (void*)GOrigCMF, (void*)&HookCreateMasterFrame);
	return 1;
}

static void RemoveHook()
{
	if (GHookSlot && GOrigCMF)
	{
		DWORD Old = 0;
		if (VirtualProtect(GHookSlot, sizeof(void*), PAGE_READWRITE, &Old))
		{
			*GHookSlot = (void*)GOrigCMF;
			VirtualProtect(GHookSlot, sizeof(void*), Old, &Old);
			GLog->Logf(TEXT("UGVR: CreateMasterFrame hook removed"));
		}
	}
	GHookSlot = NULL;
	GOrigCMF  = NULL;
}

// v4: move the pawn by Delta (game units, horizontal) with collision. MoveActor first. If blocked by a near-vertical
// face while walking, try one step-up (up MaxStepHeight, on, back down onto walkable floor), else undo. Then one
// slide along the wall (the slide of AActor::moveSmooth, without its HitWall event).
static void RoomMove(APlayerPawn* P, const FVector& Delta)
{
	ULevel* L = P->XLevel;
	FCheckResult Hit(1.f);
	L->MoveActor(P, Delta, P->Rotation, Hit);
	if (Hit.Time >= 1.f)
		return;
	const FVector Rest = Delta * (1.f - Hit.Time);
	if (bRoomStepUp && P->Physics == PHYS_Walking && Hit.Normal.Z < 0.2f && Hit.Normal.Z > -0.2f && P->MaxStepHeight > 0.f)
	{
		const FVector Save = P->Location;
		FCheckResult H1(1.f), H2(1.f), H3(1.f);
		L->MoveActor(P, FVector(0, 0, P->MaxStepHeight), P->Rotation, H1);
		L->MoveActor(P, Rest, P->Rotation, H2);
		L->MoveActor(P, FVector(0, 0, -(P->MaxStepHeight + 2.f)), P->Rotation, H3);
		if (H2.Time > 0.f && H3.Time < 1.f && H3.Normal.Z >= 0.7f)
			return;                                 // stood on the step
		L->FarMoveActor(P, Save, 0, 1);             // undo (bNoCheck: Save was a valid spot a moment ago)
	}
	FVector N = Hit.Normal;
	N.Z = 0.f;
	const FLOAT NN = N.SizeSquared();
	if (NN < 1e-4f)
		return;
	N /= appSqrt(NN);
	FVector Slide = Rest - N * (Rest | N);
	Slide.Z = 0.f;
	if ((Slide | Delta) <= 0.f || Slide.SizeSquared() < 1e-4f)
		return;
	FCheckResult H4(1.f);
	L->MoveActor(P, Slide, P->Rotation, H4);
}

// v4: once per frame before eye 0. Views = this frame's two eyes (tracking space).
static void RoomScaleStep(APlayerPawn* P, const UgvrView Views[2])
{
	const double hx = 0.5 * ((double)Views[0].pos[0] + (double)Views[1].pos[0]);
	const double hz = 0.5 * ((double)Views[0].pos[2] + (double)Views[1].pos[2]);
	GRoom.MinUpM = -(P->EyeHeight + P->CollisionHeight - 6.f) / UUPerMetre;
	if (!GRoom.R.valid || GRoom.Pawn != P || GRoom.Level != P->XLevel)
	{
		ugvr_room_reset(GRoom.R, hx, hz);           // new pawn or level: the pawn stands where the head is now
		GRoom.Pawn  = P;
		GRoom.Level = P->XLevel;
		GLog->Logf(TEXT("UGVR: room-scale anchor reset (pawn %ls, head %f %f)"), P->GetName(), hx, hz);
		return;
	}
	if (ugvr_room_jump(GRoom.R, hx, hz, RoomMaxStep))
		GLog->Logf(TEXT("UGVR: room-scale: head jumped > %f m in one frame (recentre?), anchor shifted, pawn not moved"), RoomMaxStep);

	const BYTE Ph = P->Physics;
	const BYTE NetMode = P->Level ? P->Level->NetMode : (BYTE)NM_Client;
	const UBOOL Allowed = P->XLevel && (NetMode == NM_Standalone || NetMode == NM_ListenServer)
		&& P->Health > 0 && !P->ViewTarget && !P->bBehindView
		&& (Ph == PHYS_Walking || Ph == PHYS_Falling || Ph == PHYS_Swimming || Ph == PHYS_Flying);
	if (Allowed)
	{
		double f, r;
		ugvr_room_offset(GRoom.R, hx, hz, f, r);
		if (f * f + r * r > 1e-8)
		{
			const INT Yaw = P->ViewRotation.Yaw;      // body yaw = what CalcPlayerView hands to CreateMasterFrame
			double wx, wy;
			ugvr_room_world(Yaw, f, r, UUPerMetre, wx, wy);
			const FVector Old = P->Location;
			RoomMove(P, FVector((FLOAT)wx, (FLOAT)wy, 0.f));
			const FVector Moved = P->Location - Old;
			double mf, mr;
			ugvr_room_body(Yaw, Moved.X, Moved.Y, UUPerMetre, mf, mr);
			ugvr_room_advance(GRoom.R, mf, mr);
		}
	}
	ugvr_room_clamp(GRoom.R, hx, hz, RoomMaxResidual);
}

static void HookDraw(UGameEngine* This, UViewport* Viewport, UBOOL Blit, BYTE* HitData, INT* HitSize)
{
	guard(UGVR::HookDraw);
	if (This != GEngineVR || HitData || !bStereo || !Viewport || !Viewport->Actor || !GIsRunning || !ResolveBridge()
		|| !InstallHook(This->Render))
	{
		GOrigDraw(This, Viewport, Blit, HitData, HitSize);
		return;
	}

	UgvrView Views[2];
	const UBOOL Fresh = GViews(Views) == 1;
	static INT LastFresh = -1;
	if ((INT)Fresh != LastFresh)
	{
		GLog->Logf(TEXT("UGVR: %ls"), Fresh ? TEXT("views fresh, stereo on") : TEXT("no fresh views, mono"));
		LastFresh = Fresh;
	}
	if (!Fresh || Viewport->SizeX <= 0 || Viewport->SizeY <= 0)
	{
		GOrigDraw(This, Viewport, Blit, HitData, HitSize);
		return;
	}

	APlayerPawn* P       = Viewport->Actor;
	const FLOAT  OldFov  = P->FovAngle;
	const INT    BX      = Viewport->SizeX;       // backbuffer (window client) size
	const INT    BY      = Viewport->SizeY;
	const UBOOL  UseRect = bEyeRect && GEyeRect != NULL;
	static UBOOL LoggedFirst = 0;
	if (bRoomScale)
		RoomScaleStep(P, Views);                    // before CalcPlayerView of eye 0: both eyes see the moved pawn

	for (INT Eye = 0; Eye < 2; Eye++)
	{
		const UgvrView& V   = Views[Eye];
		const DOUBLE tH     = ugvr_superset_tan(V.fov);
		const DOUBLE tVNeed = ugvr_superset_tan_v(V.fov);
		const UgvrRect Rc   = UseRect ? ugvr_eye_rect(BX, BY, tH, tVNeed) : UgvrRect{ 0, 0, BX, BY };
		const DOUBLE tV     = tH * (DOUBLE)Rc.h / (DOUBLE)Rc.w;   // vertical this picture really covers (tanV = tanH * Y/X)
		UgvrView Rendered = V;
		Rendered.fov[0] = (FLOAT)-atan(tH);
		Rendered.fov[1] = (FLOAT) atan(tH);
		Rendered.fov[2] = (FLOAT) atan(tV);
		Rendered.fov[3] = (FLOAT)-atan(tV);

		P->FovAngle   = (FLOAT)(2.0 * atan(tH) * 180.0 / PI);
		GEye.Viewport = Viewport;
		GEye.Eye      = Eye;
		GEye.View     = V;
		GEye.Armed    = 1;
		if (UseRect)
			GEyeRect(Eye, Rc.x, Rc.y, Rc.w, Rc.h);
		GEyeNext(Eye, &Rendered);
		if (!LoggedFirst)
			GLog->Logf(TEXT("UGVR: first eye frame: eye %i FovAngle %f tanH %f tanV %f (needed %f) rect %i,%i %ix%i of %ix%i pos (%f %f %f)"),
				Eye, P->FovAngle, tH, tV, tVNeed, Rc.x, Rc.y, Rc.w, Rc.h, BX, BY, V.pos[0], V.pos[1], V.pos[2]);

		// FRenderToTexState trick (Render.h): URender::CreateMasterFrame copies Viewport->SizeX/SizeY (+0xb8/+0xbc)
		// into Frame->X/Y, and ICBIN SetSceneNode sets its D3D viewport to (XB, YB, FX, FY). So the eye lands in the
		// top-left Rc.w x Rc.h of ICBIN's screen target. The final pass copies the whole target to the backbuffer.
		Viewport->SizeX = Rc.w;
		Viewport->SizeY = Rc.h;
		GOrigDraw(This, Viewport, 1, NULL, NULL);
		Viewport->SizeX = BX;
		Viewport->SizeY = BY;
		GEye.Armed  = 0;
		P->FovAngle = OldFov;
	}
	LoggedFirst = 1;
	GEyeNext(-1, NULL);
	unguard;
}

static UBOOL PatchSlot(void** Slot, void* New)
{
	DWORD Old = 0;
	if (!VirtualProtect(Slot, sizeof(void*), PAGE_READWRITE, &Old))
		return 0;
	*Slot = New;
	VirtualProtect(Slot, sizeof(void*), Old, &Old);
	return 1;
}

// Called once by the d3d11.dll proxy, on the game thread, at the game's first Present1 (inside the stock Draw, so the
// engine, viewport and renderer all exist). Returns 1 when the Draw hook is in place.
extern "C" __declspec(dllexport) int ugvr_engine_attach()
{
	if (GOrigDraw)
		return 1;
	UEngine* E = UEngine::GEngine;
	if (!E || !E->IsA(UGameEngine::StaticClass()))
	{
		GLog->Logf(TEXT("UGVR: attach refused: no UGameEngine (GEngine %p)"), (void*)E);
		return 0;
	}
	ReadSettings();
	HMODULE hEngine = GetModuleHandleW(L"Engine.dll");
	void*  Expected = hEngine ? (void*)GetProcAddress(hEngine, DRAW_EXPORT) : NULL;
	void** VTable   = *(void***)E;
	INT    Slot     = -1;
	if (Expected && VTable[DRAW_SLOT_MEASURED] == Expected)
		Slot = DRAW_SLOT_MEASURED;
	else if (Expected)
		for (INT i = 0; i < VTABLE_SEARCH_SLOTS; i++)
			if (VTable[i] == Expected) { Slot = i; break; }
	void* Stock = hEngine ? (void*)GetProcAddress(hEngine, GAMEENGINE_VTABLE_EXPORT) : NULL;
	if (Slot < 0 || VTable != Stock)
	{
		GLog->Logf(TEXT("UGVR: attach refused: Draw slot %i, engine vtable %p, stock UGameEngine vtable %p (class %ls)"),
			Slot, (void*)VTable, Stock, E->GetClass()->GetName());
		return 0;
	}
	GEngineVR = (UGameEngine*)E;
	GOrigDraw = (PFN_Draw)VTable[Slot];
	if (!PatchSlot(&VTable[Slot], (void*)&HookDraw))
	{
		GOrigDraw = NULL;
		GLog->Logf(TEXT("UGVR: attach failed: VirtualProtect %u"), (unsigned)GetLastError());
		return 0;
	}
	GDrawSlot = &VTable[Slot];
	GLog->Logf(TEXT("UGVR: attached v4 (bStereo=%i UUPerMetre=%f bNoRoll=%i bYawOnly=%i bEyeRect=%i bRoomScale=%i RoomMaxResidual=%f RoomMaxStep=%f bRoomStepUp=%i): UGameEngine vtable %p slot %i, old %p, new %p"),
		(INT)bStereo, UUPerMetre, (INT)bNoRoll, (INT)bYawOnly, (INT)bEyeRect, (INT)bRoomScale, RoomMaxResidual, RoomMaxStep, (INT)bRoomStepUp, (void*)VTable, Slot, (void*)GOrigDraw, (void*)&HookDraw);
	if (bRoomScale && !bYawOnly)
		GLog->Logf(TEXT("UGVR: warning: bRoomScale with bYawOnly=False: the residual camera offset turns with the game pitch; use bYawOnly=True"));
	InstallHook(GEngineVR->Render);
	return 1;
}

// ---- layout and ABI checks (offsets read from the shipped 227k_15 Engine.dll; see the inbox note) ----
static_assert(sizeof(UgvrView) == 44, "UgvrView must match XrEyeView");
static_assert(sizeof(FVector) == 16 && sizeof(FRotator) == 12, "FVector (alignas 16) and FRotator are not 1/2/4/8 bytes, so x64 passes them by hidden pointer");
static_assert(offsetof(UViewport, Actor)   == 0x60, "Viewport->Actor");
static_assert(offsetof(UViewport, Console) == 0x68, "Viewport->Console");
static_assert(offsetof(UViewport, Canvas)  == 0x88, "Viewport->Canvas");
static_assert(offsetof(UViewport, RenDev)  == 0x98, "Viewport->RenDev");
static_assert(offsetof(UViewport, SizeX) == 0xb8 && offsetof(UViewport, SizeY) == 0xbc, "Viewport->SizeX/Y (URender::CreateMasterFrame 0x18002896e copies them to Frame->X/Y)");
static_assert(offsetof(UEngine, Client) == 0x78, "Engine->Client");
static_assert(offsetof(UEngine, Render) == 0x80, "Engine->Render");
static_assert(offsetof(UEngine, Audio)  == 0x88, "Engine->Audio");
static_assert(offsetof(FSceneNode, Coords) == 0x40, "Frame->Coords");
static_assert(offsetof(FSceneNode, X)  == 0xe8, "Frame->X");
static_assert(offsetof(FSceneNode, XB) == 0xf0, "Frame->XB");
static_assert(offsetof(FSceneNode, FX) == 0x114, "Frame->FX");
static_assert(offsetof(FSceneNode, Proj) == 0x130, "Frame->Proj");
static_assert(offsetof(APlayerPawn, FovAngle) == 0x4e8, "PlayerPawn->FovAngle");
static_assert(offsetof(APlayerPawn, FlashScale) == 0xa60, "PlayerPawn->FlashScale");
static_assert(offsetof(APlayerPawn, FlashFog) == 0xa70, "PlayerPawn->FlashFog");
static_assert(offsetof(APlayerPawn, LocalInteractions) == 0x978, "PlayerPawn->LocalInteractions");
static_assert(offsetof(UPlayerInteraction, NextInteraction) == 0x50, "Interaction->NextInteraction");
static_assert(offsetof(APlayerPawn, myHUD) == 0x948, "PlayerPawn->myHUD");
static_assert(offsetof(APlayerPawn, CameraRegion) == 0xac0, "PlayerPawn->CameraRegion");
static_assert(offsetof(UClient, ScreenFlashes) == 0x74, "Client->ScreenFlashes");
static_assert(offsetof(AActor, XLevel) == 0x130, "Actor->XLevel (AActor::moveSmooth 0x18021bc17 reads +0x130 as the level)");
static_assert(offsetof(AActor, Rotation) == 0x2e0, "Actor->Rotation (moveSmooth 0x18021bc1e passes +0x2e0 as MoveActor NewRotation)");
static_assert(offsetof(AActor, Physics) == 0x422, "Actor->Physics (AActor::setPhysics 0x180228469 compares and 0x1802284b0 writes +0x422)");

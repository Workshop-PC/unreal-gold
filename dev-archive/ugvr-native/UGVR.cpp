// UGVR.cpp -- UGVR.dll, the engine half of true stereo (reader 2026-11-24; reworked live the same day).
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

#ifndef UGVR_API
#define UGVR_API __declspec(dllexport)
#endif

// ---- bridge to the d3d11.dll proxy (plain C, resolved at run time) ----
struct UgvrView { float pos[3]; float quat[4]; float fov[4]; };   // == XrEyeView in dev-archive/ugvr/src/ugvr.h
typedef int  (*PFN_ugvr_views)(UgvrView out[2]);
typedef void (*PFN_ugvr_eye_next)(int eye, const UgvrView* rendered);
static PFN_ugvr_views    GViews   = NULL;
static PFN_ugvr_eye_next GEyeNext = NULL;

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
		GLog->Logf(TEXT("UGVR: bridge found in d3d11.dll (ugvr_views=%p ugvr_eye_next=%p)"), (void*)v, (void*)n);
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
static const TCHAR* CFG_SECTION = TEXT("UGVR.VRGameEngine");

static void ReadSettings()
{
	GConfig->GetBool (CFG_SECTION, TEXT("bStereo"),    bStereo);
	GConfig->GetFloat(CFG_SECTION, TEXT("UUPerMetre"), UUPerMetre);
	GConfig->GetBool (CFG_SECTION, TEXT("bNoRoll"),    bNoRoll);
}

// ---- CreateMasterFrame hook state ----
typedef FSceneNode* (*PFN_CreateMasterFrame)(URenderBase* This, UViewport* Viewport, FVector* Location, FRotator* Rotation, FScreenBounds* Bounds);
static PFN_CreateMasterFrame GOrigCMF  = NULL;
static void**                GHookSlot = NULL;
static UGameEngine*          GEngineVR = NULL;
static struct FEyeState
{
	UBOOL      Armed;      // rewrite the next CreateMasterFrame for Viewport
	UViewport* Viewport;
	INT        Eye;
	UgvrView   View;
} GEye = { 0, NULL, -1 };

static const char* CMF_EXPORT = "?CreateMasterFrame@URender@@UEAAPEAUFSceneNode@@PEAVUViewport@@VFVector@@VFRotator@@PEAUFScreenBounds@@@Z";
enum { CMF_SLOT_MEASURED = 0x108 / 8 };   // 33

static void ApplyEye(FVector& Loc, FRotator& Rot, const UgvrView& V, FLOAT UUPerMetre, UBOOL bNoRoll)
{
	FRotator R = Rot;
	if (bNoRoll)
		R.Roll = 0;
	const FCoords S = GMath.UnitCoords / R;        // world vectors of the game view: XAxis fwd, YAxis right, ZAxis up
	UgvrV3 f, r, u;
	ugvr_eye_basis_ue(V.quat, f, r, u);            // eye basis relative to the game view, UE axes
	const FVector F  = S.XAxis * (FLOAT)f.x + S.YAxis * (FLOAT)f.y + S.ZAxis * (FLOAT)f.z;
	const FVector Rt = S.XAxis * (FLOAT)r.x + S.YAxis * (FLOAT)r.y + S.ZAxis * (FLOAT)r.z;
	const FVector Up = S.XAxis * (FLOAT)u.x + S.YAxis * (FLOAT)u.y + S.ZAxis * (FLOAT)u.z;
	Rot = FCoords(FVector(0, 0, 0), F, Rt, Up).OrthoRotation();   // inverse of UnitCoords / R (UnMath.h)
	const UgvrV3 p = ugvr_eye_pos_ue(V.pos);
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
	if (!Fresh)
	{
		GOrigDraw(This, Viewport, Blit, HitData, HitSize);
		return;
	}

	APlayerPawn* P      = Viewport->Actor;
	const FLOAT  OldFov = P->FovAngle;
	const DOUBLE Aspect = Viewport->SizeX > 0 ? (DOUBLE)Viewport->SizeY / (DOUBLE)Viewport->SizeX : 0.5625;
	static UBOOL LoggedFirst = 0;

	for (INT Eye = 0; Eye < 2; Eye++)
	{
		const UgvrView& V = Views[Eye];
		const DOUBLE tH = ugvr_superset_tan(V.fov);
		const DOUBLE tV = tH * Aspect;                 // vertical the picture really covers (vert tan = horiz tan * Y/X)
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
		GEyeNext(Eye, &Rendered);
		if (!LoggedFirst)
			GLog->Logf(TEXT("UGVR: first eye frame: eye %i FovAngle %f (tanH %f tanV %f, %ix%i) pos (%f %f %f)"),
				Eye, P->FovAngle, tH, tV, Viewport->SizeX, Viewport->SizeY, V.pos[0], V.pos[1], V.pos[2]);
		GOrigDraw(This, Viewport, 1, NULL, NULL);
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
	GLog->Logf(TEXT("UGVR: attached (bStereo=%i UUPerMetre=%f bNoRoll=%i): UGameEngine vtable %p slot %i, old %p, new %p"),
		(INT)bStereo, UUPerMetre, (INT)bNoRoll, (void*)VTable, Slot, (void*)GOrigDraw, (void*)&HookDraw);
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

// ugvr_stereo.cpp: true stereo for Unreal Gold (OldUnreal 227k x64, ICBINDx11Drv) - the proxy's half.
//
// STAGE 1 (2026-11-24). The engine half is the native package UGVR.dll (class UGVR.VRGameEngine, MSVC, built
// against the 227k_15 SDK). Each frame its Draw runs the game's own UGameEngine::Draw once per eye, from that
// eye's camera, and each of those ends in Present1 on the game swapchain. The two halves talk through two plain C
// exports of this d3d11.dll (added to the .def by build.sh), so the different compilers never share a C++ type:
//
//   int  ugvr_views(XrEyeView out[2])                 newest located eye views. Positions are RELATIVE TO THE
//                                                      RECENTRE POINT (the simulator's LOCAL space puts the head at
//                                                      y = 1.7 m; the game camera already sits at eye height).
//   void ugvr_eye_next(int eye, const XrEyeView* v)   the next Present1 on the game swapchain is this eye's
//                                                      picture, rendered with view v (pose as given by ugvr_views,
//                                                      fov as really rendered). eye = -1: back to flat.
//
// At that Present1 the backbuffer is copied into the eye's shared texture (stereo_capture_eye, ugvr_frame.cpp),
// with the view it was rendered with; eye 0's real present is skipped, so the flat window shows the right eye.
#include "ugvr.h"

static CRITICAL_SECTION g_cs;
static bool g_cs_ok = false;
static volatile LONG g_pending_eye = -1;       // set by the engine half before its Draw for that eye
static XrEyeView g_pending_view[2];            // what each eye is being rendered with (absolute LOCAL pose)
static XrEyeView g_committed[2];               // the view that goes with each eye's newest captured picture
static bool g_committed_ok[2] = { false, false };
static bool g_origin_ok = false;
static float g_origin[3] = { 0, 0, 0 };        // recentre point: eye midpoint at the first stereo frame
static volatile LONG g_took = 0;               // eyes captured since the last flat-path check
static unsigned g_eye_frames[2] = { 0, 0 };
static const unsigned kLogEveryEyePictures = 1800;   // one status line per eye every 1800 pictures (30 s at 60 Hz)

static void lock() { if (g_cs_ok) EnterCriticalSection(&g_cs); }
static void unlock() { if (g_cs_ok) LeaveCriticalSection(&g_cs); }

bool stereo_install() {
    InitializeCriticalSection(&g_cs);
    g_cs_ok = true;
    ugvr_log("stereo: stage 1 (engine half = UGVR.VRGameEngine; exports ugvr_views, ugvr_eye_next)");
    return true;
}

void stereo_recenter() { lock(); g_origin_ok = false; unlock(); ugvr_log("stereo: recentre"); }

extern "C" __declspec(dllexport) int ugvr_views(XrEyeView out[2]) {
    XrEyeView v[2];
    if (!ugvr_latest_views(v)) return 0;
    lock();
    if (!g_origin_ok) {
        for (int i = 0; i < 3; i++) g_origin[i] = 0.5f * (v[0].pos[i] + v[1].pos[i]);
        g_origin_ok = true;
        ugvr_log("stereo: recentre point (%.3f %.3f %.3f)", g_origin[0], g_origin[1], g_origin[2]);
    }
    for (int e = 0; e < 2; e++) {
        out[e] = v[e];
        for (int i = 0; i < 3; i++) out[e].pos[i] -= g_origin[i];
    }
    unlock();
    return 1;
}

extern "C" __declspec(dllexport) void ugvr_eye_next(int eye, const XrEyeView* rendered) {
    if (eye == 0 || eye == 1) {
        if (!rendered) return;
        lock();
        g_pending_view[eye] = *rendered;
        for (int i = 0; i < 3; i++) g_pending_view[eye].pos[i] += g_origin[i];   // back to absolute LOCAL for OpenXR
        unlock();
        static bool said = false;
        if (!said) {
            said = true;
            ugvr_log("stereo: first eye from the engine half: eye %d fov L%.3f R%.3f U%.3f D%.3f", eye,
                     rendered->fov[0], rendered->fov[1], rendered->fov[2], rendered->fov[3]);
        }
    }
    InterlockedExchange(&g_pending_eye, eye);
}

// Render thread, inside stereo_capture_eye, under that eye's keyed mutex.
void stereo_capture_commit(int eye) {
    lock();
    g_committed[eye] = g_pending_view[eye];
    g_committed_ok[eye] = true;
    unlock();
}

bool stereo_views_for_submit(XrEyeView out[2]) {
    lock();
    bool ok = g_committed_ok[0] && g_committed_ok[1];
    if (ok) { out[0] = g_committed[0]; out[1] = g_committed[1]; }
    unlock();
    return ok;
}

// Render thread, at the game's Present1, before the real present. Returns true when the real present must be skipped.
bool stereo_on_present(IDXGISwapChain* sc) {
    LONG eye = g_pending_eye;
    if (eye != 0 && eye != 1) return false;
    ID3D11Texture2D* bb = NULL;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&bb)) || !bb) return false;
    stereo_capture_eye((int)eye, bb);
    bb->Release();
    InterlockedExchange(&g_pending_eye, -1);
    InterlockedIncrement(&g_took);
    if (++g_eye_frames[eye] % kLogEveryEyePictures == 0) ugvr_log("stereo: %u eye-%ld pictures captured", g_eye_frames[eye], eye);
    return eye == 0;
}

bool stereo_took_frame() { return InterlockedExchange(&g_took, 0) != 0; }

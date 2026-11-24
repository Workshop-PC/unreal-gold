// ugvr_dxgi.cpp: our D3D11CreateDevice export (build.sh points the d3d11 proxy .def at it), the DXGI factory's
// CreateSwapChain hooks and the swapchain's Present hook. Vtable patches: every object of that class shares them.
#include "ugvr.h"
#include <dxgi1_2.h>

static HMODULE real_d3d11() {
    static HMODULE h = NULL;
    if (!h) {
        char p[MAX_PATH]; GetSystemDirectoryA(p, MAX_PATH); lstrcatA(p, "\\d3d11.dll");
        h = LoadLibraryA(p);
    }
    return h;
}

static void* patch_vtable(void* obj, int index, void* fn) {
    void** vt = *(void***)obj;
    void* old = vt[index];
    if (old == fn) return NULL;               // already ours
    DWORD prot; VirtualProtect(&vt[index], sizeof(void*), PAGE_READWRITE, &prot);
    vt[index] = fn;
    VirtualProtect(&vt[index], sizeof(void*), prot, &prot);
    return old;
}

// ---- swapchain ----
// COM vtable slots (dxgi.h order): IDXGISwapChain::Present 8, ResizeTarget 14; IDXGISwapChain1::Present1 22;
// IDXGIFactory::CreateSwapChain 10; IDXGIFactory2::CreateSwapChainForHwnd 15.
enum { kSlotPresent = 8, kSlotResizeTarget = 14, kSlotPresent1 = 22, kSlotCreateSwapChain = 10, kSlotCreateSCForHwnd = 15 };
typedef HRESULT (STDMETHODCALLTYPE *PresentFn)(IDXGISwapChain*, UINT, UINT);
static PresentFn o_Present = NULL;
// The game's own swapchain: the first one made. The OpenXR Simulator makes its preview window's swapchain in
// this same process, through the same (hooked) factory, and shares the vtable: its Present must pass straight
// through, or the VR frame runs inside the runtime's own Present and the game hangs (seen 2026-11-24, build 2).
static IDXGISwapChain* g_game_sc = NULL;
static HRESULT STDMETHODCALLTYPE hk_Present(IDXGISwapChain* sc, UINT sync, UINT flags) {
    if (sc != g_game_sc) return o_Present(sc, sync, flags);
    static bool said = false;
    if (!said) { said = true; ugvr_log("first Present (sync %u flags %u)", sync, flags); }
    if (stereo_on_present(sc)) return S_OK;
    ugvr_on_present(sc);
    return o_Present(sc, sync, flags);
}

// ICBINDx11Drv presents with IDXGISwapChain1::Present1 (slot 22), never Present: b006 drew frames while the
// slot-8 hook never fired (2026-11-24). Both are hooked; each frame passes through exactly one of them.
typedef HRESULT (STDMETHODCALLTYPE *Present1Fn)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
static Present1Fn o_Present1 = NULL;
static HRESULT STDMETHODCALLTYPE hk_Present1(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* pp) {
    if ((IDXGISwapChain*)sc != g_game_sc) return o_Present1(sc, sync, flags, pp);
    static bool said = false;
    if (!said) { said = true; ugvr_log("first Present1 (sync %u flags 0x%x)", sync, flags); }
    if (stereo_on_present((IDXGISwapChain*)sc)) return S_OK;   // eye 0 of a stereo frame: captured, not shown
    ugvr_on_present(sc);
    return o_Present1(sc, sync, flags, pp);
}

// ResizeTarget (slot 14) resizes the WINDOW to a display mode. Suspected of undoing the forced window size.
typedef HRESULT (STDMETHODCALLTYPE *ResizeTargetFn)(IDXGISwapChain*, const DXGI_MODE_DESC*);
static ResizeTargetFn o_ResizeTarget = NULL;
static HRESULT STDMETHODCALLTYPE hk_ResizeTarget(IDXGISwapChain* sc, const DXGI_MODE_DESC* m) {
    if (sc != g_game_sc || !m) return o_ResizeTarget(sc, m);
    DXGI_MODE_DESC d = *m;
    int w = cfg_int("window_w", 0), h = cfg_int("window_h", 0);
    BOOL fs = FALSE; sc->GetFullscreenState(&fs, NULL);
    if (w > 0 && h > 0 && !fs) { d.Width = w; d.Height = h; }
    ugvr_log("ResizeTarget %ux%u -> %ux%u (fullscreen %d)", m->Width, m->Height, d.Width, d.Height, fs);
    return o_ResizeTarget(sc, &d);
}

static void hook_swapchain(IDXGISwapChain* sc) {
    if (!g_game_sc) { g_game_sc = sc; ugvr_log("game swapchain %p", (void*)sc); }
    else { ugvr_log("another swapchain %p (not the game's; passed through)", (void*)sc); }
    void* old = patch_vtable(sc, kSlotPresent, (void*)hk_Present);
    if (old) { o_Present = (PresentFn)old; ugvr_log("Present hooked (vtable slot 8)"); }
    IDXGISwapChain1* sc1 = NULL;
    if (SUCCEEDED(sc->QueryInterface(__uuidof(IDXGISwapChain1), (void**)&sc1)) && sc1) {
        old = patch_vtable(sc1, kSlotPresent1, (void*)hk_Present1);
        if (old) { o_Present1 = (Present1Fn)old; ugvr_log("Present1 hooked (vtable slot 22)"); }
        sc1->Release();
    }
    old = patch_vtable(sc, kSlotResizeTarget, (void*)hk_ResizeTarget);
    if (old) o_ResizeTarget = (ResizeTargetFn)old;
    DXGI_SWAP_CHAIN_DESC d; sc->GetDesc(&d);
    ugvr_log("swapchain %ux%u format %d buffers %u windowed %d swapeffect %d", d.BufferDesc.Width, d.BufferDesc.Height,
             d.BufferDesc.Format, d.BufferCount, d.Windowed, d.SwapEffect);
}

// ---- factory ----
typedef HRESULT (STDMETHODCALLTYPE *CreateSCFn)(IDXGIFactory*, IUnknown*, DXGI_SWAP_CHAIN_DESC*, IDXGISwapChain**);
static CreateSCFn o_CreateSwapChain = NULL;
static HRESULT STDMETHODCALLTYPE hk_CreateSwapChain(IDXGIFactory* f, IUnknown* dev, DXGI_SWAP_CHAIN_DESC* d, IDXGISwapChain** out) {
    HRESULT hr = o_CreateSwapChain(f, dev, d, out);
    ugvr_log("CreateSwapChain -> 0x%08lx", hr);
    if (SUCCEEDED(hr) && out && *out) hook_swapchain(*out);
    return hr;
}

typedef HRESULT (STDMETHODCALLTYPE *CreateSCHwndFn)(IDXGIFactory2*, IUnknown*, HWND, const DXGI_SWAP_CHAIN_DESC1*,
                                                    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*, IDXGIOutput*, IDXGISwapChain1**);
static CreateSCHwndFn o_CreateSCHwnd = NULL;
static HRESULT STDMETHODCALLTYPE hk_CreateSCHwnd(IDXGIFactory2* f, IUnknown* dev, HWND w, const DXGI_SWAP_CHAIN_DESC1* d,
                                                 const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fs, IDXGIOutput* o, IDXGISwapChain1** out) {
    HRESULT hr = o_CreateSCHwnd(f, dev, w, d, fs, o, out);
    ugvr_log("CreateSwapChainForHwnd -> 0x%08lx", hr);
    if (SUCCEEDED(hr) && out && *out) hook_swapchain(*out);
    return hr;
}

static void hook_factory(IUnknown* unk) {
    IDXGIFactory* f = NULL;
    if (FAILED(unk->QueryInterface(__uuidof(IDXGIFactory), (void**)&f)) || !f) return;
    void* old = patch_vtable(f, kSlotCreateSwapChain, (void*)hk_CreateSwapChain);
    if (old) { o_CreateSwapChain = (CreateSCFn)old; ugvr_log("factory CreateSwapChain hooked"); }
    IDXGIFactory2* f2 = NULL;
    if (SUCCEEDED(unk->QueryInterface(__uuidof(IDXGIFactory2), (void**)&f2)) && f2) {
        old = patch_vtable(f2, kSlotCreateSCForHwnd, (void*)hk_CreateSCHwnd);
        if (old) { o_CreateSCHwnd = (CreateSCHwndFn)old; ugvr_log("factory CreateSwapChainForHwnd hooked"); }
        f2->Release();
    }
    f->Release();
}

typedef HRESULT (WINAPI *CreateFactoryFn)(REFIID, void**);
typedef HRESULT (WINAPI *CreateFactory2Fn)(UINT, REFIID, void**);
// ICBINDx11Drv imports only D3D11CreateDevice and reaches its factory through the device (IDXGIDevice ->
// adapter -> parent factory), so that factory is hooked here, right after the device exists.
typedef HRESULT (WINAPI *CreateDeviceFn)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT,
                                         UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
extern "C" HRESULT WINAPI ugvr_D3D11CreateDevice(IDXGIAdapter* ad, D3D_DRIVER_TYPE dt, HMODULE sw, UINT flags,
                                                 const D3D_FEATURE_LEVEL* fl, UINT nfl, UINT sdk, ID3D11Device** dev,
                                                 D3D_FEATURE_LEVEL* got, ID3D11DeviceContext** ctx) {
    CreateDeviceFn f = (CreateDeviceFn)GetProcAddress(real_d3d11(), "D3D11CreateDevice");
    if (!f) ugvr_log("the real D3D11CreateDevice was NOT found (error %lu)", GetLastError());
    HRESULT hr = f ? f(ad, dt, sw, flags, fl, nfl, sdk, dev, got, ctx) : E_FAIL;
    ugvr_log("D3D11CreateDevice(flags 0x%x) -> 0x%08lx", flags, hr);
    if (FAILED(hr) || !dev || !*dev) return hr;
    IDXGIDevice* dd = NULL; IDXGIAdapter* a = NULL; IUnknown* fac = NULL;
    if (SUCCEEDED((*dev)->QueryInterface(__uuidof(IDXGIDevice), (void**)&dd)) && dd &&
        SUCCEEDED(dd->GetAdapter(&a)) && a && SUCCEEDED(a->GetParent(__uuidof(IDXGIFactory), (void**)&fac)) && fac)
        hook_factory(fac);
    else
        ugvr_log("could not reach the device's DXGI factory: no swapchain hook");
    if (fac) fac->Release();
    if (a) a->Release();
    if (dd) dd->Release();
    return hr;
}

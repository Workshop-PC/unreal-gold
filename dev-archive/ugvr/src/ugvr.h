// ugvr: Unreal Gold (OldUnreal 227k) VR mod. Shared declarations.
// Lives inside our dxgi.dll proxy (gen/ is proxy-gen output; build.sh patches it to call ugvr_on_attach).
#pragma once
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

// ---- log + config (ugvr_main.cpp) ----
void ugvr_log(const char* fmt, ...);
const char* ugvr_dir();                       // <game folder>\ugvr (no trailing slash)
int   cfg_int(const char* key, int def);
float cfg_float(const char* key, float def);
void  cfg_str(const char* key, const char* def, char* out, int n);

// ---- dxgi side (ugvr_dxgi.cpp) ----
// Called from Present (render thread), before the real Present.
void ugvr_on_present(IDXGISwapChain* sc);


// ---- OpenXR (ugvr_xr.cpp) ----
struct XrEyeView {           // one eye, as located for the frame being drawn
    float pos[3];            // metres, OpenXR space (+x right, +y up, -z forward)
    float quat[4];           // x y z w
    float fov[4];            // angleLeft, angleRight, angleUp, angleDown (radians)
};
// Makes the session on a D3D11 device of its own (returned in out_dev), on the runtime's adapter.
bool  xr_start(ID3D11Device** out_dev, int eye_w, int eye_h, DXGI_FORMAT fmt);
bool  xr_running();
// Begins an OpenXR frame and returns the two eye views for it. False = do not render VR this frame.
bool  xr_begin_frame(XrEyeView out[2]);
// Copies one finished eye picture into that eye's swapchain image (same size and format family).
void  xr_submit_eye(int eye, ID3D11DeviceContext* ctx, ID3D11Texture2D* src);
// Ends the frame (projection layer with both eyes). Safe to call when begin returned false.
void  xr_end_frame();
void  xr_shutdown();
// The pose and FOV this frame's picture for that eye was rendered with (stereo); default: the located view.
void  xr_set_submit_view(int eye, const XrEyeView& v);
// The newest pair of eye views the XR thread located (ugvr_frame.cpp). False until the first one.
bool  ugvr_latest_views(XrEyeView out[2]);

// ---- true stereo (ugvr_stereo.cpp) ----
bool stereo_install();                            // at attach: eye patch, camera hook, per-eye RenderCameraView
void stereo_capture_commit(int eye);              // inside stereo_capture_eye, after the copy, under the mutex
bool stereo_views_for_submit(XrEyeView out[2]);   // XR thread: views of the newest committed eye pictures
bool stereo_took_frame();                         // render thread at Present: this frame's eyes were captured
void stereo_recenter();
bool stereo_on_present(IDXGISwapChain* sc);
void stereo_src_box(int eye, D3D11_BOX* box, UINT max_w, UINT max_h);   // render thread: narrow the copy to the eye rect
void stereo_rect_for_submit(int eye, int* w, int* h);   // XR thread, under the eye mutex: w,h of the committed picture (0 = whole)
void xr_set_submit_rect(int eye, int w, int h);          // imageRect extent for this frame; 0 = the whole image        // game Present/Present1: capture a pending eye; true = skip the real present
void stereo_capture_eye(int eye, ID3D11Texture2D* src);   // ugvr_frame.cpp: render thread, game context

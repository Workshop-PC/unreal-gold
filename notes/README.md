# Notes

Readable progress notes for unreal-gold, one dated entry per notable success or failure, newest first.

## 2026-11-24 - first /lm: the game is set up for VR work, and OpenXR runs inside it

- Runs as shipped, runs with a file of ours, windowed 1280x720 (measured), effects off (bob, flashes), every weapon
  unlocked by console (Tab opens it). Straight into play with `Unreal.exe NyLeve.unr`.
- Renderer switched to ICBINDx11Drv (D3D11). Our `d3d11.dll` proxy (ugvr, ported from the Hard Reset mod) hooks the
  game's device, swapchain and `Present1`, and runs an OpenXR session on its own device and thread. In the OpenXR
  Simulator it shows the game in both eyes at 60 FPS (stage 0: the same flat picture in both eyes). Build b007.
- The reader found the matching 227k SDK (with the renderer's source), MSVC on this PC, and where the camera is
  decided (`Render->CreateMasterFrame`). Stage 1 (each eye drawn on its own) is split in two: the proxy's half
  (eye capture at Present1, bridge exports) is built; the engine half (`UGVR.VRGameEngine`, MSVC) is being built.

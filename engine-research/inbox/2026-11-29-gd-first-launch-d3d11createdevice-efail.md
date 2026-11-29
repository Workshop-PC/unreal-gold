# Gold Digger 2026-11-29: the first ugvr launch died in ICBINDx11 SetupDevice, and the "127" is not the cause

[measured 2026-11-24] from the shelf items `logs/2026-11-24_04-45-31_Workshop_System64__Unreal.log`,
`…_System64__ugvr__ugvr.log` and `…_System64__ugvr_proxy_log.txt` (pid 28028), compared with the next launch,
`logs/2026-11-24_04-47-29_Workshop_*` (pid 4112).

- **04:44 (pid 28028), the first launch with the ugvr d3d11.dll proxy:** the proxy attached and resolved 51 of 51
  exports of the real `system32\d3d11.dll`, then `D3D11CreateDevice(flags 0x21)` returned `0x80004005` (E_FAIL) nine
  times in 8 ms. Unreal.log: `DX11 encountered an error (0x08d4bf08)` and
  `Windows GetLastError: The specified procedure could not be found. (127)`, in `UICBINDx11RenderDevice::SetupDevice`
  < `Init` < `UWindowsViewport::TryRenderDevice` < `UGameEngine::Init`. The game closed with appError.
- **04:46 (pid 4112), two minutes later:** the same call, with the same flags, returned `0x00000000`, and stereo
  stage 0 came up (factory hooks, Present hooked, OpenXR session ready).

**What to take from it:** when ICBINDx11 fails at SetupDevice with 0x08d4bf08, read the `D3D11CreateDevice(...) ->`
line in `ugvr.log` first. The GetLastError 127 Unreal prints is left over from an earlier lookup, not what failed:
the proxy found every export. These logs don't say what changed between the two launches, and the dossier and notes
don't mention the failed launch. If the ugvr proxy is built again from scratch and the first launch fails like this,
this is the known pattern.

No board row proposed: it has not come back since (11 later launches started the renderer).

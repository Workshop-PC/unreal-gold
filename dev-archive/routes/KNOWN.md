# unreal-gold: what we know about driving it

Read before every launch. Add what you learn the same session (`known FOLDER --add ...`).
Only game facts: no paths, machine names or people.

## Menus

- 2026-11-24: Window: windowed 1280x720 = System64/Unreal.ini [WinDrv.WindowsClient] StartupFullscreen=False, WindowedViewportX=1280, WindowedViewportY=720; measured client 1280x720, screen stays 1920x1080. Window title is exactly 'Unreal'. Edit the ini only while the game is closed (UE1 writes it back on exit).
- 2026-11-24: Intro flyby plays at launch; Esc opens the UMenu main menu (menu bar top-left: Game, Multiplayer, Options, Tools, Recording, Help). Game menu: New, Load, Save, Botmatch, Quit; Quit asks Confirm Quit Yes/No. In play, Esc then route quit-from-menu.json quits cleanly (SendInput clicks work).
- 2026-11-24: VR mode (ugvr b011+, bEyeRect): the menu draws inside the 713x720 eye rect at the top-left of the window, and the menu reads mouse X scaled by rect/window width (0.557) while Y is unscaled. Use quit-from-menu-vr.json (Yes at x 0.29). Fix belongs to the VR-menus goal (menus on their own layer).

## Controls

- 2026-11-24: Straight into play: Unreal.exe NyLeve.unr (map on the command line skips intro and menus; ~8 s).
- 2026-11-24: Console: Tilde is UNBOUND in User.ini; Tab (Type) opens the typing line and console commands work there. Typing tool: unreal-gold dev-archive/tools/ugcon.py --key tab "cmd". WASD via SendInput reaches the game.
- 2026-11-24: Unlock all: god, allammo work in single player with no setting. All weapons: summon UnrealShare.AutoMag/Stinger/ASMD/Eightball, UnrealI.FlakCannon/Razorjack/GESBioRifle/Rifle/Minigun/QuadShot, UPak.CARifle/GrenadeLauncher/RocketLauncher, walk forward over them, allammo. Verified (HUD weapon bar full).
- 2026-11-24: VR effects off: User.ini [Engine.PlayerPawn] Bob=0, bNoFlash=True; Unreal.ini ScreenFlashes=False. Held (console get Engine.PlayerPawn Bob = 0).
- 2026-11-24: Renderer for VR: Unreal.ini [Engine.Engine] GameRenderDevice=ICBINDx11Drv.ICBINDx11RenderDevice (D3D11; shipped default XOpenGLDrv). Runs fine on this PC.
- 2026-11-24: VR: our d3d11.dll proxy + System64/ugvr/ runs the OpenXR Simulator for this game only (runtime_json). The simulator preview window title starts 'OpenXR Simulator'; the game window '=Unreal' still takes Esc and the quit route.
- 2026-12-01: The OpenXR Simulator moves its own head with WASD from GLOBAL key state: keys sent to the game window also walk the simulator's head (seen: 5 s of W to '=Unreal' put the head at z -10 m). For a head-only room-scale walk, hold W with the simulator window ('OpenXR Simulator...') in front: the game gets no key, so only room-scale moves the pawn. Small steps: the MCP set_head_pose (5-10 cm).
- 2026-12-01: Unreal.log is written in 4 KB blocks: UGVR lines (attach, room-scale) appear only after Quit. Read it after closing; dev-archive/tools/roomscale_check.py sums it up (head jumped count, anchor resets, settings).

## Save spot

## Hazards

- 2026-11-24: Discord overlay injects into Unreal.exe on this PC (toast 'Use Discord from the overlay' seen 2026-11-24). It hooks the renderer; suspect it first if a renderer hook misbehaves.
- 2026-11-24: After any crash/force-close, the next launch opens 'Unreal Recovery Mode' (window title contains 'Recovery') before the game: click 'Run Unreal' (route recovery-run-normally.json, click 0.5,0.528).
- 2026-12-01: The simulator's capture_screenshot still times out with this game; Menu-o-matiC 'look "OpenXR Simulator" out.png' captures the preview (both eyes side by side; each eye's picture is its top-left 713/1280). Two captures of a still scene differ by 3.7-6.5 mean |diff| (flicker): compare against that floor.

## What failed

- 2026-11-24: Build b005: proxy loaded dxgi.dll instead of d3d11.dll -> renderer appError at start (fatal dialog, force-closed). Fixed b006.

## Tool ideas

- 2026-11-24: 2026-11-24: Menu-o-matiC has no 'type a line of text' step; ugcon.py (unreal-gold dev-archive/tools) does it with Unicode SendInput. Worth a 'type' subcommand in mom.
- 2026-12-01: A 'hold a key for N seconds' step in Menu-o-matiC (press only taps); done by hand this run with a 30-line SendInput script, the same need as ugcon.py's typing.

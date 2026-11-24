# Decided

Answered, with the reason. Raised again only if it gets clearly worse.

### I-0001 · DUPLICATE · dev-archive/ugvr/src/ugvr_dxgi.cpp
- **What:** About 13 lines match hard-reset/dev-archive/hrvr/src/hrvr_dxgi.cpp, starting at line 7.
- **Where:** `from line 7`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** keep: deliberate port of the proven hard-reset proxy hooks (patch_vtable, real-DLL loader); the two mods ship separately into different games, so a shared library would couple their builds. Revisit if a third mod needs them (cross-engine library).
<!-- inspector {"id": "I-0001", "kind": "DUPLICATE", "path": "dev-archive/ugvr/src/ugvr_dxgi.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_dxgi.cpp", "value": 13, "seen": "2026-11-24", "what": "About 13 lines match hard-reset/dev-archive/hrvr/src/hrvr_dxgi.cpp, starting at line 7.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 7"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 19} -->

### I-0003 · DUPLICATE · dev-archive/ugvr/src/ugvr.h
- **What:** About 11 lines match hard-reset/dev-archive/hrvr/src/hrvr.h, starting at line 21.
- **Where:** `from line 21`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: [PD] shared OpenXR D3D11 base (proxy hooks, XR thread, frame hand-over) for hrvr and ugvr in the cross-engine library
<!-- inspector {"id": "I-0003", "kind": "DUPLICATE", "path": "dev-archive/ugvr/src/ugvr.h", "detail": "hard-reset/dev-archive/hrvr/src/hrvr.h", "value": 11, "seen": "2026-11-24", "what": "About 11 lines match hard-reset/dev-archive/hrvr/src/hrvr.h, starting at line 21.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 21"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 11} -->

### I-0005 · DUPLICATE · dev-archive/ugvr/src/ugvr_frame.cpp
- **What:** About 34 lines match hard-reset/dev-archive/hrvr/src/hrvr_frame.cpp, starting at line 12.
- **Where:** `from line 12`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: [PD] shared OpenXR D3D11 base (proxy hooks, XR thread, frame hand-over) for hrvr and ugvr in the cross-engine library
<!-- inspector {"id": "I-0005", "kind": "DUPLICATE", "path": "dev-archive/ugvr/src/ugvr_frame.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_frame.cpp", "value": 34, "seen": "2026-11-24", "what": "About 34 lines match hard-reset/dev-archive/hrvr/src/hrvr_frame.cpp, starting at line 12.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 12"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 56} -->

### I-0006 · DUPLICATE · dev-archive/ugvr/src/ugvr_main.cpp
- **What:** About 23 lines match hard-reset/dev-archive/hrvr/src/hrvr_main.cpp, starting at line 16.
- **Where:** `from line 16`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: [PD] shared OpenXR D3D11 base (proxy hooks, XR thread, frame hand-over) for hrvr and ugvr in the cross-engine library
<!-- inspector {"id": "I-0006", "kind": "DUPLICATE", "path": "dev-archive/ugvr/src/ugvr_main.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_main.cpp", "value": 23, "seen": "2026-11-24", "what": "About 23 lines match hard-reset/dev-archive/hrvr/src/hrvr_main.cpp, starting at line 16.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 16"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 23} -->

### I-0007 · DUPLICATE · dev-archive/ugvr/src/ugvr_xr.cpp
- **What:** About 117 lines match hard-reset/dev-archive/hrvr/src/hrvr_xr.cpp, starting at line 3.
- **Where:** `from line 3`
- **Suggested fix:** If it is a shared helper, keep one copy and use it from both places.
- **Seen:** 2026-11-24
- **Verdict:** fix later: [PD] shared OpenXR D3D11 base (proxy hooks, XR thread, frame hand-over) for hrvr and ugvr in the cross-engine library
<!-- inspector {"id": "I-0007", "kind": "DUPLICATE", "path": "dev-archive/ugvr/src/ugvr_xr.cpp", "detail": "hard-reset/dev-archive/hrvr/src/hrvr_xr.cpp", "value": 117, "seen": "2026-11-24", "what": "About 117 lines match hard-reset/dev-archive/hrvr/src/hrvr_xr.cpp, starting at line 3.", "fix": "If it is a shared helper, keep one copy and use it from both places.", "examples": ["from line 3"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 144} -->

### I-0008 · LOOSE-NUMS · dev-archive/ugvr-native/UGVR.cpp
- **What:** 19 lines use a number written straight into the code instead of a named setting.
- **Where:** `54: if ((Tries++ % 120) != 0)          // retry about every 2 s at 60 fps` · `82: static FLOAT UUPerMetre = 50.f;   // game units per metre of head movement (calibrate live` · `155: for (INT i = 0; i < 96; i++)`
- **Suggested fix:** Give each new number a name in the project's settings table, with a comment, and use the name.
- **Seen:** 2026-11-24
- **Verdict:** fix later: [PD] UGVR.cpp named constants, done while merging the reader v3 (yaw-only + eye rect) into the project copy
<!-- inspector {"id": "I-0008", "kind": "LOOSE-NUMS", "path": "dev-archive/ugvr-native/UGVR.cpp", "detail": "", "value": 19, "seen": "2026-11-24", "what": "19 lines use a number written straight into the code instead of a named setting.", "fix": "Give each new number a name in the project's settings table, with a comment, and use the name.", "examples": ["54: if ((Tries++ % 120) != 0)          // retry about every 2 s at 60 fps", "82: static FLOAT UUPerMetre = 50.f;   // game units per metre of head movement (calibrate live", "155: for (INT i = 0; i < 96; i++)"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 19} -->

### I-0009 · LOOSE-NUMS · dev-archive/ugvr-native/selftest.cpp
- **What:** 18 lines use a number written straight into the code instead of a named setting.
- **Where:** `67: Apply(Rot{ 2000, 12000, 0 }, q, p0, 50, o, d);` · `68: expect("identity head keeps game pitch", o.P, 2000, 0.5);` · `72: quat_axis(q, 0, 1, 0, -30);              // OpenXR: head turned 30 deg to the right (about`
- **Suggested fix:** Give each new number a name in the project's settings table, with a comment, and use the name.
- **Seen:** 2026-11-24
- **Verdict:** keep: test inputs and expected values in a self-test are the test data itself; naming each would hide what is checked
<!-- inspector {"id": "I-0009", "kind": "LOOSE-NUMS", "path": "dev-archive/ugvr-native/selftest.cpp", "detail": "", "value": 18, "seen": "2026-11-24", "what": "18 lines use a number written straight into the code instead of a named setting.", "fix": "Give each new number a name in the project's settings table, with a comment, and use the name.", "examples": ["67: Apply(Rot{ 2000, 12000, 0 }, q, p0, 50, o, d);", "68: expect(\"identity head keeps game pitch\", o.P, 2000, 0.5);", "72: quat_axis(q, 0, 1, 0, -30);              // OpenXR: head turned 30 deg to the right (about"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39", "verdict_value": 18} -->

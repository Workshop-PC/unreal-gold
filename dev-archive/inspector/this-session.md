# Noted this session

Noted during the session in progress, not answered yet.

### I-0008 · LOOSE-NUMS · dev-archive/ugvr-native/UGVR.cpp
- **What:** 19 lines use a number written straight into the code instead of a named setting.
- **Where:** `54: if ((Tries++ % 120) != 0)          // retry about every 2 s at 60 fps` · `82: static FLOAT UUPerMetre = 50.f;   // game units per metre of head movement (calibrate live` · `155: for (INT i = 0; i < 96; i++)`
- **Suggested fix:** Give each new number a name in the project's settings table, with a comment, and use the name.
- **Seen:** 2026-11-24
- **Verdict:** fix later: [PD] UGVR.cpp named constants, done while merging the reader v3 (yaw-only + eye rect) into the project copy
<!-- inspector {"id": "I-0008", "kind": "LOOSE-NUMS", "path": "dev-archive/ugvr-native/UGVR.cpp", "detail": "", "value": 19, "seen": "2026-11-24", "what": "19 lines use a number written straight into the code instead of a named setting.", "fix": "Give each new number a name in the project's settings table, with a comment, and use the name.", "examples": ["54: if ((Tries++ % 120) != 0)          // retry about every 2 s at 60 fps", "82: static FLOAT UUPerMetre = 50.f;   // game units per metre of head movement (calibrate live", "155: for (INT i = 0; i < 96; i++)"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39"} -->

### I-0009 · LOOSE-NUMS · dev-archive/ugvr-native/selftest.cpp
- **What:** 18 lines use a number written straight into the code instead of a named setting.
- **Where:** `67: Apply(Rot{ 2000, 12000, 0 }, q, p0, 50, o, d);` · `68: expect("identity head keeps game pitch", o.P, 2000, 0.5);` · `72: quat_axis(q, 0, 1, 0, -30);              // OpenXR: head turned 30 deg to the right (about`
- **Suggested fix:** Give each new number a name in the project's settings table, with a comment, and use the name.
- **Seen:** 2026-11-24
- **Verdict:** keep: test inputs and expected values in a self-test are the test data itself; naming each would hide what is checked
<!-- inspector {"id": "I-0009", "kind": "LOOSE-NUMS", "path": "dev-archive/ugvr-native/selftest.cpp", "detail": "", "value": 18, "seen": "2026-11-24", "what": "18 lines use a number written straight into the code instead of a named setting.", "fix": "Give each new number a name in the project's settings table, with a comment, and use the name.", "examples": ["67: Apply(Rot{ 2000, 12000, 0 }, q, p0, 50, o, d);", "68: expect(\"identity head keeps game pitch\", o.P, 2000, 0.5);", "72: quat_axis(q, 0, 1, 0, -30);              // OpenXR: head turned 30 deg to the right (about"], "note": "", "session": "b2050b01-5da4-45f1-8905-805f6e3b2c39"} -->

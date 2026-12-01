#!/usr/bin/env python3
"""roomscale_check.py - read Unreal.log and ugvr.log after a UGVR v4 (room-scale) run and print what they say.

Read-only: opens the two logs for reading and nothing else. Run it after the game has closed.

    python roomscale_check.py                         # logs from the default game folder
    python roomscale_check.py --game "D:/Some/Unreal Gold"
    python roomscale_check.py --unreal-log X/Unreal.log --ugvr-log X/ugvr/ugvr.log

What the logs CAN show (UGVR.cpp v4): the settings at attach, each room-scale anchor reset (new pawn or level),
each "head jumped" line (head moved more than RoomMaxStep in one frame: anchor shifted, pawn not moved), the
stereo on/mono switches, and from ugvr.log the recentres and a head position every 900 XR frames (left eye,
tracking space, metres). What they CANNOT show: pawn location or the residual per frame (v4 logs neither), so
"the view stopped at the wall" is not in any log; read it from screenshots or the console (see the inbox note).

Unreal.log lines carry no time of their own: they are listed by line number. ugvr.log lines carry [hh:mm:ss.mmm].
Exit code: 0 = read fine and no "head jumped" line, 1 = at least one "head jumped" line, 2 = a log is missing.
"""
import argparse
import os
import re
import sys

DEFAULT_GAME = "C:/Workshop games/Unreal Gold"

RE_ATTACH   = re.compile(r"UGVR: attached v4 \((?P<kv>[^)]*)\)")
RE_RESET    = re.compile(r"UGVR: room-scale anchor reset \(pawn (?P<pawn>\S+), head (?P<x>-?[\d.]+) (?P<z>-?[\d.]+)\)")
RE_JUMP     = re.compile(r"UGVR: room-scale: head jumped > (?P<m>[\d.]+) m")
RE_FRESH    = re.compile(r"UGVR: (views fresh, stereo on|no fresh views, mono)")
RE_WARN     = re.compile(r"UGVR: (warning|attach refused|attach failed|CreateMasterFrame hook NOT)")
RE_CRASH    = re.compile(r"^(Critical:|.*General protection fault|.*Unhandled exception|History:)")
RE_OPEN     = re.compile(r"Log file open, (?P<when>.+)$")
RE_LEADTIME = re.compile(r"^\[?(?P<t>\d{1,2}:\d{2}:\d{2}(?:[.,]\d+)?)\]?\s")   # in case a build ever stamps lines

RE_UTIME    = re.compile(r"^\[(?P<t>\d{2}:\d{2}:\d{2}\.\d{3})\] (?P<msg>.*)$")
RE_XRHEAD   = re.compile(r"XR frame (?P<n>\d+), game frame (?P<g>\d+) .*head L\((?P<x>-?[\d.]+) (?P<y>-?[\d.]+) (?P<z>-?[\d.]+)\)")


def read_lines(path):
    with open(path, "rb") as f:
        raw = f.read()
    if raw.startswith(b"\xff\xfe") or raw.startswith(b"\xfe\xff"):
        text = raw.decode("utf-16", errors="replace")
    elif len(raw) > 1 and raw[1:2] == b"\x00":
        text = raw.decode("utf-16-le", errors="replace")
    else:
        text = raw.decode("utf-8-sig", errors="replace")
    return text.splitlines()


def check_unreal(path):
    lines = read_lines(path)
    out = {"jumps": [], "resets": [], "fresh": [], "warn": [], "crash": [], "attach": None, "room": [], "open": None}
    for i, line in enumerate(lines, 1):
        m = RE_OPEN.search(line)
        if m and out["open"] is None:
            out["open"] = m.group("when").strip()
        t = RE_LEADTIME.match(line)
        stamp = t.group("t") if t else ""
        where = f"line {i:5d}" + (f" {stamp}" if stamp else "")
        if "UGVR:" in line and ("room" in line.lower() or "jumped" in line):
            out["room"].append((where, line.strip()))
        m = RE_ATTACH.search(line)
        if m:
            kv = dict(p.split("=", 1) for p in m.group("kv").split() if "=" in p)
            out["attach"] = (where, kv)
        m = RE_RESET.search(line)
        if m:
            out["resets"].append((where, m.group("pawn"), float(m.group("x")), float(m.group("z"))))
        if RE_JUMP.search(line):
            out["jumps"].append((where, line.strip()))
        m = RE_FRESH.search(line)
        if m:
            out["fresh"].append((where, m.group(1)))
        if RE_WARN.search(line):
            out["warn"].append((where, line.strip()))
        if RE_CRASH.search(line):
            out["crash"].append((where, line.strip()))
    out["n"] = len(lines)
    return out


def check_ugvr(path):
    lines = read_lines(path)
    out = {"recentre": [], "heads": [], "attach": None, "first": None, "last": None, "vr": []}
    for line in lines:
        m = RE_UTIME.match(line)
        if not m:
            continue
        t, msg = m.group("t"), m.group("msg")
        out["first"] = out["first"] or t
        out["last"] = t
        if msg.startswith("stereo: recentre"):
            out["recentre"].append((t, msg))
        elif msg.startswith("engine half:"):
            out["attach"] = (t, msg)
        elif msg.startswith("VR start") or msg.startswith("VR off"):
            out["vr"].append((t, msg))
        h = RE_XRHEAD.search(msg)
        if h:
            out["heads"].append((t, int(h.group("n")), float(h.group("x")), float(h.group("y")), float(h.group("z"))))
    out["n"] = len(lines)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--game", default=DEFAULT_GAME, help="game folder (logs under System64)")
    ap.add_argument("--unreal-log", help="Unreal.log path (default <game>/System64/Unreal.log)")
    ap.add_argument("--ugvr-log", help="ugvr.log path (default <game>/System64/ugvr/ugvr.log)")
    a = ap.parse_args()
    ulog = a.unreal_log or os.path.join(a.game, "System64", "Unreal.log")
    glog = a.ugvr_log or os.path.join(a.game, "System64", "ugvr", "ugvr.log")
    missing = 0

    print("== Unreal.log")
    if not os.path.isfile(ulog):
        print("  MISSING:", ulog); missing = 1; u = None
    else:
        u = check_unreal(ulog)
        print(f"  {u['n']} lines; log opened {u['open'] or '?'} (Unreal.log lines have no time: line numbers below)")
        if u["attach"]:
            kv = u["attach"][1]
            keys = ["bRoomScale", "RoomMaxResidual", "RoomMaxStep", "bRoomStepUp", "UUPerMetre", "bYawOnly", "bEyeRect"]
            print(f"  attach v4 at {u['attach'][0]}: " + " ".join(f"{k}={kv.get(k, '?')}" for k in keys))
            if kv.get("bRoomScale") != "1":
                print("  NOTE: bRoomScale is not 1 in this run: room-scale was off")
        else:
            print("  no 'UGVR: attached v4' line (UGVR.dll not attached, or not the v4 build)")
        print(f"  head jumped lines : {len(u['jumps'])}")
        print(f"  anchor resets     : {len(u['resets'])}" +
              ("" if not u["resets"] else "  (pawns: " + ", ".join(sorted({r[1] for r in u['resets']})) + ")"))
        print(f"  stereo/mono switches: {len(u['fresh'])}  (room-scale runs only while views are fresh)")
        for w, s in u["fresh"]:
            print(f"    {w}  {s}")
        print("  room-scale lines:")
        for w, s in (u["room"] or [("", "(none)")])[:60]:
            print(f"    {w}  {s}")
        if len(u["room"]) > 60:
            print(f"    ... {len(u['room']) - 60} more")
        for w, s in u["warn"]:
            print(f"  WARN {w}  {s}")
        if u["crash"]:
            print(f"  CRASH MARKERS: {len(u['crash'])}")
            for w, s in u["crash"][:5]:
                print(f"    {w}  {s}")

    print("== ugvr.log")
    if not os.path.isfile(glog):
        print("  MISSING:", glog); missing = 1; g = None
    else:
        g = check_ugvr(glog)
        print(f"  {g['n']} lines, {g['first'] or '?'} .. {g['last'] or '?'}")
        if g["attach"]:
            print(f"  [{g['attach'][0]}] {g['attach'][1]}   <- same moment as the 'UGVR: attached v4' line in Unreal.log")
        for t, s in g["vr"]:
            print(f"  [{t}] {s}")
        print(f"  recentre lines: {len(g['recentre'])}")
        for t, s in g["recentre"]:
            print(f"    [{t}] {s}")
        print(f"  head samples (every 900 XR frames, left eye, tracking space, m): {len(g['heads'])}")
        for t, n, x, y, z in g["heads"][:40]:
            print(f"    [{t}] XR frame {n:6d}  x {x:+.3f}  y {y:+.3f}  z {z:+.3f}")
        if len(g["heads"]) > 40:
            print(f"    ... {len(g['heads']) - 40} more")

    jumps = len(u["jumps"]) if u else 0
    print("== verdict (logs only)")
    if u and not u["attach"] and g and g["attach"] and "attach ok" in g["attach"][1]:
        print("  Unreal.log has no UGVR lines although ugvr.log says 'attach ok': the game is probably still running")
        print("  (Unreal.log is written in blocks; its UGVR lines appear when the game closes). Run again after it closes.")
    if u and u["attach"]:
        ok = u["attach"][1].get("bRoomScale") == "1" and u["resets"] and jumps == 0
        print(f"  room-scale on, anchor set, no head-jumped line: {'YES' if ok else 'NO'}")
    print("  'the view stopped at the wall' is NOT in these logs (v4 logs no pawn location or residual):")
    print("  read it from screenshots / console 'getall' as the test steps say.")
    if missing:
        return 2
    return 1 if jumps else 0


if __name__ == "__main__":
    sys.exit(main())

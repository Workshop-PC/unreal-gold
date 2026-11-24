"""ugcon.py - type a console command into Unreal Gold (OldUnreal 227) while it runs.

    python ugcon.py "god"                 open the console, type the line, Enter
    python ugcon.py "allammo" "god"       several lines in a row
    python ugcon.py --key tilde "god"     a different console key (default: tilde, scancode 0x29)

Uses Menu-o-matiC's window helpers (focus, key taps) from this session's Lanes copy, and sends the text as
Unicode key events, which the game's console receives as WM_CHAR. Unreal closes the console after Enter.
Why: Menu-o-matiC can press single keys but had no 'type a line' step (2026-11-24, first Unreal Gold run).
"""
import argparse
import ctypes
import glob
import os
import sys
import time

TEXT_GAP_S = 0.01      # between typed characters
OPEN_WAIT_S = 0.3      # after the console key, before typing
AFTER_ENTER_S = 0.3    # after Enter, before the next line
KEYEVENTF_UNICODE, KEYEVENTF_KEYUP = 0x0004, 0x0002


def _mom_dir():
    home = os.path.expanduser("~")
    hits = sorted(glob.glob(os.path.join(home, ".claude", "plugins", "cache", "lanes-plugin", "lanes", "*",
                                         "tools", "menu-o-matic")))
    if not hits:
        sys.exit("Menu-o-matiC not found in the Lanes plugin cache")
    return os.environ.get("MOM_DIR", hits[-1])


sys.path.insert(0, _mom_dir())
import mom_window as mw  # noqa: E402


def type_text(text):
    for ch in text:
        for up in (False, True):
            inp = mw.INPUT()
            inp.type = mw.INPUT_KEYBOARD
            inp.u.ki = mw.KEYBDINPUT(0, ord(ch), KEYEVENTF_UNICODE | (KEYEVENTF_KEYUP if up else 0), 0, None)
            ctypes.windll.user32.SendInput(1, ctypes.byref(inp), ctypes.sizeof(inp))
        time.sleep(TEXT_GAP_S)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("lines", nargs="+")
    ap.add_argument("--key", default="tilde")
    ap.add_argument("--window", default="=Unreal")
    a = ap.parse_args()
    hwnd = mw.find_window(a.window, "Unreal.exe")
    if not hwnd:
        sys.exit("Unreal window not found")
    mw.focus(hwnd)
    for line in a.lines:
        mw.tap(a.key, hwnd)
        time.sleep(OPEN_WAIT_S)
        type_text(line)
        mw.tap("enter", hwnd)
        time.sleep(AFTER_ENTER_S)
        print(f"sent: {line}")


if __name__ == "__main__":
    main()

"""check_window.py <game folder> [picture.png]: presses the converter window's buttons by itself: a wrong folder, stopping, a whole conversion, closing half way (Mac; about a minute, the window is seen meanwhile)"""
import os, subprocess, sys, tempfile, time
from pathlib import Path
H = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(H / "converter")); T = Path(tempfile.mkdtemp(prefix="check-window-")); tempfile.tempdir = str(T / "tmp"); (T / "tmp").mkdir()
import tkinter as tk, converter
from tkinter import messagebox, ttk
said = []; messagebox.showinfo = lambda t, m: said.append(("info", m)); messagebox.showerror = lambda t, m: said.append(("error", m)); converter.guess_game = lambda: str(T); converter.default_out = lambda: str(T / "out"); Real = tk.Tk; bad = 0
def ok(what, good, note=""):
    global bad; bad += not good; print("ok    " if good else "FAILED", what, "" if good else note, flush=True)
def play(root):
    w = root.winfo_children(); fields = [x for x in w if x.winfo_class() == "TEntry"]; button = next(x for x in w if x.winfo_class() == "TButton" and x.cget("text") == "Convert"); bar = next(x for x in w if x.winfo_class() == "TProgressbar"); left = lambda: list((T / "tmp").iterdir())
    def until(f, s=90): t = time.time(); return lambda: f() or (time.time() - t > s and "late")
    button.invoke(); yield until(lambda: said); ok("wrong folder: a message", said and said[0][0] == "error" and "not found" in said[0][1] and button.cget("text") == "Convert", said); said.clear()
    fields[0].delete(0, "end"); fields[0].insert(0, sys.argv[1]); button.invoke(); yield until(lambda: bar["value"] > 60); ok("runs, the button says Stop", button.cget("text") == "Stop"); button.invoke(); yield until(lambda: button.cget("text") == "Convert", 10); ok("stopped at once, nothing left", not left() and not said and not (T / "out").exists(), (left(), said))
    button.invoke(); yield until(lambda: bar["value"] > 500)
    if len(sys.argv) > 2: root.lift(); root.update(); subprocess.run(["screencapture", "-x", "-R", f"{root.winfo_rootx()},{root.winfo_rooty() - 28},{root.winfo_width()},{root.winfo_height() + 28}", sys.argv[2]])
    seen = bar["value"]; yield until(lambda: said); ok("converted", said and said[0][0] == "info" and (T / "out/PSP/GAME/IRONLUNG/EBOOT.PBP").exists() and bar["value"] == 1000 and not left(), (said, seen, left())); said.clear()
    button.invoke(); yield until(lambda: bar["value"] > 60); root.after(1, lambda: root.tk.eval(root.protocol("WM_DELETE_WINDOW"))); yield until(lambda: False, 20)
def Tk():
    root = Real(); g = [None, None]
    def tick():
        try:
            if g[0] is None: g[0] = play(root); g[1] = next(g[0])
            elif g[1](): g[1] = next(g[0])
        except StopIteration: ok("closed while converting", False, "the window stayed"); root.destroy(); return
        root.after(60, tick)
    root.after(400, tick); return root
tk.Tk = Tk; t = time.time(); converter.window(); time.sleep(.3); ok("closed while converting, nothing left", not list((T / "tmp").iterdir()) and not subprocess.run(["pgrep", "-f", str(T)], capture_output=True).stdout)
subprocess.run(["rm", "-rf", str(T)]); print(f"{bad} problems"); sys.exit(bad > 0)

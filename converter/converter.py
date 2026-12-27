"""Iron Lung PSP Converter: makes the PSP version from your own copy of Iron Lung (Windows).

    converter.py                          open the window
    converter.py --game DIR --out DIR     without a window
"""
import argparse, os, queue, string, sys, threading, traceback
from pathlib import Path
APP = "Iron Lung PSP Converter"; VERSION = "1.0"

def guess_game():
    import pipeline
    h = Path.home(); n = "Iron Lung"
    c = [p for d in "CDEFG" for p in (Path(f"{d}:/Program Files (x86)/Steam/steamapps/common/{n}"), Path(f"{d}:/Program Files/Steam/steamapps/common/{n}"), Path(f"{d}:/SteamLibrary/steamapps/common/{n}"), Path(f"{d}:/Games/{n}"))] if sys.platform == "win32" else [h / ".local/share/Steam/steamapps/common" / n, h / "Library/Application Support/Steam/steamapps/common" / n]
    for p in c + [h / "Downloads" / n, h / "Documents" / n, h / "Desktop" / n]:
        try: pipeline.find_game(p); return str(p)
        except Exception: pass
    return ""
def cards():
    """drives that look like a PSP's memory card: with a folder PSP"""
    if sys.platform == "win32": r = [Path(f"{x}:/") for x in string.ascii_uppercase if x not in "ABC"]
    else: r = [p for b in ([Path("/Volumes")] if sys.platform == "darwin" else [Path("/media") / os.environ.get("USER", ""), Path("/run/media") / os.environ.get("USER", "")]) if b.is_dir() for p in b.iterdir()]
    def psp(p):
        try: return (p / "PSP").is_dir()
        except OSError: return False
    return [str(p) for p in r if psp(p)]
def on_card(dest): return any(os.path.normcase(str(dest)).startswith(os.path.normcase(os.path.join(c, ""))) for c in cards())
def default_out(): c = cards(); return c[0] if c else str(Path.home() / "Desktop" / "Iron Lung for PSP")
def last_words(dest): return "Iron Lung is on your memory card. Eject the card before you unplug it; on the PSP the game is under Game > Memory Stick." if on_card(dest) else f"Done. Copy the folder PSP from\n{Path(dest).parents[2]}\nto your memory card. If the card already has a folder PSP, let the two merge."

def command_line(a):
    import pipeline
    shown = [""]; tty = sys.stdout.isatty()
    def progress(f, m):
        if tty: print(f"\r[{f * 100:3.0f}%] {m:<50}", end="", flush=True)
        elif m != shown[0]: print(m); shown[0] = m
    try: dest = pipeline.run(a.game, a.out, log=lambda m: print(("\r" + " " * 60 + "\r" if tty else "") + m), progress=progress, keep_work=a.keep_work)
    except pipeline.ConvertError as e: print(f"\n{e}"); return 1
    except KeyboardInterrupt: print("\nStopped."); return 130
    print("\n" + last_words(dest)); return 0

def window():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk
    import pipeline
    root = tk.Tk(); root.title(APP); root.minsize(580, 440); pad = dict(padx=12, pady=4); events = queue.Queue(); state = dict(running=False, stop=False)
    ttk.Label(root, text=APP, font=("TkDefaultFont", 15, "bold")).grid(row=0, column=0, columnspan=3, sticky="w", padx=12, pady=(12, 0))
    ttk.Label(root, text="Makes the PSP version of Iron Lung from your own copy of the game for Windows. Nothing is downloaded, and your game's folder is only read, never changed.", wraplength=540).grid(row=1, column=0, columnspan=3, sticky="w", **pad)
    game, out = tk.StringVar(value=guess_game()), tk.StringVar(value=default_out())
    def pick(v, title):
        d = filedialog.askdirectory(title=title, initialdir=v.get() if os.path.isdir(v.get()) else str(Path.home()))
        if d: v.set(d)
    for row, (name, v, title) in enumerate((("Game folder", game, "The folder that has \"Iron Lung.exe\" in it"), ("Save to", out, "Your memory card, or any folder")), 2):
        ttk.Label(root, text=name).grid(row=row, column=0, sticky="w", **pad); ttk.Entry(root, textvariable=v, width=48).grid(row=row, column=1, sticky="we", pady=4); ttk.Button(root, text="Choose…", command=lambda v=v, t=title: pick(v, t)).grid(row=row, column=2, **pad)
    ttk.Label(root, text="Choose your PSP's memory card to put the game straight on it (saved games on it are kept), or any folder to copy from later.", foreground="#777", wraplength=540).grid(row=4, column=0, columnspan=3, sticky="w", padx=12)
    bar = ttk.Progressbar(root, maximum=1000); bar.grid(row=5, column=0, columnspan=3, sticky="we", padx=12, pady=(12, 2)); status = ttk.Label(root, text="Ready. This takes about a minute."); status.grid(row=6, column=0, columnspan=3, sticky="w", padx=12)
    box = tk.Text(root, height=9, width=72, state="disabled", font=("TkFixedFont", 10)); box.grid(row=7, column=0, columnspan=3, sticky="nsew", padx=12, pady=6); button = ttk.Button(root, text="Convert"); button.grid(row=8, column=2, sticky="e", padx=12, pady=(0, 12)); root.columnconfigure(1, weight=1); root.rowconfigure(7, weight=1)
    def log(m): box.configure(state="normal"); box.insert("end", m + "\n"); box.see("end"); box.configure(state="disabled")
    def work(g, o):
        try: events.put(("done", pipeline.run(g, o, log=lambda m: events.put(("log", m)), progress=lambda f, m: events.put(("bar", (f, m))), cancel=lambda: state["stop"])))
        except pipeline.Cancelled: events.put(("stopped", None))
        except pipeline.ConvertError as e: events.put(("error", str(e)))
        except Exception: events.put(("crash", traceback.format_exc()))
    def press():
        if state["running"]: state["stop"] = True; button.configure(state="disabled"); return
        state.update(running=True, stop=False); button.configure(text="Stop"); bar["value"] = 0; box.configure(state="normal"); box.delete("1.0", "end"); box.configure(state="disabled"); threading.Thread(target=work, args=(game.get(), out.get()), daemon=True).start()
    def pump():
        while not events.empty():
            k, v = events.get()
            if k == "log": log(v)
            elif k == "bar": bar["value"] = int(v[0] * 1000); status.configure(text=v[1][:1].upper() + v[1][1:])
            else:
                state["running"] = False; button.configure(text="Convert", state="normal")
                if k == "done": status.configure(text="Done."); messagebox.showinfo(APP, last_words(v))
                elif k == "stopped": bar["value"] = 0; status.configure(text="Stopped. Nothing was changed.")
                else: status.configure(text="It did not work."); log(v); messagebox.showerror(APP, v if k == "error" else "Something went wrong. The details are in the window's log.")
        if state.get("closing") and not state["running"]: root.destroy(); return
        root.after(80, pump)
    def close():
        if state["running"]: state.update(stop=True, closing=True)      # the steps are stopped and the temporary files removed first
        else: root.destroy()
    button.configure(command=press); root.protocol("WM_DELETE_WINDOW", close); root.after(80, pump); root.mainloop()

def main():
    if sys.argv[1:2] == ["--step"]: import pipeline; return pipeline.step(*sys.argv[2:6])
    if sys.argv[1:2] == ["--check"]:      # a self-test without the game; the answer goes to a file, for the Windows app has no console
        try: import pipeline; r = pipeline.check()
        except Exception: r = traceback.format_exc()
        with open(sys.argv[2], "w", encoding="utf-8") as f: f.write(r + "\n")
        return 0 if r.startswith("all parts") else 1
    for n in ("stdout", "stderr"):      # the Windows app has no console: printing must not fail
        if getattr(sys, n) is None: setattr(sys, n, open(os.devnull, "w"))
        elif hasattr(getattr(sys, n), "reconfigure"): getattr(sys, n).reconfigure(errors="replace")
    p = argparse.ArgumentParser(description="Makes the PSP version of Iron Lung from your own copy of the game (Windows). Without arguments it opens a window."); p.add_argument("--game", help="the folder that has \"Iron Lung.exe\" in it"); p.add_argument("--out", help="the memory card, or any folder"); p.add_argument("--keep-work", metavar="DIR", help="work in this folder and keep what is made on the way"); p.add_argument("--version", action="version", version=VERSION); a = p.parse_args()
    if a.game is None and a.out is None: window(); return 0
    if a.game is None or a.out is None: p.error("--game and --out go together")
    return command_line(a)
if __name__ == "__main__":
    import multiprocessing; multiprocessing.freeze_support(); sys.exit(main())

"""check_places.py [converter program]: where the converter puts the game, and what it says when that place is not there. Needs no game, runs on Windows too"""
import os, subprocess, sys, tempfile
from pathlib import Path
H = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(H / "converter")); import pipeline as P
bad = 0; T = Path(tempfile.mkdtemp(prefix="check-places-")).resolve(); real = os.path.ismount
def ok(what, good, note=""):
    global bad; bad += not good; print("ok    " if good else "FAILED", what, "" if good else note, flush=True)
def goes(what, out, want, *drives): os.path.ismount = lambda p: Path(p) in drives or real(p); got = P.place(out); os.path.ismount = real; ok(what, got == want, got)
END = Path("PSP/GAME/IRONLUNG"); c = T / "PSP"; (c / "PSP/GAME").mkdir(parents=True); d = T / "card"; (d / "PSP/GAME").mkdir(parents=True); e = T / "new" / "PSP"; e.mkdir(parents=True)
goes("a card", d, d / END, d); goes("its PSP folder", d / "PSP", d / END, d); goes("its GAME folder", d / "PSP/GAME", d / END, d); goes("the game's folder itself", d / END, d / END, d); goes("any folder", T / "new", T / "new" / END)
goes("a card that is called PSP", c, c / END, c); goes("the PSP folder on it", c / "PSP", c / END, c); goes("a copy of a card in a folder called PSP", c, c / END); goes("an empty folder called PSP", e, T / "new" / END); goes("an empty card called PSP", e, e / END, e); goes("small letters", d / "psp/game", d / "psp/game/IRONLUNG", d)
class Gone:      # a drive that is not there: nothing above it, and it does not exist
    parent = property(lambda s: s)
    def exists(self): return False
    def __str__(self): return "E:\\"
def refused(f):
    try: f(); return "accepted"
    except P.ConvertError as x: return str(x)
r = refused(lambda: P.there(Gone())); ok("a drive that is not there", "plugged in" in r, r); made = {"a": b"1" * 9, "data/b": b"2" * 5}; P.install(made, T / "x" / END, lambda m: None); ok("files arrive", all((T / "x" / END / n).read_bytes() == b for n, b in made.items()) and not list(T.rglob("*.new")))
if sys.platform == "win32":
    free = next(x for x in "ZYXWVUTSRQ" if not Path(x + ":/").exists()); r = refused(lambda: P.there(P.place(free + ":\\"))); ok(f"drive {free}: of this computer", "plugged in" in r, r)
if len(sys.argv) > 1:      # the finished program: something that looks like the game at first sight goes as far as the first step, which runs as a process of its own and says what is missing
    f = T / "fake ä 鉄/Iron Lung_Data"; (f / "Managed").mkdir(parents=True); [(f / n).write_bytes(b"not a game " * 99) for n in ("level2", "globalgamemanagers", "Managed/Assembly-CSharp.dll")]; t = T / "tmp"; t.mkdir(); r = subprocess.run([sys.argv[1], "--game", str(f.parent), "--out", str(T / "out")], env=dict(os.environ, TMP=str(t), TEMP=str(t), TMPDIR=str(t)), capture_output=True, timeout=240); text = (r.stdout + r.stderr).decode("utf-8", "replace"); ok("the program refuses a false game and leaves nothing behind", r.returncode == 1 and not list(t.iterdir()) and not (T / "out").exists() and "own folder" not in text and (not text or "files are missing" in text), (r.returncode, text[-1500:], list(t.iterdir()))); print("  it said:", text.strip().split("\n")[-1][:200])
import shutil; shutil.rmtree(T, ignore_errors=True); print(f"{bad} problems"); sys.exit(bad > 0)

"""From an installed copy of Iron Lung to PSP/GAME/IRONLUNG on a memory card. The game's folder is only read; everything in between lives in a temporary folder that is removed at the end.
The steps are the project's own tools (../tools), each in a process of its own: they can run side by side, and stopping is immediate."""
import os, shutil, signal, struct, subprocess, sys, tempfile, time, zlib
from pathlib import Path
FROZEN = getattr(sys, "frozen", False); HERE = Path(getattr(sys, "_MEIPASS", "")) if FROZEN else Path(__file__).resolve().parent; ROOT = HERE if FROZEN else HERE.parent; TOOLS = ROOT / "tools"; PAYLOAD = HERE / "payload"
sys.path.insert(0, str(TOOLS)); FILES = ("room.bin", "photo.bin", "sound.bin", "screens.bin", "dive.bin"); SONGS = 7; WORK = 330 << 20      # the most the temporary folder has held, with some room
class ConvertError(Exception): """something the user can do something about"""
class Cancelled(Exception): pass

def find_game(path):
    """-> the folder with the game's data"""
    import extract
    if not str(path).strip(): raise ConvertError("Choose the folder Iron Lung is installed in.")
    try: return Path(extract.data(path))
    except extract.NotTheGame as e: raise ConvertError(str(e))
def find_ffmpeg():
    n = "ffmpeg.exe" if sys.platform == "win32" else "ffmpeg"; c = [ROOT / "bin" / n, *sorted((HERE / "bin").glob(f"*/{n}"))]
    for f in [str(x) for x in c if x.is_file()] + [shutil.which("ffmpeg")]:
        if not f: continue
        try: r = subprocess.run([f, "-hide_banner", "-encoders"], capture_output=True, text=True, errors="replace", **quiet())
        except OSError: continue
        if "libmp3lame" in r.stdout: return f
    raise ConvertError("ffmpeg with mp3 support (libmp3lame) was not found. Install it, or use the finished app, which brings its own.")
def quiet(): return {"creationflags": 0x08000000} if sys.platform == "win32" else {}

# ---- one step in its own process
STEPS = {"extract": "reading the game", "export_data": "putting the scenes together", "pack_psp": "submarine, ocean floor and light", "pack_dive": "rules, letters and screens", "pack_sound": "sounds and music", "squeeze": "packing for the memory card"}
def step(name, game, work, log):
    """what the process does (called through converter.py --step)"""
    import importlib, traceback
    f = open(log, "a", encoding="utf-8", errors="replace", buffering=1); sys.stdout = sys.stderr = f; sys.argv = [name, work]
    try:
        m = importlib.import_module(name)
        if name == "extract": m.extract(game, work)
        elif hasattr(m, "main"): m.main()
        return 0
    except Exception as e:
        if type(e).__name__ == "NotTheGame": print("STOP " + str(e)); return 3
        traceback.print_exc(); return 1
class Step:
    def __init__(self, name, game, work, env):
        self.name = name; self.log = work / f"{name}.log"; self.log.touch(); app = [sys.executable] if FROZEN else [sys.executable, "-B", str(HERE / "converter.py")]; own = {} if sys.platform == "win32" else {"start_new_session": True}
        self.p = subprocess.Popen([*app, "--step", name, str(game), str(work), str(self.log)], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, **own, **quiet())
    def text(self): return self.log.read_text(encoding="utf-8", errors="replace")
    def stop(self):
        """the process and all it started"""
        if self.p.poll() is None:
            if sys.platform == "win32": subprocess.run(["taskkill", "/F", "/T", "/PID", str(self.p.pid)], capture_output=True, **quiet())
            else:
                try: os.killpg(self.p.pid, signal.SIGKILL)
                except ProcessLookupError: pass
        self.p.wait()

def check():
    """do all parts of the converter work here? Needs no game"""
    import importlib, native, numpy as np
    for m in ("extract", "ilstrings", "unity", "ilw", "mp3_squeeze", "PIL.Image", "PIL.ImageFilter", "UnityPy.helpers.TypeTreeGenerator", "texture2ddecoder", "concurrent.futures.process"): importlib.import_module(m)
    x = (np.sin(np.arange(4000) / 9) * 9000).astype("<i2"); a = native.adpcm(x); assert len(a[2]) == 2000 and a[3] > 20, "sound encoder"; from UnityPy.helpers.TypeTreeGenerator import TypeTreeGenerator; TypeTreeGenerator("2021.1.15f1"); import extract; extract.reader(); assert len(extract.setups()) == 2, "sound tables"
    lack = [str(p) for p in (*(TOOLS / f"{s}.py" for s in STEPS), ROOT / "runtime" / "sound.h", PAYLOAD / "DATA.PSP", PAYLOAD / "PARAM.SFO") if not p.is_file()]; assert not lack, lack
    import mp3_squeeze, tkinter; from concurrent.futures import ProcessPoolExecutor; tkinter.Tcl()
    with ProcessPoolExecutor(2) as p: assert list(p.map(mp3_squeeze.crc16, [b"a", b"b"])) == [mp3_squeeze.crc16(b"a"), mp3_squeeze.crc16(b"b")], "helper processes"
    ff = find_ffmpeg(); f = lambda b, *a: subprocess.run([ff, "-v", "error", *a, "-"], input=b, capture_output=True, check=True, **quiet()).stdout; r = np.random.default_rng(1); t = np.arange(44100 * 6) / 44100
    s = (np.stack([np.sin(t * 2000) * 9000 * (t % 1.5 < .7), r.normal(0, 4000, len(t)) * (t % 2 < .5)], 1)).astype("<i2").tobytes()      # loud and silent parts in turn, as hard for the packing of the frames as music
    with tempfile.TemporaryDirectory() as d:      # to a file, as in tools/pack_sound.py: only then does the encoder complete its first frame
        n = os.path.join(d, "x.mp3"); subprocess.run([ff, "-v", "error", "-y", "-f", "s16le", "-ar", "44100", "-ac", "2", "-i", "-", "-c:a", "libmp3lame", "-b:a", "192k", "-id3v2_version", "0", "-map_metadata", "-1", n], input=s, check=True, capture_output=True, **quiet()); b = Path(n).read_bytes(); c = mp3_squeeze.squeeze(b); a, z = (f(x, "-f", "mp3", "-i", "-", "-f", "s16le") for x in (b, c)); assert len(c) < len(b) and a == z and len(a) == len(s), f"mp3: {len(b)} {len(c)} bytes, {len(a)} {len(z)} {len(s)} of sound"
    return f"all parts work ({ff})"

# ---- the finished folder
def pbp(icon, back):
    """EBOOT.PBP: 8 places, then settings, icon, -, -, background, -, program, -"""
    parts = [(PAYLOAD / "PARAM.SFO").read_bytes(), icon, b"", b"", back, b"", (PAYLOAD / "DATA.PSP").read_bytes(), b""]; at = [40]
    for p in parts[:-1]: at.append(at[-1] + len(p))
    return b"\0PBP" + struct.pack("<I8I", 0x10000, *at) + b"".join(parts)
def place(out):
    """the folder the game goes to; out may be the card, or its PSP or PSP/GAME folder"""
    out = Path(os.path.abspath(os.path.expanduser(str(out)))); n = []; p = out
    while len(n) < 3 and not os.path.ismount(p) and p != p.parent: n.insert(0, p.name.upper()); p = p.parent      # only folders count: the card itself may be called PSP
    if n[-1:] == ["PSP"] and (out / "PSP").is_dir(): n = []      # a copy of a card, in a folder called PSP
    if n[-3:] == ["PSP", "GAME", "IRONLUNG"]: return out
    if n[-2:] == ["PSP", "GAME"]: return out / "IRONLUNG"
    if n[-1:] == ["PSP"]: return out / "GAME" / "IRONLUNG"
    return out / "PSP" / "GAME" / "IRONLUNG"
def size(p): return p.stat().st_size if p.is_file() else 0
def there(p):
    """the nearest folder above p that exists"""
    q = p
    while not q.exists():
        if q == q.parent: raise ConvertError(f"{q} is not there. Is the memory card plugged in?")      # on Windows a drive has nothing above it
        q = q.parent
    return q
def install(made, dest, log):
    """every file first beside the old one, checked, then in its place; the program last. Saves, settings and the log on the card stay as they are"""
    up = there(dest); more = need = 0
    for n, b in made.items(): need = max(need, more + len(b)); more += len(b) - size(dest / n)      # the most that is needed at any time: the new file lies beside the old one for a moment
    need += 1 << 20; free = shutil.disk_usage(up).free
    if free < need: raise ConvertError(f"There is not enough space in {up}: {need / 1e6:.0f} MB are needed, {free / 1e6:.0f} MB are free.")
    try:
        for n, b in made.items():
            f = dest / n; t = f.with_name(f.name + ".new"); f.parent.mkdir(parents=True, exist_ok=True)
            with open(t, "wb") as h: h.write(b); h.flush(); os.fsync(h.fileno())
            if zlib.crc32(t.read_bytes()) != zlib.crc32(b): raise ConvertError(f"{n} did not arrive intact. Check the memory card.")
            os.replace(t, f)
            if sys.platform == "darwin": [(q.parent / ("._" + q.name)).unlink(missing_ok=True) for q in (f, t, dest / "data", dest / "data" / "music", dest)]      # helper files macOS puts beside copies; no use on the PSP
    except OSError as e: raise ConvertError(f"Writing to {dest} failed: {e.strerror or e}. The card may be full, locked or unplugged.")
    finally:
        for n in made:
            try: (dest / (n + ".new")).unlink(missing_ok=True)
            except OSError: pass
    log(f"{len(made)} files, {sum(map(len, made.values())) / 1e6:.1f} MB, written and compared")

def run(game_dir, out_dir, log=print, progress=None, cancel=None, keep_work=None):
    """-> the folder of the finished game. keep_work: a folder to work in that is kept"""
    say = progress or (lambda f, m: None); stop = cancel or (lambda: False); t0 = time.time(); say(0, "looking at the game"); game = find_game(game_dir)
    if not str(out_dir).strip(): raise ConvertError("Choose where to save the PSP version.")
    dest = place(out_dir); up = there(dest).resolve()
    if any(os.path.samefile(p, game.parent) for p in (up, *up.parents)): raise ConvertError("Choose another place to save to: the game's own folder is not to be changed.")
    ff = find_ffmpeg(); log(f"Game: {game.parent}"); log(f"PSP version goes to: {dest}"); tmp = Path(keep_work) if keep_work else Path(tempfile.gettempdir()); tmp.mkdir(parents=True, exist_ok=True); free = shutil.disk_usage(tmp).free
    if free < WORK: raise ConvertError(f"About {WORK >> 20} MB of free space are needed for temporary files; {free >> 20} MB are free on this computer.")
    work = Path(os.path.abspath(tmp)) if keep_work else Path(tempfile.mkdtemp(prefix="ironlung-psp-")); env = dict(os.environ, FFMPEG=ff, QUICK="1", PYTHONDONTWRITEBYTECODE="1"); on = []
    try:
        for f in work.glob("*.log"): f.unlink()
        done = 0.; plan = [(["extract"], .3), (["export_data"], .03), (["pack_psp", "pack_dive", "pack_sound"], .4), (["squeeze"], .22)]
        for names, share in plan:
            on[:] = [Step(n, game, work, env) for n in names]; left = list(on); say(done, STEPS[names[0]]); begun = time.time()
            while left:
                if stop(): raise Cancelled()
                for s in list(left):
                    if s.p.poll() is None: continue
                    left.remove(s); r = s.p.returncode
                    if r == 3: raise ConvertError(s.text().rsplit("STOP ", 1)[-1].strip())
                    if r: log(s.text()[-3000:]); raise ConvertError(f"\"{STEPS[s.name]}\" failed. This copy of the game may be another version than the port knows, or damaged; the details are in the log.")
                    log(f"  done: {STEPS[s.name]}")
                say(done + share * min(.95, (len(names) - len(left)) / len(names) * .5 + (time.time() - begun) / 30), STEPS[(left or on)[0].name]); time.sleep(.05)
            done += share
        say(done, "saving"); card = work / "data" / "card"; made = {f"data/{n}": (card / n).read_bytes() for n in FILES}; songs = sorted((card / "music").glob("*.mp3"))
        if len(songs) != SONGS: raise ConvertError("Not all of the music could be converted.")
        made |= {f"data/music/{f.name}": f.read_bytes() for f in songs}; made |= {f"data/{f.name}": f.read_bytes() for f in sorted(PAYLOAD.glob("*.rec"))}; psp = work / "data" / "psp"; made["EBOOT.PBP"] = pbp((psp / "icon.png").read_bytes(), (psp / "back.png").read_bytes())
        if stop(): raise Cancelled()
        install(made, dest, log); say(1, "done"); log(f"Finished in {time.time() - t0:.0f} seconds"); return dest
    finally:
        for s in on: s.stop()
        if not keep_work: shutil.rmtree(work, ignore_errors=True)

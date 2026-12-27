"""check_converter.py <game folder> [converter program]: the converter with good, damaged and wrong folders, odd names, a small and a locked card, and stopped half way (Mac; about two minutes).
Without a program it tests the source. The packaged app is started without the paths of this computer, as on someone else's."""
import hashlib, os, plistlib, shutil, signal, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
H = Path(__file__).resolve().parent.parent; GAME = Path(sys.argv[1]).expanduser().resolve(); APP = [sys.argv[2]] if len(sys.argv) > 2 else [sys.executable, "-B", str(H / "converter/converter.py")]; T = Path(tempfile.mkdtemp(prefix="check-converter-")); bad = 0
def tree(d): return {str(p.relative_to(d)): (p.stat().st_size, p.stat().st_mtime_ns, hashlib.md5(p.read_bytes()).hexdigest()) for p in sorted(Path(d).rglob("*")) if p.is_file()}
def sums(d): return {k: v[2] for k, v in tree(d).items()}
def start(game, out, name):
    t = T / ("tmp " + name); t.mkdir(exist_ok=True); return subprocess.Popen([*APP, "--game", str(game), "--out", str(out)], env=dict(HOME=str(T), PATH="/usr/bin:/bin", TMPDIR=str(t), LC_ALL="en_US.ISO8859-1"), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True), t
def convert(game, out, name): p, t = start(game, out, name); o = p.communicate()[0].decode("utf-8", "replace"); return p.returncode, o, list(t.iterdir())
def ok(what, good, note=""):
    global bad; bad += not good; print("ok    " if good else "FAILED", what, "" if good else str(note)[-1500:], flush=True)
def broken(name, f): d = T / name; subprocess.run(["cp", "-Rc", str(GAME), str(d)], check=True); f(d / "Iron Lung_Data"); return d
def cut(p, n): os.truncate(p, n)
def refused(what, game, out, *words): r, o, left = convert(game, out, what); return what, r == 1 and "Traceback" not in o and all(w in o for w in words) and not left and not any(Path(out).rglob("EBOOT.PBP") if Path(out).exists() else []), (r, o, left)
def card(name, mb): f = T / f"{name}.dmg"; subprocess.run(["hdiutil", "create", "-quiet", "-size", f"{mb}m", "-fs", "MS-DOS FAT32", "-volname", name, str(f)], check=True); return f
def mount(f, *more): return Path(next(e["mount-point"] for e in plistlib.loads(subprocess.run(["hdiutil", "attach", "-nobrowse", "-plist", *more, str(f)], check=True, capture_output=True).stdout)["system-entities"] if "mount-point" in e))
disks = []
try:
    before = tree(GAME); (T / "empty").mkdir(); fake = T / "other"; (fake / "Other_Data/Managed").mkdir(parents=True)
    text = broken("text", lambda d: [(d / n).write_bytes(b"not a game " * 99) for n in ("level2", "globalgamemanagers")]); gone = broken("gone", lambda d: (d / "sharedassets2.assets").unlink()); short = broken("short", lambda d: [cut(p, p.stat().st_size // 2) for p in (*d.glob("*.resS"), *d.glob("*.resource"))]); half = broken("half", lambda d: cut(d / "sharedassets2.assets", 100000)); dll = broken("dll", lambda d: (d / "Managed/Assembly-CSharp.dll").unlink())
    own = broken("own", lambda d: None); jobs = [("an empty folder", T / "empty", T / "o1", "not found"), ("a folder that does not exist", T / "nowhere", T / "o2", "not found"), ("another game", fake, T / "o3", "not found"), ("files that are something else", text, T / "o4"), ("a file is missing", gone, T / "o5", "sharedassets2.assets"), ("sounds and meshes cut off", short, T / "o6", "damaged"), ("objects cut off", half, T / "o7"), ("no program files", dll, T / "o8", "Managed"), ("saving into the game's folder", own, own / "PSP version", "own folder"), ("the same, written in capitals", own, T / "OWN/PSP version", "own folder")]
    with ThreadPoolExecutor(4) as p:
        for r in p.map(lambda j: refused(*j), jobs): ok(*r)
    small = mount(card("SMALLCARD", 40)); disks.append(small); lockedF = card("LOCKED", 64); locked = mount(lockedF, "-readonly"); disks.append(locked); big = mount(card("PSPCARD", 64)); disks.append(big)      # real drives with the file system of a memory card
    (small / "filler").write_bytes(b"x" * (18 << 20)); G = big / "PSP/GAME/IRONLUNG"; G.mkdir(parents=True); keep = {"save.bin": b"my save", "settings.bin": b"mine", "log.txt": b"was here", "resume.bin": b"dive"}; [(G / k).write_bytes(v) for k, v in keep.items()]; (big / "PSP/GAME/OTHER").mkdir(); (big / "PSP/GAME/OTHER/EBOOT.PBP").write_bytes(b"other"); odd = T / "Spiele ä é 鉄の肺 'x'"; subprocess.run(["cp", "-Rc", str(GAME), str(odd)], check=True)
    with ThreadPoolExecutor(2) as p:
        a = p.submit(convert, GAME, big, "card"); b = p.submit(convert, odd / "Iron Lung_Data", T / "für die PSP 鉄" , "ä 鉄"); a, b = a.result(), b.result()
    ok("to a memory card", a[0] == 0 and not a[2], a); ok("saves and settings on the card are kept", all((G / k).read_bytes() == v for k, v in keep.items())); ok("other games on the card too", (big / "PSP/GAME/OTHER/EBOOT.PBP").read_bytes() == b"other"); junk = [str(x) for x in G.rglob("*") if x.name[:2] == "._" and x.name[2:] not in keep or x.name.endswith(".new")]; ok("no helper files left on it", not junk, junk)
    ok("folder names with accents, signs and spaces", b[0] == 0 and not b[2], b); ours = lambda: {k: v for k, v in sums(G).items() if k not in keep and k[:2] != "._"}; mine = ours(); there = sums(T / "für die PSP 鉄/PSP/GAME/IRONLUNG"); ok(f"both the same, {len(mine)} files", mine == there and len(mine) == 15, set(mine.items()) ^ set(there.items())); shutil.copytree(T / "für die PSP 鉄", T / "result") if len(there) == 15 else None
    with ThreadPoolExecutor(3) as p:
        a, b, c = p.submit(convert, GAME, big / "PSP", "again"), p.submit(refused, "a card that is too full", GAME, small, "not enough space"), p.submit(refused, "a locked card", GAME, locked); a = a.result(); ok("again onto the same card, chosen by its PSP folder", a[0] == 0 and ours() == mine and not (big / "PSP/PSP").exists(), a); ok(*b.result()); ok(*c.result())
    (T / "x").mkdir(); (T / "x/PSP").mkdir(); same = mount(card("PSP", 64), "-mountpoint", str(T / "x/PSP")); disks.append(same); (same / "PSP/GAME").mkdir(parents=True); a = convert(GAME, same, "same"); ok("a card that is called PSP", a[0] == 0 and (same / "PSP/GAME/IRONLUNG/EBOOT.PBP").exists() and not (same / "GAME").exists(), a)
    for wait in (2, 13):
        p, t = start(GAME, T / f"stop{wait}", f"stop{wait}"); time.sleep(wait); p.send_signal(signal.SIGINT); o = p.communicate(timeout=20)[0].decode(errors="replace"); time.sleep(.5); run = subprocess.run(["pgrep", "-fl", str(t)], capture_output=True, text=True).stdout; ok(f"stopped after {wait} seconds: nothing left behind", p.returncode == 130 and not list(t.iterdir()) and not run and not (T / f"stop{wait}").exists(), (p.returncode, o, list(t.iterdir()), run))
    ok("the game's folder is as before, to the byte and the date", tree(GAME) == before)
    if (T / "result").exists() and os.environ.get("RESULT"): shutil.copytree(T / "result", os.environ["RESULT"], dirs_exist_ok=True)
finally:
    for d in disks: subprocess.run(["hdiutil", "detach", "-quiet", "-force", str(d)])
    shutil.rmtree(T, ignore_errors=True)
print(f"{bad} problems"); sys.exit(bad > 0)

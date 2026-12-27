#!/usr/bin/env python3
"""pack_sound.py [port-work folder]: the game's sounds -> data/psp/sound.bin (short ones, 4 bits per sample, mono) and data/psp/music/*.mp3 (long ones in stereo). Needs ffmpeg (FFMPEG=path: that one).
Which sources there are is read from runtime/sound.h, all their settings from the scene files."""
import json, os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import native, unity as U
FF = [os.environ.get("FFMPEG") or "ffmpeg", "-v", "error", "-nostdin"]; QUIET = dict(creationflags=0x08000000) if sys.platform == "win32" else {}      # no black window for every sound on Windows
W = os.path.abspath(os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else "~/port-work/ironlung")); OUT = W + "/data/psp"; H = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); A = W + "/game"; os.makedirs(OUT + "/music", exist_ok=True)
SRC = re.findall(r'X\((\w+), (\w), "([^"]+)"\)', open(H + "/runtime/sound.h", encoding="utf-8").read()); scene = {s: json.load(open(f"{W}/data/{n}.json", encoding="utf-8"))["objects"] for s, n in (("M", "MainScene"), ("U", "Menu"))}
SONGS = ["IntroTrack", "Track1", "AmbientTrack", "Track2", "EndTrack", "MenuTrack", "MenuAmbience", "UnderwaterAmbience"]      # the last is a loop in stereo that never stops: kept in memory as two clips
def comp(o, t): return next((c for c in o["comps"] if c["type"] == t), None)
def curve(c, k): return c[k]["m_Curve"][0]["value"]
P = U.Project(A); names = {}; mixer = U.load(A + "/AudioMixerController/Mixer.mixer")[0].data["m_MixerConstant"]; level = mixer["snapshots"][0]["values"]; guid = lambda g: tuple(g.values())
group = {k: U.load(p)[0].data for k, p in P.byGuid.items() if "/AudioMixerGroupController/" in p}; names = {g["m_Name"]: level[c["volumeIndex"]] for i, c in zip(mixer["groupGUIDs"], mixer["groups"]) for g in group.values() if guid(g["m_GroupID"]) == guid(i)}
assert names["Master"] == 0; ORDER = ["Environment", "Music", "FinalMusic"]
def groups(path):
    """object name -> mixer group, from the scene file itself (the .json has only the mixer's name)"""
    d = U.load(path); go = {x.id: x.data["m_Name"] for x in d if x.type == "GameObject"}; return {go[x.data["m_GameObject"]["fileID"]]: group[x.data["OutputAudioMixerGroup"]["guid"]]["m_Name"] for x in d if x.type == "AudioSource" and x.data["OutputAudioMixerGroup"].get("guid")}
grp = {"M": groups(A + "/scenes/MainScene.json"), "U": groups(A + "/scenes/Menu.json")}
def pcm(name, ch=2, rate=44100): return np.frombuffer(subprocess.run([*FF, "-i", f"{A}/AudioClip/{name}.ogg", "-ac" if ch else "-vn", str(ch), "-ar", str(rate), "-f", "s16le", "-"], check=True, capture_output=True, **QUIET).stdout, "<i2").reshape(-1, ch).astype(float)
def channels(name):
    with open(f"{A}/AudioClip/{name}.ogg", "rb") as f: return f.read(40)[39]      # as the file's own head says
def rate(x):
    """the lowest rate that loses nothing to be heard: what lies above it must be 55 dB softer than the sound, and 90 dB below full"""
    n = 4096; s = np.zeros(n // 2 + 1); w = np.hanning(n); k = 0
    for i in range(0, max(1, len(x) - n), n // 2): f = np.fft.rfft(np.pad(x[i:i + n], (0, max(0, n - len(x[i:i + n])))) * w); s += abs(f) ** 2; k += 1
    f = np.arange(n // 2 + 1) * 44100 / n; tot = s.sum(); p = (x ** 2).mean() / 32768 ** 2
    for r in (11025, 22050):
        up = s[f > r * .42].sum() / max(tot, 1e-9)
        if 10 * np.log10(max(up, 1e-12)) < -45: return r
    return 44100
def one(key):
    name, side = key; c = channels(name); x = pcm(name); st = 0.
    if side is None:
        m = x.mean(1); a, b = np.sqrt((x ** 2).sum(1).mean() / 2), np.sqrt((m ** 2).mean()); g = a / max(b, 1e-9) if c == 2 else 1.; m = m * min(g, 32700 / max(abs(m).max(), 1)); st = 20 * np.log10(g)      # one side from two sounds softer: made up for
    else: m = x[:, side]
    r = rate(m)
    if r != 44100: m = np.frombuffer(subprocess.run([*FF, "-f", "f32le", "-ar", "44100", "-ac", "1", "-i", "-", "-ar", str(r), "-f", "f32le", "-"], input=(m / 32768).astype("<f4").tobytes(), check=True, capture_output=True, **QUIET).stdout, "<f4").astype(float) * 32768
    m = np.clip(np.round(m), -32768, 32767).astype("<i2"); first, index, b, below = native.adpcm(m); return key, len(m), r, first, index, b, below, st, c
def song(name):
    x = subprocess.run([*FF, "-y", "-i", f"{A}/AudioClip/{name}.ogg", "-ar", "44100", "-ac", "2", "-c:a", "libmp3lame", "-b:a", "192k", "-id3v2_version", "0", "-map_metadata", "-1", f"{OUT}/music/{name}.mp3"], check=True, **QUIET); return name, os.path.getsize(f"{OUT}/music/{name}.mp3")
src = []; need = []
def clip(name, side=None):
    if (name, side) not in need: need.append((name, side))
    return need.index((name, side))
pre = next(x.data for x in U.load(A + "/GameObject/FakeAudioMirror.prefab") if x.type == "AudioSource"); assert pre["rolloffMode"] == 1 and group[pre["OutputAudioMixerGroup"]["guid"]]["m_Name"] == "Environment"; music = next(x.data for x in U.load(A + "/GameObject/Music.prefab") if x.type == "AudioSource")
wait = {}
for key, sc, name in SRC:
    J = scene["U" if sc in "UP" else "M"]
    if sc == "P": src.append((-1, SONGS.index("MenuTrack"), 1, 2, 0, 1, 1., 1., 0, 0, 0, 1, 500, 0, 0, 0, 1, 1, 1, 1)); assert os.path.basename(P.path(music["m_audioClip"])) == "MenuTrack.ogg"; continue
    if sc == "R": o = next(o for o in J if o["name"] == name and comp(o, "RemoteSoundScript")); c = comp(o, "RemoteSoundScript"); src.append((clip(c["MyClip"]["asset"][:-4]), -1, c["Loop"], 0, 1, 0, c["MyVolume"], 1., *o["pos"], c["MinRange"], c["MaxRange"], 0, 0, 0, 1, 1, 1, 1)); continue
    o = [o for o in J if o["name"] == name and comp(o, "AudioSource")]; assert len(o) == 1, name; o = o[0]; c = comp(o, "AudioSource"); f = c["m_audioClip"]["asset"][:-4]; flat = curve(c, "panLevelCustomCurve") == 0; isc = comp(o, "InteriorSoundscapeScript"); ss = comp(o, "SubSoundScript"); w = isc["MyTime"] if isc else {"x": 0, "y": 0}; e = [ss[a][b] for a in ("PitchRange", "VolumeRange") for b in "xy"] if ss else [1, 1, 1, 1]
    if f == "UnderwaterAmbience": k = clip(f, 0); assert clip(f, 1) == k + 1
    else: k = -1 if f in SONGS else clip(f)
    g = ORDER.index(grp[sc][name].replace("Master", "FinalMusic"));
    src.append((k, SONGS.index(f) if k < 0 else -1, c["Loop"], g, c["rolloffMode"], flat, c["m_Volume"], c["m_Pitch"], *o["pos"], c["MinDistance"], c["MaxDistance"], min(1, curve(c, "spreadCustomCurve") * 2), w["x"], w["y"], *e))
with ThreadPoolExecutor(8) as p: S = p.map(song, SONGS[:-1]); R = list(p.map(one, need)); S = list(S)
data = b""; clips = b""
for key, n, r, first, index, b, snr, st, c in R: clips += struct.pack("<2Ii2h", len(data), n, r * 65536 // 44100, first, index); data += b + b"\0" * (-len(b) % 4); print(f"  {key[0]:26s}{'' if key[1] is None else ' LR'[key[1] + 1]:2s}{n / r:6.1f} s at {r:5d}, noise {snr:5.1f} dB below" + (f", from stereo {st:+.1f} dB" if c == 2 and key[1] is None else ""))
head = 64; a = head; b = a + len(clips); s = b"".join(struct.pack("<2h4B14f", *x) for x in src); c = (b + len(s) + 63) // 64 * 64; full = c + len(data); full = (full + 63) // 64 * 64; mid = next(o for o in scene["M"] if o["name"] == "SubCenter")
F = (b"ILA1" + struct.pack("<I3i3I3f3f", full, len(R), len(src), len(SONGS) - 1, a, b, c, *(10 ** (names[g] / 20) for g in ORDER), *mid["pos"])).ljust(head, b"\0") + clips + s; F = (F.ljust(c, b"\0") + data).ljust(full, b"\0"); open(OUT + "/sound.bin", "wb").write(F)
print(f"sound.bin {len(F) / 1024:.0f} KB: {len(R)} clips for {len(src)} sources; music {sum(x[1] for x in S) / 1e6:.1f} MB in {len(S)} files: " + ", ".join(SONGS[:-1]))

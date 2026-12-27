"""Python's side of native.cpp. The finished builder has the library beside its files; from source it is compiled at the first use (clang++ or g++, and zlib)."""
import ctypes, os, shutil, subprocess, sys
import numpy as np
H = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); END = {"darwin": ".dylib", "win32": ".dll"}.get(sys.platform, ".so"); PARTS = ("tools/native", "runtime/shade", "runtime/raster", "runtime/world", "runtime/unpack")
def compile(to, *more):
    cc = next((c for c in (("g++",) if sys.platform == "win32" else ("clang++", "g++")) if shutil.which(c)), None)
    if not cc: raise RuntimeError("a C++ compiler is needed to run this from source (on a Mac: xcode-select --install)")
    # static: Python on Windows does not find the compiler's own .dll files
    t = f"{to}.{os.getpid()}"; subprocess.run([cc, "-std=c++17", "-O3", "-ffast-math", "-fno-finite-math-only", "-shared", *(["-static"] if sys.platform == "win32" else ["-fPIC", "-pthread"]), *more, "-o", t, *(f"{H}/{f}.cpp" for f in PARTS), "-lz"], check=True); os.replace(t, to)
def library():
    ready = f"{H}/bin/native{END}"
    if os.path.exists(ready): return ctypes.CDLL(ready)
    lib = f"{H}/build/native{END}"; os.makedirs(H + "/build", exist_ok=True); src = [f"{H}/{d}/{f}" for d in ("tools", "runtime") for f in os.listdir(f"{H}/{d}") if f.endswith((".cpp", ".h"))]
    if not os.path.exists(lib) or os.path.getmtime(lib) < max(map(os.path.getmtime, src)): compile(lib)
    return ctypes.CDLL(lib)
L = library(); at = lambda a: a.ctypes.data_as(ctypes.c_void_p)
def near(path): os.chdir(os.path.dirname(os.path.abspath(path))); return os.path.basename(path).encode()      # the library gets the bare file name: a folder with letters from another alphabet would not reach it on Windows
def shadeOpen(scene, places): return L.shadeOpen(near(scene), places)
def shadeAt(p, n): p, n = (np.ascontiguousarray(x, "<f8") for x in (p, n)); s = np.ones(len(p), "<f4"); c = np.zeros(len(p), "<i4"); L.shadeAt(at(p), at(n), len(p), at(s), at(c)); return s.astype(float), c > 2
def adpcm(x):
    """16 bit samples -> first sample, first step, 4 bits each, how many dB the noise lies below the sound"""
    x = np.ascontiguousarray(x, "<i2"); out = np.zeros((len(x) + 1) // 2, "u1"); i = ctypes.c_int(); d = ctypes.c_double(); L.adpcm(at(x), len(x), at(out), ctypes.byref(i), ctypes.byref(d)); return int(x[0]), i.value, out.tobytes(), d.value
def titlePicture(scene, w, h): a = np.zeros((h, w, 3), "u1"); assert L.titlePicture(near(scene), w, h, at(a)), "cannot draw the title"; return a
def comesBack(packed, whole): return bool(L.comesBack(packed, len(packed), whole, len(whole)))

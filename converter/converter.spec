# PyInstaller: the converter as an app that needs nothing installed. build_mac.sh, or ../.github/workflows/converter.yml for Windows and both kinds of Mac.
# The tools go in as they are, in the same folders as in the project (tools, runtime, bin), so the app runs exactly what the source runs.
import glob, importlib.metadata as md, os, platform, sys
from PyInstaller.utils.hooks import collect_all, collect_submodules
H = SPECPATH; R = os.path.dirname(H); win, mac = sys.platform == "win32", sys.platform == "darwin"; plat = "windows-x64" if win else ("macos-" if mac else "linux-") + ("arm64" if platform.machine() in ("arm64", "aarch64") else "x64")
sys.path.insert(0, R + "/tools"); import native, extract; extract.reader()      # with its stand-in for a library that is left out
lib = f"{H}/build/native{native.END}"; os.makedirs(H + "/build", exist_ok=True); native.compile(lib, *(["-static"] if win else ["-mmacosx-version-min=11.0"] if mac else []))      # static: no compiler files needed on the other computer
ff = f"{H}/bin/{plat}/ffmpeg" + (".exe" if win else "")
if not os.path.exists(ff): raise SystemExit(f"{ff} is missing (a static build with libmp3lame)")
tools = "extract ilstrings unity ilw export_data native pack_psp pack_dive pack_sound squeeze mp3_squeeze".split(); datas = [(f"{R}/tools/{t}.py", "tools") for t in tools] + [(R + "/tools/vorbis_setup.bin", "tools"), (R + "/runtime/sound.h", "runtime"), (H + "/LICENSES.txt", "."), *((f, "payload") for f in glob.glob(H + "/payload/*"))]
for p in "unitypy typetreegeneratorapi texture2ddecoder etcpak astc-encoder-py tpk-ar archspec attrs fsspec lz4 brotli numpy pillow typing_extensions".split():      # the licence texts of what is packed in
    try: d = md.distribution(p)
    except md.PackageNotFoundError: continue
    datas += [(str(d.locate_file(f)), "/".join(["licenses", p, *[q for q in f.parts[1:-1] if q != "licenses"]])) for f in d.files or [] if "licen" in f.name.lower() and ".dist-info" in f.parts[0]]
binaries = [(ff, "bin"), (lib, "bin")]; hidden = ["numpy", "PIL.Image", "PIL.ImageFilter", "PIL.PngImagePlugin", "lz4.block", "brotli", "concurrent.futures.process", "concurrent.futures.thread", "multiprocessing", "ctypes", "zlib", "runpy"] + ["UnityPy.export." + m for m in ("AudioClipConverter", "MeshExporter", "MeshRendererExporter", "ShaderConverter", "SpriteHelper", "Texture2DConverter")] + collect_submodules("UnityPy")
for p in ("UnityPy", "TypeTreeGeneratorAPI", "archspec", "tpk_ar"): d, b, h = collect_all(p); datas += d; binaries += b; hidden += h
a = Analysis([H + "/converter.py"], pathex=[H], binaries=binaries, datas=datas, hiddenimports=hidden, excludes=["fmod_toolkit", "pyfmodex", "scipy", "matplotlib", "pandas", "IPython", "setuptools", "PyInstaller", "pytest"]); pyz = PYZ(a.pure); icon = H + "/icon/icon." + ("ico" if win else "icns")
exe = EXE(pyz, a.scripts, [], exclude_binaries=True, name="IronLungConverter", console=False, icon=icon, upx=False); files = COLLECT(exe, a.binaries, a.datas, name="IronLungConverter", upx=False)
if mac: app = BUNDLE(files, name="Iron Lung PSP Converter.app", icon=icon, bundle_identifier="io.github.ironlungpsp.converter", info_plist={"CFBundleShortVersionString": "1.0", "NSHighResolutionCapable": True, "LSMinimumSystemVersion": "11.0", "NSRemovableVolumesUsageDescription": "To put the game on your PSP's memory card.", "NSDownloadsFolderUsageDescription": "To read your copy of Iron Lung.", "NSDocumentsFolderUsageDescription": "To read your copy of Iron Lung.", "NSDesktopFolderUsageDescription": "To save the PSP version there."})

"""compare_photos.py <folder a> <folder b> [name]: the photos of a recorded dive taken on the Mac and in PPSSPP must be the same, up to rounding"""
import glob, os, sys
import numpy as np
a, b, n = sys.argv[1], sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else "dive"; worst = 0; fs = sorted(glob.glob(f"{a}/{n}_photo*.raw"))
inv = lambda v: v      # brightness: the PSP's photos are lifted for its screen, see `after`
t = np.floor((np.arange(256) / 255) ** (1.09 / 1.15) * 255 + .5)
for f in fs:
    p = np.fromfile(f, "u1").reshape(180, 320, 4)[..., :3]; q = np.fromfile(b + "/" + os.path.basename(f), "u1").reshape(180, 320, 4)[..., :3].astype(float); d = abs(t[p] - q); worst = max(worst, d.mean()); print(f"  {os.path.basename(f)[:-4]}: mean difference {d.mean():.3f}, {100 * (d > 8).any(-1).mean():.2f}% of the points differ visibly")
ok = len(fs) == 10 and worst < .5; print("ok     ten photos are the same" if ok else f"FAILED {len(fs)} photos, worst {worst:.2f}"); sys.exit(not ok)

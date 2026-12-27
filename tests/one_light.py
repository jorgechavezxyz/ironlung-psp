"""one_light.py <folder>: with the cheat of changing colours (tests/rave.txt) the whole room is lit by one lamp, so green and red patches cannot be there side by side"""
import glob, sys
import numpy as np
from PIL import Image
bad = 0; files = sorted(glob.glob(sys.argv[1] + "/rave[0-9].png")); seen = []
for f in files:
    a = np.asarray(Image.open(f).convert("RGB")).astype(int)[92:].reshape(-1, 3); a = a[a.max(1) > 40]; d = a[:, 0] - a[:, 1]; r, g = (d > 12).mean(), (d < -12).mean(); seen.append(a.mean(0) / a.mean()); bad += min(r, g) > .03; print(f"{f.split('/')[-1]}: {r:.1%} of the points are red, {g:.1%} green")
change = np.ptp(np.array(seen), axis=0).max() if seen else 0; print(f"the colour changes by {change:.2f}"); sys.exit(int(bad > 0 or len(files) != 6 or change < .1))

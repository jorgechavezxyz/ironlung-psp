"""Draws the converter's icon (a porthole; nothing from the game) -> icon.png, icon.icns, icon.ico"""
from pathlib import Path
import numpy as np
from PIL import Image
H = Path(__file__).parent; N = 1024; y, x = (np.mgrid[:N, :N] + .5) / N * 2 - 1; r = np.hypot(x, y); a = np.arctan2(y, x); im = np.zeros((N, N, 4)); soft = lambda d, w=.004: np.clip(d / w + .5, 0, 1)
def lay(col, m): m = m[..., None]; im[..., :3] = im[..., :3] * (1 - m) + np.asarray(col) * m; im[..., 3:] = im[..., 3:] + (1 - im[..., 3:]) * m
sq = (np.abs(x) ** 5 + np.abs(y) ** 5) ** .2; lay(np.stack([.17 - .06 * y, .15 - .05 * y, .15 - .05 * y], -1), soft(.86 - sq)); lay((.05, .04, .04), soft(.70 - r)); ring = .5 + .5 * np.cos(a + 2.2); lay(np.stack([.36 + .28 * ring, .24 + .17 * ring, .19 + .12 * ring], -1), soft(.67 - r)); lay((.06, .03, .03), soft(.49 - r))
deep = np.clip(1 - np.hypot(x * .9, y - .22) / .62, 0, 1); lay(np.stack([.10 + .62 * deep ** 1.5, .01 + .05 * deep, .02 + .04 * deep], -1), soft(.465 - r))
for k in range(8): t = k * np.pi / 4 + np.pi / 8; q = np.hypot(x - .58 * np.cos(t), y - .58 * np.sin(t)); lay((.10, .07, .06), soft(.052 - q)); lay((.60, .44, .36), soft(.036 - np.hypot(x - .58 * np.cos(t) + .008, y - .58 * np.sin(t) + .008)))
lay((1, .86, .82), soft(.012 - np.abs(r - .39), .02) * soft(np.cos(a + 2.2) - .86, .1) * .55)
p = Image.fromarray((im.clip(0, 1) * 255 + .5).astype("u1")); p.resize((512, 512), Image.LANCZOS).save(H / "icon.png"); p.save(H / "icon.icns"); p.resize((256, 256), Image.LANCZOS).save(H / "icon.ico", sizes=[(s, s) for s in (16, 24, 32, 48, 64, 128, 256)])

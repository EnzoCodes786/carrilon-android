"""Draws the launcher icon (a cracked bronze bell against dusk) as an adaptive icon. Needs numpy and pillow."""
import pathlib, sys
import numpy as np
from PIL import Image
N = 864  # 108 dp x 8; only the middle 66 dp are always visible
y, x = np.mgrid[0:N, 0:N].astype(np.float32); x = (x - N / 2) / (N / 2); y = (y - N / 2) / (N / 2)
def lerp(a, b, t): return np.asarray(a, np.float32) + (np.asarray(b, np.float32) - np.asarray(a, np.float32)) * t[..., None]
def step(a, b, v): t = np.clip((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)
back = lerp((16, 24, 38), (92, 52, 34), step(-0.7, 0.75, y))
back += np.exp(-((x / .75) ** 2 + ((y - .18) / .5) ** 2))[..., None] * np.array([92, 50, 16])
ridge = .42 + .06 * np.sin(x * 5 + 1) + .035 * np.sin(x * 13) + .015 * np.sin(x * 31)
back = lerp(back, (9, 12, 17), step(ridge - .01, ridge + .01, y)[...])
# Bell profile: half width at each height
t = np.clip((y + .36) / .70, 0, 1); hw = .135 + .13 * t ** .8 + .12 * t ** 5; hw = np.where(t < .16, .135 * np.sqrt(np.clip(1 - ((.16 - t) / .16) ** 2, 0, 1)) + .02 * t / .16, hw)
aa = 2.5 / N
body = step(-aa, aa, hw - np.abs(x)) * step(-.36 - aa, -.36 + aa, y) * step(-aa, aa, .34 + .02 * np.sqrt(np.clip(1 - (x / .4) ** 2, 0, 1)) - y)
u = np.clip(x / np.maximum(hw, .01), -1, 1); nz = np.sqrt(1 - u * u * .98)
light = np.clip(-.55 * u + .75 * nz, 0, 1); spec = np.clip(-.62 * u + .78 * nz, 0, 1) ** 26
bell = lerp((44, 25, 14), (222, 158, 78), light ** 1.3) + spec[..., None] * np.array([120, 100, 70])
for c, w in ((-.17, .010), (-.13, .006), (.13, .008), (.225, .014)): bell *= (1 - .45 * np.exp(-((y - c) / w) ** 2))[..., None]
crack = np.abs(x - .10 - .035 * np.sin(y * 21) - .02 * np.sin(y * 47)); bell = lerp(bell, (14, 9, 8), step(.016, .004, crack / np.clip((y - .02) * 3.4, .02, 1)) * step(.02, .06, y))
def disc(cx, cy, r): return step(-aa, aa, r - np.hypot(x - cx, y - cy))
clap = disc(0, .395, .058); crown = disc(0, -.40, .062) - disc(0, -.405, .032)
rgb = np.zeros((N, N, 3), np.float32) + np.array([150, 100, 52]) * 1.0
a = np.maximum(clap, crown); rgb = np.where((body > .5)[..., None], bell, rgb * (.6 + .5 * np.clip(-x * 5 + .5, 0, 1))[..., None]); a = np.maximum(a, body)
root = pathlib.Path(sys.argv[1])
im = lambda c, al=None: Image.fromarray(np.dstack([np.clip(c, 0, 255), np.full((N, N), 255.) if al is None else al * 255]).astype(np.uint8), "RGBA")
b, f = im(back), im(rgb, np.clip(a, 0, 1))
for d, k in (("xhdpi", 216), ("xxhdpi", 324), ("xxxhdpi", 432)):
    o = root / f"mipmap-{d}"; o.mkdir(parents=True, exist_ok=True)
    b.convert("RGB").resize((k, k), Image.LANCZOS).save(o / "icon_back.png"); f.resize((k, k), Image.LANCZOS).save(o / "icon_front.png")
whole = Image.alpha_composite(b, f).crop((N // 6, N // 6, N * 5 // 6, N * 5 // 6)).convert("RGB").resize((512, 512), Image.LANCZOS)
(root.parent / "dist").mkdir(exist_ok=True); whole.save(root.parent / "dist" / "icon-512.png")  # for a store page

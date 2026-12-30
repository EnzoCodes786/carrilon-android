"""Prepares the PC assets for phones: PNG textures become ETC2 (the format every OpenGL ES 3 phone
reads directly) with ready-made mip levels, at most 1024 pixels wide.

    python -m pip install numpy pillow etcpak
    python tools/make_assets.py ../carillon/assets assets

File layout of .etx: "CTEX", width, height, levels (int32 little endian), then the ETC2 EAC RGBA levels, largest first.
"""
import pathlib, shutil, struct, sys
from concurrent.futures import ThreadPoolExecutor
import etcpak, numpy as np
from PIL import Image

MAX = 1024
src, dst = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])


def halve(a):  # plain average: all four channels are data (alpha is roughness or occlusion)
    return a.reshape(a.shape[0] // 2, 2, a.shape[1] // 2, 2, 4).mean((1, 3))


def resize(im, n):  # channel by channel, so that alpha does not weight the colour
    return Image.merge("RGBA", [c.resize((n, n), Image.LANCZOS) for c in im.split()])


def convert(p):
    im = Image.open(p).convert("RGBA")
    n = min(MAX, 1 << (min(im.size).bit_length() - 1 if min(im.size).bit_count() == 1 else min(im.size).bit_length()))
    a = np.asarray(resize(im, n) if im.size != (n, n) else im).astype(np.float32)
    levels = []
    while True:
        h, w = a.shape[:2]
        b = np.clip(a + 0.5, 0, 255).astype(np.uint8)
        if w < 4:
            b = np.pad(b, ((0, 4 - h), (0, 4 - w), (0, 0)), mode="edge")
        levels.append(etcpak.compress_etc2_rgba(b.tobytes(), b.shape[1], b.shape[0]))
        if w == 1:
            break
        a = halve(a)
    out = dst / p.relative_to(src).with_suffix(".etx")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(b"CTEX" + struct.pack("<3i", n, n, len(levels)) + b"".join(levels))
    return out.stat().st_size


pngs = [p for d in ("textures", "models") for p in sorted((src / d).glob("*.png"))]
with ThreadPoolExecutor(6) as ex:
    total = sum(ex.map(convert, pngs))
for pattern in ("models/*.cmdl", "fonts/*", "shaders/*"):
    for p in src.glob(pattern):
        if pattern.startswith("shaders") and (dst / "shaders" / p.name).exists():
            continue  # the phone shaders are edited separately
        (dst / p.relative_to(src)).parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(p, dst / p.relative_to(src))
print(f"{len(pngs)} textures, {total / 1e6:.0f} MB")

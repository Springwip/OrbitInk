"""Regenerate the progressive JPEG fixtures (synthetic pictures, no book data).

Needs Pillow and libjpeg-turbo's cjpeg/djpeg. Each progressive file comes with its
luma as djpeg decodes it (float IDCT), the reference ProgressiveJpegTest compares to.
"""
import random
import shutil
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parent / "fixtures"
CJPEG = shutil.which("cjpeg") or "/opt/homebrew/opt/jpeg-turbo/bin/cjpeg"
DJPEG = shutil.which("djpeg") or "/opt/homebrew/opt/jpeg-turbo/bin/djpeg"


def scene(w, h, seed):
    rnd = random.Random(seed)
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            px[x, y] = ((x * 255) // w, (y * 255) // h, ((x ^ y) * 3) & 255)
    d = ImageDraw.Draw(im)
    for _ in range(12):
        x0, y0 = rnd.randrange(w), rnd.randrange(h)
        d.rectangle([x0, y0, x0 + rnd.randrange(30), y0 + rnd.randrange(30)],
                    fill=tuple(rnd.randrange(256) for _ in range(3)))
        d.line([rnd.randrange(w), rnd.randrange(h), rnd.randrange(w), rnd.randrange(h)], fill=(0, 0, 0), width=1)
    return im


def reference(jpg):
    with open(jpg.with_suffix(".pgm"), "wb") as f:
        subprocess.run([DJPEG, "-grayscale", "-dct", "float", "-pnm", str(jpg)], stdout=f, check=True)


OUT.mkdir(exist_ok=True)
picture = scene(120, 90, 1)
picture.save(OUT / "scene-420.jpg", "JPEG", quality=85, progressive=True, subsampling=2)
reference(OUT / "scene-420.jpg")

gray = OUT / "gray-restart.pgm.src"
scene(61, 47, 2).convert("L").save(gray, "PPM")
with open(OUT / "gray-restart.jpg", "wb") as f:
    subprocess.run([CJPEG, "-progressive", "-restart", "2B", str(gray)], stdout=f, check=True)
gray.unlink()
reference(OUT / "gray-restart.jpg")

picture.save(OUT / "baseline.jpg", "JPEG", quality=85, progressive=False)
